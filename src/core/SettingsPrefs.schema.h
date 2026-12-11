#pragma once

#include "pins.h"

#define SETTINGS_ITEMS(X) \
  X(STRING, "network", "deviceName", deviceName, "Hcalory WH-A", 0, 0) \
  X(STRING, "network", "wifiSsid0", wifiSsid0, "", 0, 0) \
  X(STRING, "network", "wifiPassword0", wifiPassword0, "", 0, 0) \
  X(STRING, "network", "bssid0", wifiBssid0, "", 0, 0) \
  X(BOOL,   "network", "bssidLock", wifiBssidLock, false, 0, 1) \
  X(STRING, "network", "wifiSsid1", wifiSsid1, "", 0, 0) \
  X(STRING, "network", "wifiPassword1", wifiPassword1, "", 0, 0) \
  X(STRING, "network", "bssid1", wifiBssid1, "", 0, 0) \
  X(STRING, "network", "staticIP", staticIP, "", 0, 0) \
  X(STRING, "network", "staticGW", staticGW, "", 0, 0) \
  X(STRING, "network", "staticSN", staticSN, "", 0, 0) \
  X(STRING, "network", "staticDNS", staticDNS, "", 0, 0) \
  X(STRING, "network", "webUIuser", webUIuser, "", 0, 0) \
  X(STRING, "network", "webUIPassword", webUIPassword, "", 0, 0) \
  X(STRING, "network", "apPassword", apPassword, "", 0, 0) \
  X(BOOL,   "network", "ethEnabled", ethEnabled, HAS_LAN, 0, 1) \
  X(BOOL,   "mqtt", "SSLenabled", mqttSSL, false, 0, 1) \
  X(STRING, "mqtt", "host", mqttHost, "", 0, 0) \
  X(STRING, "mqtt", "user", mqttUser, "", 0, 0) \
  X(STRING, "mqtt", "password", mqttPassword, "", 0, 0) \
  X(UINT16, "mqtt", "port", mqttPort, 1883, 1, 65535) \
  X(STRING, "mqtt", "topic", mqttTopic, "hcalory-wh-a", 0, 0) \
  X(UINT16, "mqtt", "refresh", mqttRefresh, 30, 0, 86400) \
  X(BOOL,   "mqtt", "jsonMode", mqttJson, false, 0, 1) \
  X(BOOL,   "mqtt", "HAEnabled", mqttHAEnabled, false, 0, 1) \
  X(STRING, "mqtt", "triggerTopic", mqttTriggerPath, "", 0, 0) \
  X(BOOL,   "tank", "enabled", tankEnabled, false, 0, 1) \
  X(INT32,  "tank", "trigPin", tankTrigPin, PIN_TANK_TRIG_DEFAULT, -1, 48) \
  X(INT32,  "tank", "echoPin", tankEchoPin, PIN_TANK_ECHO_DEFAULT, -1, 48) \
  X(FLOAT,  "tank", "emptyCm", tankEmptyCm, 40.0f, 2.0f, 400.0f) \
  X(FLOAT,  "tank", "fullCm", tankFullCm, 5.0f, 2.0f, 400.0f) \
  X(FLOAT,  "tank", "capacityL", tankCapacityL, 0.0f, 0.0f, 10000.0f) \
  X(INT32,  "device", "uartRx", heaterRxPin, PIN_HEATER_RX_DEFAULT, -1, 48) \
  X(INT32,  "device", "uartTx", heaterTxPin, PIN_HEATER_TX_DEFAULT, -1, 48) \
  X(INT32,  "device", "uartDir", heaterNslpPin, PIN_HEATER_NSLP_DEFAULT, -1, 48) \
  X(STRING, "device", "protocol", heaterBusMode, "AUTO", 0, 0) \
  X(STRING, "device", "flowRom", flowSensorRom, "", 0, 0) \
  X(STRING, "device", "returnRom", returnSensorRom, "", 0, 0) \
  X(INT32,  "device", "ds18b20Pin", ds18b20Pin, PIN_DS18B20, -1, 48) \
  X(INT32,  "device", "statusLedPin", statusLedPin, PIN_LED_STATUS, -1, 48) \
  X(UINT16, "device", "statusLedBrightness", statusLedBrightness, 128, 0, 255) \
  X(UINT32, "device", "pollIntervalMs", pollIntervalMs, 1000, 1000, 5000)
