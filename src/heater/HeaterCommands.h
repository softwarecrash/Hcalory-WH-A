#pragma once
#include <ArduinoJson.h>
#include <cstring>
#include "WhAProtocol.h"

// Shared HTTP/MQTT validation and dispatch. The heater owns bus arbitration,
// freshness checks, queueing and readback; HTTP/MQTT acceptance is never state.
template <class Heater>
int executeHeaterCommand(Heater &heater, JsonVariantConst body, JsonDocument &result) {
    auto reject = [&](int status, const char *message) {
        result["accepted"] = false; result["result"] = "rejected";
        result["message"] = message; return status;
    };
    if (!body.is<JsonObjectConst>() || !body["action"].is<const char *>())
        return reject(400, "A JSON object with action is required.");
    const char *action = body["action"];
    uint32_t id = 0;
    const char *error = nullptr;
    const char *kind = "settings";
    if (!strcmp(action,"set_priming")) {
        const char *power=body["power"]|"";
        if(strcmp(power,"on")&&strcmp(power,"off"))return reject(400,"Priming power must be on or off.");
        kind="priming";error=heater.requestPriming(!strcmp(power,"on"),id);
    } else if (!strcmp(action, "set_power")) {
        const char *power = body["power"] | "";
        if (strcmp(power, "on") && strcmp(power, "off")) return reject(400, "Power must be on or off.");
        const bool on = !strcmp(power, "on");
        if (on && (!body["confirmed"].is<bool>() || !body["confirmed"].as<bool>()))
            return reject(400, "Confirm start explicitly.");
        kind = "power"; error = heater.requestPower(on, id);
    } else {
        JsonDocument status;
        heater.writeStatus(status);
        const char *mode = body["mode"] | status["mode"].template as<const char *>();
        int program = mode && !strcmp(mode,"P1") ? 0 : mode && !strcmp(mode,"P2") ? 1 : mode && !strcmp(mode,"P3") ? 2 : -1;
        if (program < 0) return reject(400, "A valid program and heater status are required.");
        int first = -1, second = -1;
        if (!strcmp(action,"set_settings")) {
            if (!body["mode"].is<const char *>()) return reject(400,"Mode is required.");
            const char *a = program == 0 ? "heating_time_minutes" : "max_temperature_c";
            const char *b = program == 0 ? "max_temperature_c" : "min_temperature_c";
            if (!body[a].is<int>() || !body[b].is<int>()) return reject(400,"Integer settings pair is required.");
            first = body[a]; second = body[b];
        } else {
            if (!status["heater_connected"].as<bool>()) return reject(409,"Fresh heater settings are unavailable.");
            const char *a = program == 0 ? "heating_time_minutes" : "max_temperature_c";
            const char *b = program == 0 ? "p1_max_temperature_c" : "min_temperature_c";
            if (!status[a].template is<int>() || !status[b].template is<int>()) return reject(409,"Settings pair is unavailable.");
            first = status[a]; second = status[b];
            if (!strcmp(action,"set_mode")) {
                // Explicit mode selection preserves the selected program's stored pair.
                if (!body["mode"].is<const char *>()) return reject(400,"Mode is required.");
            } else {
                const char *active = status["mode"] | "";
                if (strcmp(active,mode)) return reject(409,"Setting edit must target the active program.");
                const char *key = nullptr;
                int *target = nullptr;
                if (!strcmp(action,"set_heating_time") && program == 0) {key="heating_time_minutes";target=&first;}
                else if (!strcmp(action,"set_p1_max") && program == 0) {key="max_temperature_c";target=&second;}
                else if (!strcmp(action,"set_min_temperature") && program != 0) {key="min_temperature_c";target=&second;}
                else if (!strcmp(action,"set_max_temperature") && program != 0) {key="max_temperature_c";target=&first;}
                else return reject(400,"Unknown action or action unavailable in this program.");
                if (!body[key].is<int>()) return reject(400,"An integer setting is required.");
                *target = body[key].as<int>();
            }
        }
        if (!WhA::validSettings(program, first, second))
            return reject(400,"Time: 10-90 in steps of 10; temperatures: 30-85 C; min <= max.");
        error = heater.requestSettings(program, first, second, id);
    }
    if (error) return reject(409,error);
    result["accepted"] = true; result["id"] = id;
    result["kind"] = kind; result["result"] = "queued";
    return 202;
}
