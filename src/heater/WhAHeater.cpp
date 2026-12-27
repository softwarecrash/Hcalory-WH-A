#include "WhAHeater.h"
#include "WhARawTelemetry.h"
#include <driver/gpio.h>
#include "pins.h"
#include "HeaterPins.h"
#include "core/LogSerial.h"

namespace {
void logFrame(const char *source,const uint8_t *frame,size_t length=WhA::FrameSize){
    char hex[WhA::FrameSize*3];
    for(size_t i=0;i<length;++i)
        snprintf(hex+i*3,4,"%02X%s",frame[i],i+1==length?"":" ");
    LogSerial.printf("WH-A %s %s\n",source,hex);
}
}

void WhAHeater::logRawRx(){
    if(!rawRxSize)return;
    logFrame("BUS",rawRx,rawRxSize);rawRxSize=0;
}

void WhAHeater::begin(int rx, int tx, int enable, const String &mode, uint32_t interval) {
    rxPin = rx; txPin = tx; enablePin = enable;
    if (!WhA::validPins(rx, tx, enable)) {
        LogSerial.println("WH-A disabled: invalid UART/NSLP pin configuration"); return;
    }
    passive = mode == "PASSIVE";
    automatic = mode != "POLL";
    intervalMs = interval < 1000 ? 1000 : interval;
    // TXD must already be high at the rising NSLP edge (TJA1020 normal slope).
    pinMode(tx, OUTPUT); digitalWrite(tx, HIGH);
    if (enable >= 0) { pinMode(enable, OUTPUT); digitalWrite(enable, LOW); delay(2); }
    uart.setRxBufferSize(512);
    uart.begin(9600, SERIAL_8N1, rx, tx);
#if defined(WH_A_BOARD_HOSYOND_4)
    // GPIO35/39 are input-only and have no internal pull-up.
    if (rx < 34) gpio_pullup_en(static_cast<gpio_num_t>(rx));
#else
    gpio_pullup_en(static_cast<gpio_num_t>(rx));
#endif
    // External 3.3-V RXD pull-up is still required.
    if (enable >= 0) { digitalWrite(enable, HIGH); delay(2); }
    startedAt = lastRx = millis();
    enabled = state.enabled = true;
    LogSerial.printf("WH-A: 9600 8N1 RX=%d TX=%d NSLP=%d mode=%s\n", rx, tx, enable,
                  passive ? "PASSIVE" : automatic ? "AUTO" : "POLL");
}

void WhAHeater::receive(const uint8_t *f, uint32_t now) {
    if (f[0] == 0xFA) {
        // Consume only one matching local echo during this transaction.
        // A busy loop may drain UART later than the previous 100 ms limit.
        const bool echo = haveTx && echoPending && now - lastSent < 700 && !memcmp(f, lastTx, 20);
        if (echo) echoPending = false;
        logFrame(echo?"ECHO":"DISPLAY",f);
        if (!echo) {
            seenDisplay = true; displayAt = now;
            portENTER_CRITICAL(&mux);
            state.seenDisplay = true; state.displayAt = now;
            portEXIT_CRITICAL(&mux);
        }
        return;
    }
    // Keep every valid reply visible, including commands not mapped yet.
    logFrame("RX",f);
    if(replyObserver)replyObserver(replyContext,f);
    // Only the observed status/settings replies carry the mapped payload.
    if (f[1] != 0xC0 && f[1] != 0xD0 && f[1] != 0xD1 && f[1] != 0xB0 && f[1] != 0xB3 && f[1] != 0xA1 && f[1] != 0xA0) return;
    portENTER_CRITICAL(&mux);
    memcpy(state.frame, f, 20); state.receivedAt = now; state.haveFrame = true;
    ++state.received;
    state.power.observe(f, now);
    state.settings.observe(f, now);
    state.priming.observe(f,now);
    portEXIT_CRITICAL(&mux);
    if (awaiting && f[1] == expectedReply) awaiting = false;
}

