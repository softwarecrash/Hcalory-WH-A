#pragma once
#include "pins.h"

namespace WhA {
// Board-specific exposed GPIOs; reserve USB, flash, boot and sensor pins.
inline bool usablePin(int pin) {
#if defined(WH_A_BOARD_HOSYOND_4)
    const bool outputCapable = pin==18 || pin==19 || pin==21 || pin==23 || pin==25 || pin==32;
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
    const bool outputCapable = pin == 0 || pin == 1 || (pin >= 3 && pin <= 7) ||
        pin == 10 || pin == 20 || pin == 21;
#else
    const bool outputCapable = pin == 4 || pin == 5 || pin == 13 || pin == 14 ||
        (pin >= 16 && pin <= 19) || (pin >= 21 && pin <= 23) ||
        (pin >= 25 && pin <= 27) || pin == 32 || pin == 33;
 #endif
    return outputCapable && pin != PIN_DS18B20 && pin != PIN_LED_STATUS;
}
inline bool inputPin(int pin) {
#if defined(WH_A_BOARD_HOSYOND_4)
    return usablePin(pin) || pin==35 || pin==39;
#else
    return usablePin(pin);
#endif
}
inline bool validPins(int rx, int tx, int nslp) {
    return inputPin(rx) && usablePin(tx) && rx != tx &&
        (nslp == -1 || (usablePin(nslp) && nslp != rx && nslp != tx));
}
}
