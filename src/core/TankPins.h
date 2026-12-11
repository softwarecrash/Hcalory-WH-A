#pragma once
#include "heater/HeaterPins.h"
namespace Tank {
inline bool outputPin(int pin) {return WhA::usablePin(pin);}
inline bool inputPin(int pin) {
#if defined(WH_A_BOARD_HOSYOND_4)
    return outputPin(pin) || pin==35 || pin==39;
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
    return outputPin(pin);
#else
    return outputPin(pin) || pin==34 || pin==35 || pin==36 || pin==39;
#endif
}
inline bool pinsValid(int trig,int echo,int rx,int tx,int nslp,int ds,int led) {
    return outputPin(trig) && inputPin(echo) && trig!=echo &&
        trig!=rx && trig!=tx && trig!=nslp && trig!=ds && trig!=led &&
        echo!=rx && echo!=tx && echo!=nslp && echo!=ds && echo!=led;
}
}
