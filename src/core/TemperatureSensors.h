#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <OneWire.h>
class TemperatureSensors {
public:
    void begin(int pin,const String &flow,const String &returnRom);
    void assignments(const String &flow,const String &returnRom);
    void loop();
    void writeStatus(JsonDocument &doc);
    void requestScan();
    void writeDetected(JsonDocument &doc);
private:
    OneWire bus;
    int busPin = -1;
    bool scanRequested = false;
    bool scanRunning = false;
    bool busPresent = false;
    portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
    struct Snapshot { uint8_t rom[8][8]={};int count=0;uint8_t assigned[2][8]={};bool selected[2]={},valid[2]={};float c[2]={};uint32_t generation=0; } state;
    bool enabled=false,converting=false;
    uint32_t convertedAt=0,lastScan=0,lastCycle=0,cycleGeneration=0;
};
