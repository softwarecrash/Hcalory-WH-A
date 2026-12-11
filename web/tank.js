(() => {
  const field=id=>document.getElementById(id), form=field("tank-form");
  let currentDistance=null;
  function pins(select,allowed,saved) {
    select.replaceChildren();for(const pin of allowed)select.add(new Option("GPIO "+pin,String(pin)));
    if(!allowed.includes(saved))select.add(new Option("GPIO "+saved+" (unavailable)",String(saved)));
    select.value=String(saved);
  }
  function live(data) {
    currentDistance=data.tank_available && Number.isFinite(data.tank_distance_cm)?data.tank_distance_cm:null;
    field("tank-use-empty").disabled=field("tank-use-full").disabled=currentDistance===null;
    field("tank-live").textContent=currentDistance===null ? "Tank sensor: "+(data.tank_status||"unavailable") :
      "Distance: "+currentDistance.toFixed(1)+" cm · Level: "+data.tank_level_percent.toFixed(1)+"%"+
      (Number.isFinite(data.tank_volume_l)?" · "+data.tank_volume_l.toFixed(2)+" L":"")+
      (data.tank_status!=="ok"?" (last valid reading; "+data.tank_status+")":"");
  }
  async function load() {
    try {
      const response=await fetch("/api/tank/config",{cache:"no-store",signal:AbortSignal.timeout(5000)});
      if(!response.ok)throw new Error("Could not load tank settings.");const data=await response.json();
      field("tank-enabled").checked=data.enabled;
      pins(field("tank-trig"),data.triggerPins,data.trig);pins(field("tank-echo"),data.echoPins,data.echo);
      field("tank-empty").value=data.empty_cm;field("tank-full").value=data.full_cm;field("tank-capacity").value=data.capacity_l;
      field("tank-defaults").textContent=`Build defaults: TRIG ${data.defaults.trig}, ECHO ${data.defaults.echo}. Settings apply after restart.`;
      for(const control of form.elements)control.disabled=false;live(data);
    } catch(error){field("tank-config-status").textContent=error.message;}
  }
  async function poll() {
    try {
      const response=await fetch("/api/tank/config",{cache:"no-store",signal:AbortSignal.timeout(5000)});
      if(!response.ok)throw new Error();live(await response.json());
    } catch{currentDistance=null;field("tank-live").textContent="Tank connection unavailable";field("tank-use-empty").disabled=field("tank-use-full").disabled=true;}
    finally{setTimeout(poll,2000);}
  }
  field("tank-use-empty").addEventListener("click",()=>{if(currentDistance!==null)field("tank-empty").value=currentDistance.toFixed(1);});
  field("tank-use-full").addEventListener("click",()=>{if(currentDistance!==null)field("tank-full").value=currentDistance.toFixed(1);});
  form.addEventListener("submit",async event=>{
    event.preventDefault();if(!form.reportValidity())return;
    const status=field("tank-config-status");
    if(Number(field("tank-empty").value)-Number(field("tank-full").value)<0.5){status.textContent="Empty distance must be at least 0.5 cm greater than full distance.";return;}
    if(field("tank-trig").value===field("tank-echo").value){status.textContent="Choose different TRIG and ECHO pins.";return;}
    const body=new URLSearchParams(new FormData(form));body.set("enabled",field("tank-enabled").checked?"1":"0");
    field("tank-save").disabled=true;
    try{const response=await fetch("/api/tank/config",{method:"POST",body,signal:AbortSignal.timeout(5000)});
      const message=await response.text();if(!response.ok)throw new Error(message);status.textContent=message;
    }catch(error){status.textContent=error.message;field("tank-save").disabled=false;}
  });
  load().then(poll);
})();
