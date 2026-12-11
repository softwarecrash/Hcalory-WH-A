#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "core/SettingsPrefs.h"
#include "core/TankModel.h"
class TankSensor {
public:
    void begin(Settings &settings);
    void loop();
    void writeStatus(JsonDocument &doc);
private:
    static void ARDUINO_ISR_ATTR echoInterrupt(void *arg);
    int trig=-1,echo=-1;
    bool configured=false,enabled=false,waiting=false;
    double emptyCm=40,fullCm=5,capacityL=0;
    uint32_t lastTrigger=0;
    struct Snapshot {Tank::Reading reading; const char *status="disabled";} state;
    portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
    volatile bool armed=false,riseSeen=false,ready=false;
    volatile uint32_t riseAt=0,pulseWidth=0;
    void failure(const char *reason);
};
