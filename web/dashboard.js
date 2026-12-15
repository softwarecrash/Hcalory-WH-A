const field = (id) => document.getElementById(id);
const unavailable = "Unavailable";
let liveStatus = {};
let lastWebSuccess = 0;
let powerSubmitting = false;
let powerCommandId = null;
let settingsSubmitting = false;
let settingsCommandId = null;
function wantsStop(status) {
  return status.state_raw !== 0xF0 ||
    (status.power_command?.power === "on" && ["queued", "awaiting_reply"].includes(status.power_command.result));
}
const modeNames = { P1: "Normal", P2: "Cycle", P3: "Constant temperature" };

function temperature(value) {
  return Number.isFinite(value) ? value.toFixed(1) + " °C" : unavailable;
}

function faultText(fault) {
  if (fault?.code === null) return "No active fault";
  if (typeof fault?.code !== "string" || !fault.code) return unavailable;
  return (fault.message || "Unknown fault") + " (" + fault.code + ")";
}

function renderConnections(status) {
  const wifi=field("web-wifi"),mqtt=field("web-mqtt");
  const connected=status.wifi_connected===true;
  const strength=connected?(Number.isFinite(status.wifi_rssi)?status.wifi_rssi>=-55?3:status.wifi_rssi>=-70?2:1:1):0;
  wifi.dataset.strength=String(strength);
  wifi.dataset.state=connected?"connected":status.apMode===true?"ap":status.wifi_enabled===false?"disabled":status.wifi_enabled===true?"disconnected":"unknown";
  wifi.title=connected?"Wi-Fi connected"+(Number.isFinite(status.wifi_rssi)?" ("+status.wifi_rssi+" dBm)":""):status.apMode===true?"Wi-Fi setup AP active":status.wifi_enabled===false?"Wi-Fi disabled":status.wifi_enabled===true?"Wi-Fi disconnected":"Wi-Fi status unknown";
  wifi.setAttribute("aria-label",wifi.title);
  mqtt.dataset.state=status.mqtt_connected===true?"connected":status.mqtt_configured===false?"disabled":status.mqtt_configured===true?"disconnected":"unknown";
  mqtt.title=status.mqtt_connected===true?"MQTT connected":status.mqtt_configured===false?"MQTT disabled":status.mqtt_configured===true?"MQTT broker disconnected":"MQTT status unknown";
  mqtt.setAttribute("aria-label",mqtt.title);
}
function render(status, demo = false) {
  renderConnections(status);
  const connected = status.heater_connected === true;
  const mode = connected && ["P1", "P2", "P3"].includes(status.mode) ? status.mode : null;
  const output = (name, key, unit = "") => {
    const actuator = status.actuators?.[name];
    if (actuator?.mapping !== "mapped") return "Unassigned";
    if (!connected || actuator[key] === null || actuator[key] === undefined) return unavailable;
    if (key === "running") return actuator[key] === true ? "On" : actuator[key] === false ? "Off" : unavailable;
    return Number.isFinite(actuator[key]) ? actuator[key].toFixed(1) + unit : unavailable;
  };
  field("blower-running").textContent = output("blower", "running");
  field("blower-speed").textContent = status.actuators?.blower?.mapping === "mapped"
    ? output("blower", "rpm", " rpm") + " / " + output("blower", "percent", " %") : "Unassigned";
  field("dosing-running").textContent = output("dosing_pump", "running");
  field("dosing-rate").textContent = status.actuators?.dosing_pump?.mapping === "mapped"
    ? output("dosing_pump", "hz", " Hz") + " / " + output("dosing_pump", "percent", " %") : "Unassigned";
  field("circulation-running").textContent = output("circulation_pump", "running");
  for (const byte of [2, 3, 11, 13, 15, 17]) {
    const value = status["raw_byte_" + byte];
    field("raw-byte-" + byte).textContent = connected && Number.isInteger(value) && value >= 0 && value <= 255
      ? "0x" + value.toString(16).toUpperCase().padStart(2, "0") + " / " + value + " / " + value.toString(2).padStart(8, "0") : unavailable;
  }
  const bytes = status.raw_telemetry?.bytes;
  field("raw-frame").textContent = connected && Array.isArray(bytes) && bytes.length === 20
    ? [bytes.slice(0, 10), bytes.slice(10)].map(part => part.map(v => v.toString(16).toUpperCase().padStart(2, "0")).join(" ")).join("\n") : unavailable;
  field("connection").textContent = demo ? "Demo data" : connected ? "Heater connected" : "Heater data unavailable";
  field("voltage").textContent = connected && Number.isFinite(status.supply_voltage_v) ? status.supply_voltage_v.toFixed(2) + " V" : unavailable;
  field("exhaust").textContent = connected && Number.isFinite(status.exhaust_temperature_c) ? status.exhaust_temperature_c.toFixed(0) + " \u00b0C" : unavailable;
  for (const byte of [7, 12]) {
    const value = status["sensor_byte" + byte + "_fahrenheit_c"];
    const raw = status["sensor_byte" + byte + "_raw"];
    field("sensor-byte" + byte).textContent = connected && Number.isFinite(value)
      ? temperature(value) + (Number.isFinite(raw) ? " (raw " + raw + ")" : "") : unavailable;
  }
  field("current").textContent = temperature(connected ? status.current_temperature_c : null);
  field("mode").textContent = mode ? mode + " · " + modeNames[mode] : unavailable;
  const editable = demo || (status.can_settings === true && !settingsSubmitting);
  field("runtime-edit").disabled = !editable;
  field("p1-max-card").hidden = mode !== "P1";
  field("p1-max").textContent = temperature(status.p1_max_temperature_c);
  const running = connected && status.heater_running === true;
  field("heater-state").textContent = !demo && connected && status.heater_state ? status.heater_state : running ? "Running"
    : connected && status.heater_running === false ? "Stopped" : unavailable;
  if (!demo) liveStatus = status;
  const stopping = demo ? running : wantsStop(status);
  field("power-button").disabled = demo ? false : powerSubmitting || !(stopping ? status.can_stop : status.can_start);
  field("power-button").textContent = stopping ? "Stop heater" : "Start heater";
  field("power-button").title = demo ? "" : status.control_reason || "";
  if (!demo && status.power_command?.id === powerCommandId) {
    const messages = {
      queued: "Power command queued.", awaiting_reply: "Waiting for heater acknowledgement...",
      confirmed: status.power_command.power === "on" ? "Start acknowledged by heater." : "Stop acknowledged by heater.",
      unconfirmed: "No matching acknowledgement. Check heater state before retrying.",
      expired_without_sending: "Command expired without sending.", write_failed: "Command transmission failed."
    };
    field("power-status").textContent = messages[status.power_command.result] || "";
  }
  const remaining = status.remaining_seconds;
  field("remaining-card").hidden = mode !== "P1" || !running || !Number.isFinite(remaining);
  if (Number.isFinite(remaining)) {
    const minutes = Math.floor(remaining / 60);
    const seconds = String(remaining % 60).padStart(2, "0");
    field("remaining").textContent = minutes + ":" + seconds;
  }
  field("runtime-card").hidden = mode !== "P1";
  field("runtime").textContent = Number.isFinite(status.heating_time_minutes)
    ? status.heating_time_minutes + " min" : unavailable;
  field("mode-edit").disabled = !editable;
  for (const control of document.querySelectorAll("[data-edit]")) {
    control.disabled = !editable;
  }
  field("min-card").hidden = mode !== "P2" && mode !== "P3";
  field("max-card").hidden = mode !== "P2" && mode !== "P3";
  field("min").textContent = temperature(status.min_temperature_c ?? status.p3_min_temperature_c);
  field("max").textContent = temperature(status.max_temperature_c ?? status.p3_max_temperature_c);
  field("flow").textContent = temperature(status.flow_temperature_c);
  field("return").textContent = temperature(status.return_temperature_c);
  if (!demo && settingsCommandId !== null && status.settings_command?.id === settingsCommandId) {
    const messages = {queued: "Settings queued.", awaiting_reply: "Waiting for settings readback...",
      confirmed: "Settings confirmed by heater.", unconfirmed: "No matching settings readback. Check reported values before retrying.",
      expired_without_sending: "Settings expired without sending.", write_failed: "Settings transmission failed."};
    field("settings-status").textContent = messages[status.settings_command.result] || "";
  }
  field("tank-panel").hidden = status.tank_enabled !== true;
  const tankAvailable = status.tank_available === true;
  field("tank-level").textContent = tankAvailable && Number.isFinite(status.tank_level_percent) ? status.tank_level_percent.toFixed(1) + " %" : unavailable;
  field("tank-distance").textContent = tankAvailable && Number.isFinite(status.tank_distance_cm) ? status.tank_distance_cm.toFixed(1) + " cm" : unavailable;
  field("tank-volume-card").hidden = !tankAvailable || !Number.isFinite(status.tank_volume_l);
  field("tank-volume").textContent = tankAvailable && Number.isFinite(status.tank_volume_l) ? status.tank_volume_l.toFixed(2) + " L" : unavailable;
  const tankStates = {disabled:"Disabled", invalid_calibration:"Invalid calibration", pin_conflict:"Invalid or conflicting GPIOs",
    waiting_for_echo:"Waiting for sensor", no_echo:"No echo", out_of_range:"Distance outside sensor range", echo_stuck_high:"ECHO stuck high"};
  field("tank-state").textContent = tankAvailable && status.tank_status === "ok" ? "" : tankStates[status.tank_status] || "Tank sensor unavailable";
  field("fault").textContent = faultText(connected ? status.fault : null);
}