void WhAHeater::loop() {
    if (!enabled) return;
    uint32_t now = millis();
    if(rawRxSize&&now-lastByte>=8)logRawRx();
    if (now - lastByte > 50) parser.reset();
    uint8_t frame[20];
    while (uart.available()) {
        const int byte = uart.read();
        if (byte < 0) break;
        lastRx = lastByte = now = millis();
        rawRx[rawRxSize++]=static_cast<uint8_t>(byte);
        if(rawRxSize==sizeof(rawRx))logRawRx();
        if (parser.push(static_cast<uint8_t>(byte), frame)) receive(frame, now);
    }
    if (awaiting && now - lastSent >= 700) {
        awaiting = false;
        portENTER_CRITICAL(&mux); ++state.timeouts; portEXIT_CRITICAL(&mux);
    }
    // Never preempt an observed display request/response exchange. AUTO yields
    // to the display; POLL requires the display disconnected (no arbitration).
    const bool displayOwnsBus = seenDisplay && now - displayAt < 2500;
    WhA::PowerCommand command;
    WhA::SettingsCommand settings;
    WhA::PrimingCommand priming;
    bool fresh = false;
    uint8_t currentState = 0;
    portENTER_CRITICAL(&mux);
    if(state.priming.stopping()&&state.power.stage==WhA::PowerCommand::Queued&&state.power.code==0xA0)state.power.changedAt=now;
    state.power.expire(now);
    state.settings.expire(now);
    state.priming.tick(now,!passive&&!(automatic&&displayOwnsBus));
    if(state.priming.wantsOn()&&state.haveFrame&&state.frame[3]!=0xF0&&state.frame[3]!=0xF4)
        state.priming.stop(now,"heater_state_changed");
    priming=state.priming;
    settings = state.settings;
    command = state.power;
    fresh = state.haveFrame && now - state.receivedAt < 5000;
    currentState = state.frame[3];
    portEXIT_CRITICAL(&mux);
    const bool ready = !passive && !awaiting && now - startedAt >= 2500 &&
        now - lastRx >= 150 && digitalRead(rxPin) == HIGH &&
        !(automatic && displayOwnsBus);
    if(priming.busy()){
        // D1 is the repeating service command; D0 ends the priming session.
        const int code=priming.due(now);
        if(ready&&code>=0){
            bool claimed=false;
            portENTER_CRITICAL(&mux);
            if(state.priming.id==priming.id&&state.priming.due(now)==code){
                const bool on=code==0xD1;
                if(on&&(!fresh||(currentState!=0xF0&&currentState!=0xF4)))state.priming.stop(now,"fresh_priming_status_required");
                else{state.priming.sent(now,on,true);claimed=true;}
            }
            portEXIT_CRITICAL(&mux);
            if(claimed){
                WhA::primingRequest(frame,code==0xD1);memcpy(lastTx,frame,20);haveTx=echoPending=true;
                lastSent=now;expectedReply=code;
                awaiting=uart.write(frame,sizeof(frame))==sizeof(frame);
                logFrame(awaiting?"TX":"TX-INCOMPLETE",frame);
                if(!awaiting){portENTER_CRITICAL(&mux);if(state.priming.id==priming.id)state.priming.sent(now,code==0xD1,false);portEXIT_CRITICAL(&mux);}
            }
        }
    } else if (ready && command.stage == WhA::PowerCommand::Queued) {
        // Request may have aged or changed state since the web request arrived.
        const bool startAllowed = command.code != 0xA1 || (fresh && currentState == 0xF0);
        portENTER_CRITICAL(&mux);
        if (state.power.id == command.id && state.power.stage == WhA::PowerCommand::Queued) {
            if (startAllowed) {
                // Claim once under the lock; no UART operations inside it.
                state.power.stage = WhA::PowerCommand::Sent;
                state.power.changedAt = now;
            } else state.power.stage = WhA::PowerCommand::Expired;
        } else command.stage = WhA::PowerCommand::None;
        portEXIT_CRITICAL(&mux);
        if (startAllowed && command.stage == WhA::PowerCommand::Queued) {
            WhA::powerRequest(frame, command.code == 0xA1);
            memcpy(lastTx, frame, 20); haveTx = echoPending = true;
            lastSent = now; expectedReply = command.code;
            const size_t written = uart.write(frame, sizeof(frame));
            awaiting = written == sizeof(frame);
            logFrame(awaiting?"TX":"TX-INCOMPLETE",frame);
            portENTER_CRITICAL(&mux);
            if (state.power.id == command.id) state.power.sent(now, awaiting);
            portEXIT_CRITICAL(&mux);
            LogSerial.printf("WH-A TX power %s id=%lu\n", command.code == 0xA1 ? "ON" : "OFF",
                          static_cast<unsigned long>(command.id));
        }
    } else if (ready && !command.pending() && settings.stage == WhA::PowerCommand::Queued) {
        bool claimed = false;
        portENTER_CRITICAL(&mux);
        if (state.settings.id == settings.id && state.settings.stage == WhA::PowerCommand::Queued) {
            state.settings.stage = fresh ? WhA::PowerCommand::Sent : WhA::PowerCommand::Expired;
            state.settings.changedAt = now;
            claimed = fresh;
        }
        portEXIT_CRITICAL(&mux);
        if (claimed) {
            WhA::settingsRequest(frame, settings.program, settings.first, settings.second);
            memcpy(lastTx, frame, 20); haveTx = echoPending = true;
            lastSent = now; expectedReply = 0xB0;
            awaiting = uart.write(frame, sizeof(frame)) == sizeof(frame);
            logFrame(awaiting?"TX":"TX-INCOMPLETE",frame);
            portENTER_CRITICAL(&mux);
            if (state.settings.id == settings.id) state.settings.sent(now, awaiting);
            portEXIT_CRITICAL(&mux);
            LogSerial.printf("WH-A TX settings B0 P%u values=%u/%u id=%lu\n",
                settings.program + 1, settings.first, settings.second, static_cast<unsigned long>(settings.id));
        }
    } else if (ready && !command.pending() && !settings.pending() && now - lastSent >= intervalMs) {
        WhA::statusRequest(frame);
        memcpy(lastTx, frame, 20); haveTx = echoPending = true;
        lastSent = now; expectedReply = 0xC0;
        const size_t written = uart.write(frame, sizeof(frame));
        awaiting = written == sizeof(frame);
        logFrame(awaiting?"TX":"TX-INCOMPLETE",frame);
        portENTER_CRITICAL(&mux); if (awaiting) ++state.sent; portEXIT_CRITICAL(&mux);
        LogSerial.println("WH-A TX status request (C0)");
    }
    portENTER_CRITICAL(&mux);
    state.rejected = parser.rejected; state.waiting = awaiting;
    portEXIT_CRITICAL(&mux);
}

