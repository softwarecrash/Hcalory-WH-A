#pragma once
#include <ArduinoJson.h>
#include <cstring>
#include <string>

inline const char *decodeMqttCommand(const char *prefix, const char *topic, const char *payload,
                                    bool retained, bool duplicate, JsonDocument &request) {
    if (retained || duplicate) return "Retained or duplicate control ignored.";
    const std::string base(prefix), path(topic);
    if (path == base + "/set") {
        if (deserializeJson(request,payload) || !request.is<JsonObject>()) return "Invalid command JSON.";
        return nullptr;
    }
    const std::string control = base + "/control/";
    if (path.compare(0,control.size(),control)) return "Unknown command topic.";
    const std::string key = path.substr(control.size());
    if (key == "mode") {request["action"]="set_mode";request["mode"]=payload;}
    else if(key=="power"){
        if(strcmp(payload,"true")&&strcmp(payload,"false"))return "Expected true or false.";
        request["action"]="set_power";request["power"]=!strcmp(payload,"true")?"on":"off";request["confirmed"]=true;
    }
    else if (key == "start" || key == "stop") {
        if (strcmp(payload,"PRESS")) return "Expected PRESS.";
        request["action"]="set_power";request["power"]=key=="start"?"on":"off";request["confirmed"]=true;
    } else {
        JsonDocument value;
        if (deserializeJson(value,payload) || !value.is<int>()) return "Expected integer value.";
        const char *action=key=="time"?"set_heating_time":key=="p1_max"?"set_p1_max":key=="min"?"set_min_temperature":key=="max"?"set_max_temperature":nullptr;
        if (!action) return "Unknown control.";
        request["action"]=action;
        request[key=="time"?"heating_time_minutes":key=="min"?"min_temperature_c":"max_temperature_c"]=value.as<int>();
    }
    return nullptr;
}
