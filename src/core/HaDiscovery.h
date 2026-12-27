#pragma once
#include <ArduinoJson.h>
#include <string>
#include "heater/HeaterLimits.h"
#include "core/MqttPublicStatus.h"
namespace WhAHA {
struct Entity { const char *component, *key, *name, *field, *unit, *command; int minimum, maximum, step; };
const Entity entities[] = {
    {"sensor","tank_level","Tank level","tank_level_percent","%",nullptr,0,0,0},
    {"sensor","tank_distance","Tank distance","tank_distance_cm","cm",nullptr,0,0,0},
    {"sensor","tank_volume","Tank contents (estimated)","tank_volume_l","L",nullptr,0,0,0},
    {"sensor","voltage","Supply voltage","supply_voltage_v","V",nullptr,0,0,0},
    {"sensor","exhaust","Exhaust temperature (experimental)","exhaust_temperature_c","°C",nullptr,0,0,0},
    {"sensor","byte7","Internal 1 temperature (experimental)","internal_1_temperature_c","°C",nullptr,0,0,0},
    {"sensor","byte12","Internal 2 temperature (experimental)","internal_2_temperature_c","°C",nullptr,0,0,0},
    {"sensor","state","Heater state","heater_state",nullptr,nullptr,0,0,0},
    {"sensor","fault","Fault","fault",nullptr,nullptr,0,0,0},
    {"select","program","Program","mode",nullptr,"mode",0,0,0},
    {"number","time","P1 heating time","heating_time_minutes","min","time",10,90,10},
    {"number","minimum","P2/P3 minimum temperature","min_temperature_c","°C","min",WhA::MinTemperatureC,WhA::MaxTemperatureC,1},
    {"number","maximum","Maximum temperature","max_temperature_c","°C","max",WhA::MinTemperatureC,WhA::MaxTemperatureC,1},
    {"switch","power","Heater power","power",nullptr,"power",0,0,0}
};
constexpr int entityCount = sizeof(entities)/sizeof(entities[0]);

inline bool available(int index,JsonVariantConst status){
    const Entity &e=entities[index];const std::string key=e.key;
    if(key=="power"){
        JsonDocument v;MqttPublicStatus::build(status,v);
        return !v["power"].isNull()&&((status["can_start"]|false)||(status["can_stop"]|false));
    }
    if(key=="byte7")return (status["heater_connected"]|false)&&!status["sensor_byte7_temperature_c"].isNull();
    if(key=="byte12")return (status["heater_connected"]|false)&&!status["sensor_byte12_temperature_c"].isNull();
    if(e.command){
        if(!(status["can_settings"]|false))return false;
        const std::string mode=status["mode"]|"";
        return (key!="time"||mode=="P1")&&(key!="minimum"||mode=="P2"||mode=="P3");
    }
    if(!(status[key.find("tank_")==0?"tank_available":"heater_connected"]|false))return false;
    return key=="fault"||!status[e.field].isNull();
}
inline void build(int index, const char *deviceId, const char *deviceName, const char *base, const char *willTopic, const char *version, JsonDocument &doc,bool jsonMode=true) {
    const Entity &e=entities[index];
    doc.clear();doc["name"]=e.name;doc["unique_id"]=std::string(deviceId)+"_"+e.key;
    JsonObject device=doc["device"].to<JsonObject>();device["identifiers"].to<JsonArray>().add(deviceId);
    device["name"]=deviceName;device["manufacturer"]="Hcalory";device["model"]="WH-A ESP bridge";device["sw_version"]=version;
    doc["availability_mode"]="all";
    JsonArray availability=doc["availability"].to<JsonArray>();
    availability.add<JsonObject>()["topic"]=willTopic;
    JsonObject data=availability.add<JsonObject>();data["topic"]=std::string(base)+"/availability/"+e.key;
    const bool isTank=std::string(e.key).find("tank_")==0;
    if(e.field){
        doc["state_topic"]=std::string(base)+"/status"+(jsonMode?"":std::string("/")+e.field);
        doc["value_template"]=jsonMode?std::string("{{ value_json.")+e.field+" }}":"{{ value }}";
    }
    if(e.unit) doc["unit_of_measurement"]=e.unit;
    if(std::string(e.key).find("raw_byte_")==0){doc["entity_category"]="diagnostic";doc["icon"]="mdi:code-braces";}
    if(std::string(e.component)=="sensor" && e.unit) {
        if(std::string(e.key)=="tank_distance")doc["device_class"]="distance";
        else if(std::string(e.key)=="tank_volume")doc["device_class"]="volume";
        else if(!isTank)doc["device_class"]=std::string(e.key)=="voltage"?"voltage":"temperature";
        doc["state_class"]="measurement";
    }
    if(e.command) {doc["command_topic"]=std::string(base)+"/control/"+e.command;doc["qos"]=0;doc["retain"]=false;}
    if(std::string(e.component)=="number") {doc["min"]=e.minimum;doc["max"]=e.maximum;doc["step"]=e.step;doc["mode"]="box";doc["optimistic"]=false;doc["command_template"]="{{ value | int }}";}
    if(std::string(e.component)=="select") {auto options=doc["options"].to<JsonArray>();options.add("P1");options.add("P2");options.add("P3");doc["optimistic"]=false;}
    if(std::string(e.component)=="button") doc["payload_press"]="PRESS";
    if(std::string(e.component)=="switch"){
        doc["payload_on"]="true";doc["payload_off"]="false";doc["state_on"]="true";doc["state_off"]="false";doc["optimistic"]=false;
        if(jsonMode)doc["value_template"]="{{ 'true' if value_json.power else 'false' }}";
    }
}
}
