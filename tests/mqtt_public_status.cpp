#include "core/MqttPublicStatus.h"
#include <cassert>
int main(){
 JsonDocument raw,out;
 deserializeJson(raw,R"({"heater_connected":true,"state_raw":240,"mode":"P1","p1_max_temperature_c":80,"max_temperature_c":70,"min_temperature_c":50,"heater_link":{"nslp_pin":22},"settings_command":{"id":4,"first":70},"power_command":{"id":2},"raw_byte_2":0,"fault":{"code":null},"sensor_byte7_temperature_c":22.5})");
 MqttPublicStatus::build(raw,out);
 assert(out["power"]==false);assert(out["max_temperature_c"]==80);assert(out["min_temperature_c"].isNull());
 assert(out["fault"]=="None");assert(out["internal_1_temperature_c"]==22.5);
 for(const char *key:{"heater_link","settings_command","power_command","raw_byte_2","p1_max_temperature_c"})assert(out[key].isNull());
 assert(out.size()==17);
 raw["state_raw"]=0xF2;MqttPublicStatus::build(raw,out);assert(out["power"]==true);
 raw["state_raw"]=0xF4;MqttPublicStatus::build(raw,out);assert(out["power"]==false);
 raw["state_raw"]=0xF3;MqttPublicStatus::build(raw,out);assert(out["power"].isNull());
 raw["heater_connected"]=false;raw["state_raw"]=0xF2;MqttPublicStatus::build(raw,out);assert(out["power"].isNull());
 raw["heater_connected"]=true;raw["state_raw"]=7;raw["fault"]["code"]="E07";raw["mode"]="P3";
 MqttPublicStatus::build(raw,out);assert(out["fault"]=="E07");assert(out["power"]==false);assert(out["max_temperature_c"]==70);
 assert(MqttPublicStatus::fieldAllowed("power"));assert(!MqttPublicStatus::fieldAllowed("heater_link/nslp_pin"));
}
