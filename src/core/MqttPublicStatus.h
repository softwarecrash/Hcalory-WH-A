#pragma once
#include <ArduinoJson.h>
#include <cstring>
namespace MqttPublicStatus {
const char *const fields[]={"heater_connected","power","mode","heating_time_minutes",
    "min_temperature_c","max_temperature_c","supply_voltage_v",
    "exhaust_temperature_c","internal_1_temperature_c","internal_2_temperature_c",
    "flow_temperature_c","return_temperature_c","heater_state","fault",
    "tank_level_percent","tank_distance_cm","tank_volume_l"};
inline bool fieldAllowed(const char *field){for(const char *name:fields)if(!strcmp(field,name))return true;return false;}
inline void build(JsonVariantConst raw,JsonDocument &out){
    out.clear();for(const char *name:fields)out[name]=raw[name];
    out["internal_1_temperature_c"]=raw["sensor_byte7_temperature_c"];
    out["internal_2_temperature_c"]=raw["sensor_byte12_temperature_c"];
    if(raw["mode"]=="P1"){out["max_temperature_c"]=raw["p1_max_temperature_c"];out["min_temperature_c"]=nullptr;}
    out["fault"]=nullptr;
    if(!raw["fault"].isNull())out["fault"]=raw["fault"]["code"].isNull()?"None":raw["fault"]["code"].as<const char *>();
    out["power"]=nullptr;
    if(raw["heater_connected"]|false){
        const int state=raw["state_raw"]|-1;
        if(raw["heater_running"].is<bool>())out["power"]=raw["heater_running"].as<bool>();
        else if(state==0xF2)out["power"]=true; // starting phase, not proof of combustion
        else if(state==0xF0||state==0xF1||state==0xF4||(state>=1&&state<=9))out["power"]=false;
    }
}
}
