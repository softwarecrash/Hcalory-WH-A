#pragma once
// Board defaults are supplied by build_flags in platformio.ini.
#if !defined(PIN_HEATER_RX_DEFAULT) || !defined(PIN_HEATER_TX_DEFAULT) || !defined(PIN_HEATER_NSLP_DEFAULT) || !defined(PIN_DS18B20) || !defined(PIN_LED_STATUS) || !defined(PIN_TANK_TRIG_DEFAULT) || !defined(PIN_TANK_ECHO_DEFAULT)
#error "Define board pin defaults in platformio.ini"
#endif
