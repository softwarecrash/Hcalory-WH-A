#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <espMqttClientAsync.h>
#include <atomic>
#include "core/SettingsPrefs.h"
#include "heater/WhAHeater.h"
#include "core/TankSensor.h"
#include "core/MqttRawFrames.h"
class TemperatureSensors;
class WiFiManager;

class HeaterMqtt {
public:
    void begin(Settings &settings, WhAHeater &heater, TankSensor &tank, const WiFiManager &network, TemperatureSensors *temperatures=nullptr);
    void loop(bool networkReady);
    bool connected() const { return client.connected(); }
    bool configured() const { return enabled; }
private:
    struct Message { char topic[128] = {}; char payload[513] = {}; uint32_t at=0, generation=0; bool retained=false, duplicate=false; } assembly;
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
    bool enabled=false, discovery=false, hadNetwork=false,jsonMode=false;
    uint32_t lastConnect=0, lastSample=0, lastPublish=0, heartbeatMs=30000, discoveryAt=0;
    int discoveryIndex=-1,discoveryCleanup=0;
    const WiFiManager *network = nullptr;
    String lastState, lastPublishedIp;
    JsonDocument scalarPublished,scalarPending;
    MqttRaw::Frames rawFrames;
    uint32_t rawGeneration=0;
    void queueRaw(const uint8_t *frame);
    void publishRaw();
    void publishScalars();
    void message(const espMqttClientTypes::MessageProperties &, const char *, const uint8_t *, size_t, size_t, size_t);
    bool publish(const String &topic, const String &payload, bool retain=true);
    void handle(const Message &message);
    void discoverOne();
};