const char *WhAHeater::requestPower(bool on, uint32_t &id) {
    const uint32_t now = millis();
    const char *error = nullptr;
    portENTER_CRITICAL(&mux);
    if (!state.enabled || passive) error = "Heater bus is not configured for sending.";
    else if (automatic && state.seenDisplay && now - state.displayAt < 2500)
        error = "Original display is active. Disconnect it for ESP control.";
    else if(on&&(state.priming.busy()||state.priming.possibleActive))error="Stop fuel priming before starting the heater.";
    else if (on && state.settings.pending()) error = "Settings command is pending.";
    else if (on && (!state.haveFrame || now - state.receivedAt >= 5000 || state.frame[3] != 0xF0))
        error = "Start requires a fresh idle status.";
    else if (!state.power.queue(on, now)) error = "A power command is already pending.";
    else {
        id = state.power.id;
        if(!on&&(state.priming.busy()||state.priming.possibleActive||(state.haveFrame&&state.frame[3]==0xF4)))state.priming.stop(now,"heater_stop");
        if (!on && state.settings.pending()) state.settings.stage = WhA::PowerCommand::Expired;
    }
    portEXIT_CRITICAL(&mux);
    return error;
}

const char *WhAHeater::requestSettings(int program, int first, int second, uint32_t &id) {
    if (!WhA::validSettings(program, first, second)) return "Invalid settings: time 10-90 in steps of 10; temperatures 30-85 C; min <= max.";
    const uint32_t now = millis();
    const char *error = nullptr;
    portENTER_CRITICAL(&mux);
    if (!state.enabled || passive) error = "Heater bus is not configured for sending.";
    else if (automatic && state.seenDisplay && now - state.displayAt < 2500) error = "Original display is active. Disconnect it for ESP control.";
    else if(state.priming.busy()||state.priming.possibleActive||(state.haveFrame&&state.frame[3]==0xF4))error="Stop fuel priming before changing settings.";
    else if (!state.haveFrame || now - state.receivedAt >= 5000) error = "Settings require a fresh heater status.";
    else if (state.power.pending() || state.settings.pending()) error = "Another command is pending.";
    else if (state.settings.queueSettings(program, first, second, now)) id = state.settings.id;
    else error = "Settings could not be queued.";
    portEXIT_CRITICAL(&mux);
    return error;
}

