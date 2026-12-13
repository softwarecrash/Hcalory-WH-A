(() => {
  const on = document.getElementById("priming-on"), off = document.getElementById("priming-off");
  const status = document.getElementById("priming-status"), result = document.getElementById("priming-result");
  let latest = {}, sending = false, tracking = 0, feedback = "";
  function render() {
    const command = latest.priming_command || {};
    on.disabled = sending || latest.can_priming_on !== true;
    off.disabled = sending || latest.can_priming_off !== true;
    status.textContent = latest.fuel_priming === true ? "Fuel priming: ON" :
      latest.fuel_priming === false ? "Fuel priming: OFF" : "Heater unavailable";
    if (command.owns_session && command.requested_on)
      status.textContent += ` · ${command.remaining_seconds} seconds remaining`;
    if (tracking && command.id === tracking)
      result.textContent = `Command: ${command.result}${command.reason ? " · " + command.reason.replaceAll("_", " ") : ""}`;
    else if (feedback) result.textContent = feedback;
    else if (!tracking && latest.control_reason) result.textContent = latest.control_reason;
    else if (!tracking) result.textContent = "";
  }
  async function refresh() {
    try {
      const response = await fetch("/api/status", {cache: "no-store", signal: AbortSignal.timeout(4000)});
      if (!response.ok) throw new Error();
      latest = await response.json();
    } catch { latest = {}; }
    render();setTimeout(refresh, 1000);
  }
  async function send(power) {
    if (sending || latest[power === "on" ? "can_priming_on" : "can_priming_off"] !== true) return;
    sending = true;feedback = "Sending command...";render();
    try {
      const response = await fetch("/api/commands", {method: "POST", headers: {"Content-Type": "application/json"},
        body: JSON.stringify({action: "set_priming", power}), signal: AbortSignal.timeout(5000)});
      const data = await response.json();
      if (!response.ok || !data.accepted) throw new Error(data.message || "Command rejected.");
      tracking = data.id;feedback = "Command queued; waiting for heater.";result.textContent = feedback;
    } catch (error) { tracking = 0;feedback = error.message || "Command failed.";result.textContent = feedback; }
    finally { sending = false;on.disabled = true;off.disabled = true; }
  }
  on.addEventListener("click", () => send("on"));off.addEventListener("click", () => send("off"));
  refresh();
})();
