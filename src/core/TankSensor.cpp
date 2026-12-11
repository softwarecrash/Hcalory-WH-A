#include "TankSensor.h"
#include "core/TankPins.h"
#include "core/LogSerial.h"
#include <driver/gpio.h>
void TankSensor::begin(Settings &settings) {
    configured=settings.get.tankEnabled();
    trig=settings.get.tankTrigPin();echo=settings.get.tankEchoPin();
    emptyCm=settings.get.tankEmptyCm();fullCm=settings.get.tankFullCm();capacityL=settings.get.tankCapacityL();
    if(!configured)return;
    if(!Tank::calibrationValid(emptyCm,fullCm,capacityL)){state.status="invalid_calibration";return;}
    if(!Tank::pinsValid(trig,echo,settings.get.heaterRxPin(),settings.get.heaterTxPin(),settings.get.heaterNslpPin(),
        settings.get.ds18b20Pin(),settings.get.statusLedPin())){state.status="pin_conflict";LogSerial.println("[Tank] Disabled: invalid or conflicting GPIOs");return;}
    pinMode(trig,OUTPUT);digitalWrite(trig,LOW);pinMode(echo,INPUT);
    attachInterruptArg(echo,echoInterrupt,this,CHANGE);
    enabled=true;state.status="waiting_for_echo";lastTrigger=millis()-1000;
    LogSerial.printf("[Tank] SR04 enabled TRIG=%d ECHO=%d empty=%.1fcm full=%.1fcm\n",trig,echo,emptyCm,fullCm);
}
void ARDUINO_ISR_ATTR TankSensor::echoInterrupt(void *arg) {
    auto *self=static_cast<TankSensor *>(arg);
    const uint32_t now=micros();const bool high=gpio_get_level(static_cast<gpio_num_t>(self->echo));
    portENTER_CRITICAL_ISR(&self->mux);
    if(self->armed) {
        if(high){self->riseAt=now;self->riseSeen=true;}
        else if(self->riseSeen){self->pulseWidth=now-self->riseAt;self->ready=true;self->armed=false;}
    }
    portEXIT_CRITICAL_ISR(&self->mux);
}
void TankSensor::failure(const char *reason) {
    portENTER_CRITICAL(&mux);state.reading.fail();state.status=reason;portEXIT_CRITICAL(&mux);
}
void TankSensor::loop() {
    if(!enabled)return;
    const uint32_t now=millis();bool havePulse;uint32_t width;
    portENTER_CRITICAL(&mux);havePulse=ready;width=pulseWidth;ready=false;portEXIT_CRITICAL(&mux);
    if(waiting && havePulse) {
        waiting=false;const double cm=width/58.0;
        if(Tank::distanceValid(cm)) {
            portENTER_CRITICAL(&mux);state.reading.add(cm,now);state.status="ok";portEXIT_CRITICAL(&mux);
        } else failure("out_of_range");
    } else if(waiting && now-lastTrigger>=30) {
        portENTER_CRITICAL(&mux);armed=false;ready=false;portEXIT_CRITICAL(&mux);
        waiting=false;failure("no_echo");
    }
    if(!waiting && now-lastTrigger>=1000) {
        lastTrigger=now;
        if(digitalRead(echo)==HIGH){failure("echo_stuck_high");return;}
        portENTER_CRITICAL(&mux);armed=true;riseSeen=false;ready=false;portEXIT_CRITICAL(&mux);
        waiting=true;
        // Only the 10 us trigger is timed synchronously; echo capture never blocks.
        digitalWrite(trig,HIGH);delayMicroseconds(10);digitalWrite(trig,LOW);
    }
}
void TankSensor::writeStatus(JsonDocument &doc) {
    Snapshot s;portENTER_CRITICAL(&mux);s=state;portEXIT_CRITICAL(&mux);
    const bool available=enabled && s.reading.available(millis());
    doc["tank_enabled"]=configured;doc["tank_available"]=available;doc["tank_status"]=s.status;
    doc["tank_distance_cm"]=nullptr;doc["tank_level_percent"]=nullptr;doc["tank_volume_l"]=nullptr;
    if(available){
        const double percent=Tank::levelPercent(s.reading.distance,emptyCm,fullCm);
        doc["tank_distance_cm"]=round(s.reading.distance*10)/10.0;
        doc["tank_level_percent"]=round(percent*10)/10.0;
        if(capacityL>0)doc["tank_volume_l"]=round(capacityL*percent/100.0*100)/100.0;
    }
}
