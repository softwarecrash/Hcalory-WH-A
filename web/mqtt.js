(() => {
  const field = id => document.getElementById(id);
  const form = field("mqtt-form"), status = field("mqtt-status");
  async function load() {
    try {
      const response = await fetch("/api/mqtt/config", {cache:"no-store", signal:AbortSignal.timeout(5000)});
      if (!response.ok) throw new Error("Could not load MQTT settings.");
      const data = await response.json();
      field("mqtt-host").value=data.host; field("mqtt-port").value=data.port;
      field("mqtt-user").value=data.username; field("mqtt-topic").value=data.topic;
      field("mqtt-refresh").value=Math.max(1,Math.min(3600,data.refresh)); field("mqtt-ha").checked=data.discovery;
      field("mqtt-json").checked=!!data.json_mode;
      field("mqtt-password").placeholder=data.password_set?"Password saved":"No password saved";
      status.textContent=data.connected?"MQTT connected":data.configured?"MQTT configured; broker disconnected":"MQTT disabled";
      for (const control of form.elements) control.disabled=false;
    } catch (error) {status.textContent=error.message;}
  }
  form.addEventListener("submit", async event => {
    event.preventDefault(); if (!form.reportValidity()) return;
    const data=new URLSearchParams(new FormData(form));
    if (!field("mqtt-password").value) data.delete("password");
    data.set("passwordClear",field("mqtt-password-clear").checked?"1":"0");
    data.set("discovery",field("mqtt-ha").checked?"1":"0");
    data.set("json_mode",field("mqtt-json").checked?"1":"0");
    field("mqtt-save").disabled=true;
    try {
      const response=await fetch("/api/mqtt/config",{method:"POST",body:data,signal:AbortSignal.timeout(5000)});
      const message=await response.text(); if(!response.ok)throw new Error(message);
      status.textContent=message;
    } catch(error) {status.textContent=error.message;field("mqtt-save").disabled=false;}
  });
  load();
})();
