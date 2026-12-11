#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <espMqttClientAsync.h>
#include <atomic>
#include "core/SettingsPrefs.h"
#include "heater/WhAHeater.h"
#include "core/TankSensor.h"
class TemperatureSensors;

class HeaterMqtt {
public:
    void begin(Settings &settings, WhAHeater &heater, TankSensor &tank,TemperatureSensors *temperatures=nullptr);
    void loop(bool networkReady);
    bool connected() const { return client.connected(); }
    bool configured() const { return enabled; }
private:
    struct Message { char topic[128] = {}; char payload[513] = {}; uint32_t at=0, generation=0; bool retained=false, duplicate=false; } assembly;
    struct Pending { uint32_t id=0; bool active=false; String requestId, result; } power, settingsCommand;
    espMqttClientAsync client;
    WhAHeater *heater = nullptr;
    TankSensor *tank = nullptr;
    TemperatureSensors *temperatures = nullptr;
    QueueHandle_t incoming = nullptr;
    size_t assembled = 0;
    std::atomic<uint32_t> generation{0};
    std::atomic<bool> connectedEvent{false}, discoveryRequested{false};
    std::atomic<uint32_t> dropped{0};
    String host, username, password, base, deviceId, deviceName, willTopic;
    bool enabled=false, discovery=false, hadNetwork=false;
    uint32_t lastConnect=0, lastSample=0, lastPublish=0, heartbeatMs=30000, discoveryAt=0;
    int discoveryIndex=-1;
    String lastState;
    void message(const espMqttClientTypes::MessageProperties &, const char *, const uint8_t *, size_t, size_t, size_t);
    bool publish(const String &topic, const String &payload, bool retain=true);
    void handle(const Message &message);
    void publishResult(JsonDocument &result);
    void observe(Pending &pending, JsonVariantConst actual, const char *kind);
    void discoverOne();
};
