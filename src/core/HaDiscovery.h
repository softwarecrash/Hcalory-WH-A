#pragma once
#include <ArduinoJson.h>
#include <string>
#include "heater/HeaterLimits.h"
namespace WhAHA {
struct Entity { const char *component, *key, *name, *field, *unit, *command; int minimum, maximum, step; };
const Entity entities[] = {
    {"sensor","tank_level","Tank level","tank_level_percent","%",nullptr,0,0,0},
    {"sensor","tank_distance","Tank distance","tank_distance_cm","cm",nullptr,0,0,0},
    {"sensor","tank_volume","Tank contents (estimated)","tank_volume_l","L",nullptr,0,0,0},
    {"sensor","voltage","Supply voltage","supply_voltage_v","V",nullptr,0,0,0},
    {"sensor","exhaust","Exhaust temperature (experimental)","exhaust_temperature_c","°C",nullptr,0,0,0},
    {"sensor","byte7","Byte 7 temperature (experimental)","sensor_byte7_fahrenheit_c","°C",nullptr,0,0,0},
    {"sensor","byte12","Byte 12 temperature (experimental)","sensor_byte12_fahrenheit_c","°C",nullptr,0,0,0},
    {"sensor","state","Heater state","heater_state",nullptr,nullptr,0,0,0},
    {"sensor","raw_byte_2","Byte 2 (unassigned)","raw_byte_2",nullptr,nullptr,0,0,0},
    {"sensor","raw_byte_3","Status byte 3 (raw)","raw_byte_3",nullptr,nullptr,0,0,0},
    {"sensor","raw_byte_11","Byte 11 (unassigned)","raw_byte_11",nullptr,nullptr,0,0,0},
    {"sensor","raw_byte_13","Byte 13 (unassigned)","raw_byte_13",nullptr,nullptr,0,0,0},
    {"sensor","raw_byte_15","Byte 15 (unassigned)","raw_byte_15",nullptr,nullptr,0,0,0},
    {"sensor","raw_byte_17","Byte 17 (unassigned)","raw_byte_17",nullptr,nullptr,0,0,0},
    {"sensor","fault","Fault","fault",nullptr,nullptr,0,0,0},
    {"select","program","Program","mode",nullptr,"mode",0,0,0},
    {"number","time","P1 heating time","heating_time_minutes","min","time",10,90,10},
    {"number","p1_max","P1 maximum temperature","p1_max_temperature_c","°C","p1_max",WhA::MinTemperatureC,WhA::MaxTemperatureC,1},
    {"number","minimum","P2/P3 minimum temperature","min_temperature_c","°C","min",WhA::MinTemperatureC,WhA::MaxTemperatureC,1},
    {"number","maximum","P2/P3 maximum temperature","max_temperature_c","°C","max",WhA::MinTemperatureC,WhA::MaxTemperatureC,1},
    {"button","start","Start heater",nullptr,nullptr,"start",0,0,0},
    {"button","stop","Stop heater",nullptr,nullptr,"stop",0,0,0}
};
constexpr int entityCount = sizeof(entities)/sizeof(entities[0]);

inline void build(int index, const char *deviceId, const char *deviceName, const char *base, const char *willTopic, const char *version, JsonDocument &doc) {
    const Entity &e=entities[index];
    doc.clear();doc["name"]=e.name;doc["unique_id"]=std::string(deviceId)+"_"+e.key;
    JsonObject device=doc["device"].to<JsonObject>();device["identifiers"].to<JsonArray>().add(deviceId);
    device["name"]=deviceName;device["manufacturer"]="Hcalory";device["model"]="WH-A ESP bridge";device["sw_version"]=version;
    doc["availability_mode"]="all";
    JsonArray availability=doc["availability"].to<JsonArray>();
    availability.add<JsonObject>()["topic"]=willTopic;
    JsonObject data=availability.add<JsonObject>();data["topic"]=std::string(base)+"/status";
    const bool isTank=std::string(e.key).find("tank_")==0;
    std::string condition=isTank ? "value_json.tank_available" : "value_json.heater_connected";
    if(std::string(e.key)=="tank_volume")condition+=" and value_json.tank_volume_l is not none";
    if(e.command) {
        condition=std::string("value_json.")+(std::string(e.key)=="start"?"can_start":std::string(e.key)=="stop"?"can_stop":"can_settings");
        if(std::string(e.key)=="time" || std::string(e.key)=="p1_max") condition+=" and value_json.mode == 'P1'";
        if(std::string(e.key)=="minimum" || std::string(e.key)=="maximum") condition+=" and value_json.mode in ['P2','P3']";
    }
    data["value_template"]=std::string("{{ 'online' if ")+condition+" else 'offline' }}";
    if(e.field) {
        doc["state_topic"]=std::string(base)+"/status";
        if(std::string(e.key)=="fault") doc["value_template"]="{{ value_json.fault.code if value_json.fault and value_json.fault.code else 'None' }}";
        else doc["value_template"]=std::string("{{ value_json.")+e.field+" }}";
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
}
}