const char *WhAHeater::requestPriming(bool on,uint32_t &id){
    const uint32_t now=millis();const char *error=nullptr;
    portENTER_CRITICAL(&mux);
    const bool fresh=state.haveFrame&&now-state.receivedAt<5000;
    if(!state.enabled||passive)error="Heater bus is not configured for sending.";
    else if(automatic&&state.seenDisplay&&now-state.displayAt<2500)error="Original display is active. Disconnect it for ESP control.";
    else if(on&&(!fresh||state.frame[3]!=0xF0))error="Fuel priming requires a fresh idle status.";
    else if(on&&(state.power.pending()||state.settings.pending()))error="Another command is pending.";
    else if(!on&&!state.priming.busy()&&!state.priming.possibleActive&&!(fresh&&state.frame[3]==0xF4))error="Fuel priming is not active.";
    else if(!state.priming.queue(on,now))error="A priming session is already active.";
    else{id=state.priming.id;if(!on&&state.settings.pending())state.settings.stage=WhA::PowerCommand::Expired;}
    portEXIT_CRITICAL(&mux);return error;
}

void WhAHeater::writeStatus(JsonDocument &doc) {
    Snapshot s;
    portENTER_CRITICAL(&mux); s = state; portEXIT_CRITICAL(&mux);
    const uint32_t age = millis() - s.receivedAt;
    // Allow at least two missed scheduled polls, including the reply window.
    const uint32_t staleAfter = max(5000UL, intervalMs * 3UL + 700UL);
    const bool connected = s.haveFrame && age < staleAfter;
    doc["heater_connected"] = connected;
    WhA::writeRawTelemetry(doc,s.frame,connected);
    const bool displayActive = automatic && s.seenDisplay && millis() - s.displayAt < 2500;
    const bool canSend = s.enabled && !passive && !displayActive;
    doc["can_start"] = canSend && connected && s.frame[3] == 0xF0 && !s.power.pending() && !s.settings.pending() && !s.priming.busy() && !s.priming.possibleActive;
    doc["can_settings"] = canSend && s.haveFrame && age < 5000 && s.frame[3]!=0xF4 && !s.power.pending() && !s.settings.pending() && !s.priming.busy() && !s.priming.possibleActive;
    doc["fuel_priming"]=nullptr;if(connected)doc["fuel_priming"]=s.frame[3]==0xF4;
    doc["can_priming_on"]=canSend&&s.haveFrame&&age<5000&&s.frame[3]==0xF0&&!s.power.pending()&&!s.settings.pending()&&!s.priming.busy()&&!s.priming.possibleActive;
    doc["can_priming_off"]=canSend&&(s.priming.busy()||s.priming.possibleActive||(connected&&s.frame[3]==0xF4));
    JsonObject prime=doc["priming_command"].to<JsonObject>();
    prime["id"]=s.priming.id;prime["result"]=s.priming.result();prime["requested_on"]=s.priming.wantsOn();
    prime["owns_session"]=s.priming.busy();prime["reason"]=s.priming.reason;
    prime["possible_active"]=s.priming.possibleActive;
    prime["remaining_seconds"]=s.priming.remainingSeconds(millis());prime["limit_seconds"]=WhA::PrimingCommand::LimitMs/1000;
    JsonObject settings = doc["settings_command"].to<JsonObject>();
    settings["id"] = s.settings.id; settings["result"] = s.settings.result();
    settings["program"] = s.settings.program + 1;
    settings["first"] = s.settings.first; settings["second"] = s.settings.second;
    doc["can_stop"] = canSend && !(s.power.pending() && s.power.code == 0xA0);
    doc["control_reason"] = !s.enabled ? "Heater interface disabled" : passive ? "Listen-only mode" :
        displayActive ? "Original display active; disconnect for ESP control" : "";
    JsonObject power = doc["power_command"].to<JsonObject>();
    power["id"] = s.power.id; power["result"] = s.power.result();
    power["power"] = s.power.id ? (s.power.code == 0xA1 ? "on" : "off") : "";
    for (const char *name : {"mode", "heater_running", "cooldown", "current_temperature_c", "supply_voltage_v", "exhaust_temperature_c", "exhaust_raw",
         "sensor_byte7_raw", "sensor_byte12_raw", "sensor_byte7_temperature_c", "sensor_byte12_temperature_c",
         "heating_time_minutes", "remaining_seconds", "p1_max_temperature_c",
         "p3_min_temperature_c", "p3_max_temperature_c", "min_temperature_c",
         "max_temperature_c", "flow_temperature_c", "return_temperature_c", "fault"}) doc[name] = nullptr;
    JsonObject link = doc["heater_link"].to<JsonObject>();
    link["enabled"] = s.enabled; link["baud"] = 9600;
    link["mode"] = passive ? "PASSIVE" : automatic ? "AUTO" : "POLL";
    link["rx_pin"] = rxPin; link["tx_pin"] = txPin; link["nslp_pin"] = enablePin;
    link["poll_interval_ms"] = intervalMs;
    link["stale_after_ms"] = staleAfter;
    link["received_frames"] = s.received; link["sent_queries"] = s.sent;
    link["rejected_frames"] = s.rejected; link["timeouts"] = s.timeouts;
    link["waiting"] = s.waiting;
    link["last_response_age_ms"] = nullptr;
    if (s.haveFrame) {
        link["last_response_age_ms"] = age;
        char hex[60];
        for (size_t i = 0; i < 20; ++i) snprintf(hex + i * 3, 4, "%02X%s", s.frame[i], i == 19 ? "" : " ");
        link["last_frame"] = hex;
    }
    if (!connected) return;
    const uint8_t *f = s.frame;
    // Byte 7 matches the original controller display. Byte 12 remains provisional.
    doc["sensor_byte7_raw"] = f[7];
    doc["sensor_byte12_raw"] = f[12];
    const int waterTemperatureC = int(f[7]) - 50;
    doc["current_temperature_c"] = waterTemperatureC;
    doc["sensor_byte7_temperature_c"] = waterTemperatureC;
    doc["sensor_byte12_temperature_c"] = int(f[12]) - 50;
    doc["supply_voltage_v"] = f[6] + f[5] / 100.0;
    doc["exhaust_raw"] = f[14];
    doc["exhaust_temperature_c"] = WhA::exhaustTemperatureC(f[14]);
    doc["exhaust_temperature_experimental"] = true;
    doc["state_raw"] = f[3];
    doc["cooldown"] = f[3] == 0xF1;
    doc["heater_state"] = f[3] == 0xF0 ? "Idle" : f[3] == 0xF1 ? "Cooldown" : f[3] == 0xF4 ? "Fuel priming" : f[3] == 0xF2 ? "Starting" :
                            f[3] == 0xF3 ? "Active" : WhA::faultMessage(f[3]) ? "Fault" : "Unknown";
    if (f[3] == 0xF0 || f[3] == 0xF1) doc["heater_running"] = false;
    else if (f[3] == 0xF3) doc["heater_running"] = true;
    if (f[4] <= 2) { char mode[3] = {'P', static_cast<char>('1' + f[4]), 0}; doc["mode"] = mode; }
    doc["heating_time_minutes"] = f[8];
    doc["p1_max_temperature_c"] = f[16];
    doc["min_temperature_c"] = f[10]; doc["max_temperature_c"] = f[9];
    if (f[4] == 1 || f[4] == 2) {
        doc["p3_min_temperature_c"] = f[10]; doc["p3_max_temperature_c"] = f[9];
    }
    if (const char *message = WhA::faultMessage(f[3])) {
        JsonObject fault = doc["fault"].to<JsonObject>();
        char code[4]; snprintf(code, sizeof(code), "E%02u", f[3]);
        fault["code"] = code; fault["message"] = message;
    } else if (f[3] == 0xF0 || f[3] == 0xF1 || f[3] == 0xF2) {
        JsonObject fault = doc["fault"].to<JsonObject>(); fault["code"] = nullptr; fault["message"] = nullptr;
    }
}