async function refresh() {
  try {
    const response = await fetch("/api/status", { cache: "no-store", signal: AbortSignal.timeout(5000) });
    if (!response.ok) throw new Error("Status request failed");
    const status = await response.json();
    render(status);
    lastWebSuccess = Date.now();
  } catch {
    renderConnections({});
    // Retain readings briefly, visibly marked stale; never permit stale control.
    if (!lastWebSuccess || Date.now() - lastWebSuccess >= 10000) render({});
    field("connection").textContent = lastWebSuccess && Date.now() - lastWebSuccess < 10000
      ? "Web connection interrupted - showing last readings (stale)"
      : "Web connection unavailable - reconnecting";
    liveStatus = {};
    field("power-button").disabled = true;
    for (const control of document.querySelectorAll("[data-edit], #runtime-edit, #mode-edit")) control.disabled = true;
  } finally {
    setTimeout(refresh, 1000);
  }
}

const requestedDemo = new URLSearchParams(location.search).get("demo");
const demoMode = (requestedDemo ?? (location.protocol === "file:" ? "P1" : "")).toUpperCase();
if (Object.hasOwn(modeNames, demoMode)) {
  const demo = {
    heater_connected: true,
    current_temperature_c: 42.5,
    supply_voltage_v: 12.38,
    exhaust_temperature_c: 25,
    sensor_byte7_raw: 73, sensor_byte12_raw: 73,
    sensor_byte7_fahrenheit_c: (73 - 32) * 5 / 9,
    sensor_byte12_fahrenheit_c: (73 - 32) * 5 / 9,
    mode: demoMode,
    heating_time_minutes: 30,
    p1_max_temperature_c: 80,
    heater_running: false,
    remaining_seconds: null,
    p3_min_temperature_c: 35,
    p3_max_temperature_c: 50,
    flow_temperature_c: 44.2,
    return_temperature_c: 38.1,
    fault: demoMode === "P3" ? { code: "DEMO", message: null } : { code: null, message: null }
  };
  field("mode-input").value = demoMode;
  render(demo, true);

  let deadline = null;

  function updateTimer() {
    if (deadline !== null) {
      demo.remaining_seconds = Math.max(0, Math.ceil((deadline - Date.now()) / 1000));
      if (demo.remaining_seconds === 0) stopHeater();
    }
    render(demo, true);
  }

  function stopHeater() {
    deadline = null;
    demo.heater_running = false;
    demo.remaining_seconds = null;
  }

  const startDialog = field("start-dialog");
  field("power-button").addEventListener("click", () => {
    if (demo.heater_running) {
      stopHeater();
      render(demo, true);
      return;
    }
    startDialog.returnValue = "";
    startDialog.showModal();
  });

  startDialog.addEventListener("close", () => {
    if (startDialog.returnValue !== "start") return;
    demo.heater_running = true;
    if (demo.mode === "P1") deadline = Date.now() + demo.heating_time_minutes * 60000;
    updateTimer();
  });

  const runtimeDialog = field("runtime-dialog");
  const runtimeInput = field("runtime-input");
  field("runtime-edit").addEventListener("click", () => {
    runtimeInput.value = demo.heating_time_minutes;
    runtimeDialog.showModal();
  });
  field("runtime-cancel").addEventListener("click", () => runtimeDialog.close());
  field("runtime-form").addEventListener("submit", (event) => {
    event.preventDefault();
    demo.heating_time_minutes = runtimeInput.valueAsNumber;
    render(demo, true);
    runtimeDialog.close();
  });
  setInterval(() => {
    if (deadline !== null) updateTimer();
  }, 250);

  const modeInput = field("mode-input");
  const modeDialog = field("mode-dialog");
  field("mode-edit").addEventListener("click", () => {
    modeInput.value = demo.mode;
    modeDialog.returnValue = "";
    modeDialog.showModal();
  });

  modeDialog.addEventListener("close", () => {
    if (modeDialog.returnValue === "confirm" && modeInput.value !== demo.mode) {
      demo.mode = modeInput.value;
      deadline = demo.heater_running && demo.mode === "P1"
        ? Date.now() + demo.heating_time_minutes * 60000 : null;
      demo.remaining_seconds = null;
      updateTimer();
    }
  });

  const temperatureDialog = field("temperature-dialog");
  const temperatureInput = field("temperature-input");
  const temperatureError = field("temperature-error");
  let editingLimit;

  for (const button of document.querySelectorAll("[data-edit]")) {
    button.addEventListener("click", () => {
      editingLimit = button.dataset.edit;
      const minimum = editingLimit === "min";
      field("temperature-title").textContent = minimum ? "Edit minimum temperature" : "Edit maximum temperature";
      temperatureInput.value = editingLimit === "p1max" ? demo.p1_max_temperature_c : minimum ? demo.p3_min_temperature_c : demo.p3_max_temperature_c;
      temperatureError.hidden = true;
      temperatureDialog.showModal();
    });
  }

  for (const button of temperatureDialog.querySelectorAll("[data-step]")) {
    button.addEventListener("click", () => temperatureInput.stepUp(Number(button.dataset.step)));
  }

  field("temperature-cancel").addEventListener("click", () => temperatureDialog.close());
  field("temperature-form").addEventListener("submit", (event) => {
    event.preventDefault();
    if (!field("temperature-form").reportValidity()) return;
    const value = temperatureInput.valueAsNumber;
    if (editingLimit === "p1max") {
      demo.p1_max_temperature_c = value; render(demo, true); temperatureDialog.close(); return;
    }
    const minimum = editingLimit === "min" ? value : demo.p3_min_temperature_c;
    const maximum = editingLimit === "max" ? value : demo.p3_max_temperature_c;
    if (minimum > maximum) {
      temperatureError.textContent = "Minimum temperature must be at or below maximum temperature.";
      temperatureError.hidden = false;
      return;
    }
    demo.p3_min_temperature_c = minimum;
    demo.p3_max_temperature_c = maximum;
    render(demo, true);
    temperatureDialog.close();
  });
} else if (location.protocol === "file:") {
  render({});
} else {
  async function sendPower(on) {
    powerSubmitting = true;
    powerCommandId = null;
    render(liveStatus);
    field("power-status").textContent = "Submitting power command...";
    try {
      const response = await fetch("/api/commands", {
        method: "POST", headers: {"Content-Type": "application/json"},
        body: JSON.stringify({action: "set_power", power: on ? "on" : "off", confirmed: on}),
        signal: AbortSignal.timeout(5000)
      });
      const result = await response.json();
      if (!response.ok || !result.accepted) throw new Error(result.message || "Command rejected.");
      powerCommandId = result.id;
      field("power-status").textContent = "Power command queued; waiting for heater.";
      // Do not infer the physical state from HTTP acceptance.
    } catch (error) {
      field("power-status").textContent = error.message + " Check heater state before retrying.";
    } finally { powerSubmitting = false; render(liveStatus); }
  }
  const startDialog = field("start-dialog");
  field("power-button").addEventListener("click", () => {
    if (wantsStop(liveStatus)) {
      if (liveStatus.can_stop) sendPower(false);
    } else if (liveStatus.can_start) {
      startDialog.returnValue = "";
      startDialog.showModal();
    }
  });
  startDialog.addEventListener("close", () => {
    if (startDialog.returnValue === "start" && liveStatus.can_start) sendPower(true);
  });
  // Every edit sends a complete program-specific settings pair from readback.
  function settingsPayload(mode = liveStatus.mode) {
    if (mode === "P1") return {action: "set_settings", mode,
      heating_time_minutes: liveStatus.heating_time_minutes, max_temperature_c: liveStatus.p1_max_temperature_c};
    return {action: "set_settings", mode, min_temperature_c: liveStatus.min_temperature_c,
      max_temperature_c: liveStatus.max_temperature_c};
  }
  async function sendSettings(payload) {
    if (!liveStatus.can_settings || settingsSubmitting) return false;
    settingsSubmitting = true; settingsCommandId = null; render(liveStatus);
    field("settings-status").textContent = "Submitting settings...";
    try {
      const response = await fetch("/api/commands", {method: "POST", headers: {"Content-Type": "application/json"},
        body: JSON.stringify(payload), signal: AbortSignal.timeout(5000)});
      const result = await response.json();
      if (!response.ok || !result.accepted) throw new Error(result.message || "Settings rejected.");
      settingsCommandId = result.id;
      field("settings-status").textContent = "Settings queued; waiting for heater readback.";
      return true;
    } catch (error) {
      field("settings-status").textContent = error.message + " Check reported values before retrying.";
      return false;
    } finally { settingsSubmitting = false; render(liveStatus); }
  }
  const modeDialog = field("mode-dialog"), modeInput = field("mode-input");
  field("mode-edit").addEventListener("click", () => {
    modeInput.value = liveStatus.mode; modeDialog.returnValue = ""; modeDialog.showModal();
  });
  modeDialog.addEventListener("close", () => {
    if (modeDialog.returnValue === "confirm") sendSettings(settingsPayload(modeInput.value));
  });
  let editingMode;
  const runtimeDialog = field("runtime-dialog");
  field("runtime-edit").addEventListener("click", () => {
    editingMode = liveStatus.mode; field("runtime-input").value = liveStatus.heating_time_minutes;
    runtimeDialog.showModal();
  });
  field("runtime-cancel").addEventListener("click", () => runtimeDialog.close());
  field("runtime-form").addEventListener("submit", async event => {
    event.preventDefault();
    if (!field("runtime-form").reportValidity()) return;
    if (editingMode !== liveStatus.mode) { field("settings-status").textContent = "Program changed; reopen the editor."; return; }
    const payload = settingsPayload(); payload.heating_time_minutes = field("runtime-input").valueAsNumber;
    if (await sendSettings(payload)) runtimeDialog.close();
  });
  let editingLimit;
  const temperatureDialog = field("temperature-dialog"), temperatureInput = field("temperature-input");
  for (const button of document.querySelectorAll("[data-edit]")) button.addEventListener("click", () => {
    editingLimit = button.dataset.edit; editingMode = liveStatus.mode;
    field("temperature-title").textContent = editingLimit === "p1max" ? "Edit P1 maximum temperature" :
      editingLimit === "min" ? "Edit P2/P3 minimum temperature" : "Edit P2/P3 maximum temperature";
    temperatureInput.value = editingLimit === "p1max" ? liveStatus.p1_max_temperature_c :
      editingLimit === "min" ? liveStatus.min_temperature_c : liveStatus.max_temperature_c;
    field("temperature-error").hidden = true; temperatureDialog.showModal();
  });
  for (const button of temperatureDialog.querySelectorAll("[data-step]"))
    button.addEventListener("click", () => temperatureInput.stepUp(Number(button.dataset.step)));
  field("temperature-cancel").addEventListener("click", () => temperatureDialog.close());
  field("temperature-form").addEventListener("submit", async event => {
    event.preventDefault();
    if (!field("temperature-form").reportValidity()) return;
    const error = field("temperature-error");
    if (editingMode !== liveStatus.mode) {error.textContent = "Program changed; reopen the editor."; error.hidden = false; return;}
    const payload = settingsPayload();
    payload[editingLimit === "min" ? "min_temperature_c" : "max_temperature_c"] = temperatureInput.valueAsNumber;
    if (payload.mode !== "P1" && payload.min_temperature_c > payload.max_temperature_c) {
      error.textContent = "Minimum temperature must be at or below maximum temperature."; error.hidden = false; return;
    }
    if (await sendSettings(payload)) temperatureDialog.close();
  });
  refresh();
}
