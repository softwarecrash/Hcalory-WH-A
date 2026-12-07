const field = (id) => document.getElementById(id);
const unavailable = "Unavailable";
const modeNames = { P1: "Normal", P2: "Cycle", P3: "Constant temperature" };

function temperature(value) {
  return Number.isFinite(value) ? value.toFixed(1) + " °C" : unavailable;
}

function faultText(fault) {
  if (fault?.code === null) return "No active fault";
  if (typeof fault?.code !== "string" || !fault.code) return unavailable;
  return (fault.message || "Unknown fault") + " (" + fault.code + ")";
}

function render(status, demo = false) {
  const connected = status.heater_connected === true;
  const mode = connected && ["P1", "P2", "P3"].includes(status.mode) ? status.mode : null;
  field("connection").textContent = demo ? "Demo data" : connected ? "Heater connected" : "Heater data unavailable";
  field("current").textContent = temperature(connected ? status.current_temperature_c : null);
  field("mode").textContent = mode ? mode + " · " + modeNames[mode] : unavailable;
  field("runtime-card").hidden = mode !== "P1";
  field("runtime").textContent = Number.isFinite(status.heating_time_minutes)
    ? status.heating_time_minutes + " min" : unavailable;
  field("mode-edit").disabled = !demo;
  for (const control of document.querySelectorAll("[data-edit]")) {
    control.disabled = !demo;
  }
  field("min-card").hidden = mode !== "P3";
  field("max-card").hidden = mode !== "P3";
  field("min").textContent = temperature(status.p3_min_temperature_c);
  field("max").textContent = temperature(status.p3_max_temperature_c);
  field("flow").textContent = temperature(status.flow_temperature_c);
  field("return").textContent = temperature(status.return_temperature_c);
  field("fault").textContent = faultText(connected ? status.fault : null);
}

async function refresh() {
  try {
    const response = await fetch("/api/status", { cache: "no-store", signal: AbortSignal.timeout(5000) });
    if (!response.ok) throw new Error("Status request failed");
    render(await response.json());
  } catch {
    render({});
  } finally {
    setTimeout(refresh, 2000);
  }
}

const requestedDemo = new URLSearchParams(location.search).get("demo");
const demoMode = (requestedDemo ?? (location.protocol === "file:" ? "P1" : "")).toUpperCase();
if (Object.hasOwn(modeNames, demoMode)) {
  const demo = {
    heater_connected: true,
    current_temperature_c: 42.5,
    mode: demoMode,
    heating_time_minutes: 30,
    p3_min_temperature_c: 35,
    p3_max_temperature_c: 50,
    flow_temperature_c: 44.2,
    return_temperature_c: 38.1,
    fault: demoMode === "P3" ? { code: "DEMO", message: null } : { code: null, message: null }
  };
  field("mode-input").value = demoMode;
  render(demo, true);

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
      render(demo, true);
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
      temperatureInput.value = minimum ? demo.p3_min_temperature_c : demo.p3_max_temperature_c;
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
    const value = temperatureInput.valueAsNumber;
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
  refresh();
}
