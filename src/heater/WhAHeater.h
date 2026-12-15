#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "WhAProtocol.h"
#include "WhAPriming.h"

class WhAHeater {
public:
    void begin(int rx, int tx, int enable, const String &mode, uint32_t interval);
    void loop();
    void writeStatus(JsonDocument &doc);
    using ReplyObserver=void(*)(void *,const uint8_t *);
    void setReplyObserver(ReplyObserver observer,void *context){replyObserver=observer;replyContext=context;}
    const char *requestSettings(int program, int first, int second, uint32_t &id);
    const char *requestPower(bool on, uint32_t &id);
    const char *requestPriming(bool on,uint32_t &id);
private:
    ReplyObserver replyObserver=nullptr;
    void *replyContext=nullptr;
    HardwareSerial uart{WH_A_UART_NUM};
    WhA::Parser parser;
    struct Snapshot {
        bool enabled = false, haveFrame = false, waiting = false;
        uint32_t receivedAt = 0, received = 0, sent = 0, rejected = 0, timeouts = 0;
        uint8_t frame[20] = {};
        bool seenDisplay = false;
        uint32_t displayAt = 0;
        WhA::PowerCommand power;
        WhA::SettingsCommand settings;
        WhA::PrimingCommand priming;
    } state;
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    bool enabled = false, passive = false, automatic = true, awaiting = false;
    bool seenDisplay = false;
    int rxPin = -1, txPin = -1, enablePin = -1;
    uint32_t intervalMs = 1000, startedAt = 0, lastRx = 0, lastByte = 0;
    uint32_t lastSent = 0, displayAt = 0;
    uint8_t lastTx[20] = {}, expectedReply = 0xC0;
    bool haveTx = false, echoPending = false;
    uint8_t rawRx[WhA::FrameSize] = {};
    size_t rawRxSize = 0;
    void logRawRx();
    void receive(const uint8_t *frame, uint32_t now);
};
