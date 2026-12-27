#include <Arduino.h>
#include <ArduinoJson.h>
#include <AsyncJson.h>
#include "core/LogSerial.h"
#include <errno.h>
#include <Update.h>
#include "core/FirmwareWriter.h"
#include "core/GitHubOtaUpdater.h"
#include "www.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <OneWire.h>
#include "core/TemperatureSensors.h"
#include <atomic>
#include <mutex>

#include "core/SettingsPrefs.h"
#include "core/WiFiManager.h"
#include "heater/WhAHeater.h"
#include "heater/HeaterPins.h"
#include "heater/HeaterCommands.h"
#include "core/HeaterMqtt.h"
#include "core/TankSensor.h"
#include "core/TankPins.h"
#if defined(WH_A_HAS_DISPLAY)
#include "display/LocalDisplay.h"
#endif

Settings _settings;

namespace
{
AsyncWebServer _server(80);
WhAHeater _heater;
HeaterMqtt _mqtt;
TemperatureSensors _temperatures;
TankSensor _tank;
#if defined(WH_A_HAS_DISPLAY)
LocalDisplay _display;
#endif
GitHubOtaUpdater _otaUpdater("softwarecrash", "Hcalory-WH-A", FIRMWARE_VERSION, FIRMWARE_TARGET);
std::atomic<uint32_t> g_restartAt{0};
WiFiManager _wifiManager(_server);
std::atomic<bool> g_pendingNetworkReconfigure{false};
std::atomic<uint32_t> g_networkReconfigureAt{0};

bool isAuthorized(AsyncWebServerRequest *request)
{
    return !*_settings.get.webUIuser() ||
           request->authenticate(_settings.get.webUIuser(), _settings.get.webUIPassword());
}
void updatePassword(AsyncWebServerRequest *request, const char *name,
                    void (SettingsSetter::*setter)(const String &))
{
    const String clearName = String(name) + "Clear";
    if (request->hasParam(clearName, true) && request->getParam(clearName, true)->value() == "1")
    {
        (_settings.set.*setter)("");
    }
    else if (request->hasParam(name, true) && !request->getParam(name, true)->value().isEmpty())
    {
        (_settings.set.*setter)(request->getParam(name, true)->value());
    }
}

bool validateApPassword(AsyncWebServerRequest *request)
{
    if (request->hasParam("apPassword", true))
    {
        const String &password = request->getParam("apPassword", true)->value();
        const size_t length = password.length();
        if (strlen(password.c_str()) != length || (length != 0 && (length < 8 || length > 63)))
        {
            request->send(400, "application/json", "{\"success\":false,\"message\":\"AP password must contain 8 to 63 characters.\"}");
            return false;
        }
    }
    return true;
}

namespace NetScanCache
{
std::mutex scanMutex;
String scanResult;
uint32_t resultAt = 0;
uint32_t startedAt = 0;
bool requested = false;
bool active = false;

void request(bool force)
{
    std::lock_guard<std::mutex> lock(scanMutex);
    if (!active && !requested &&
        (force || scanResult.isEmpty() || millis() - resultAt >= 10000)) {
        scanResult = "";
        requested = true;
    }
}

String result()
{
    std::lock_guard<std::mutex> lock(scanMutex);
    return scanResult;
}

void finish(const String &payload)
{
    scanResult = payload;
    resultAt = millis();
    active = false;
    _wifiManager.finishScan();
}

void loop()
{
    std::lock_guard<std::mutex> lock(scanMutex);
    if (requested) {
        requested = false;
        if (!_wifiManager.prepareScan()) {
            finish("{\"networks\":[],\"error\":\"Wi-Fi is busy or disabled\"}");
            return;
        }
        WiFi.scanDelete();
        startedAt = millis();
        active = true;
        if (WiFi.scanNetworks(true, true) < WIFI_SCAN_RUNNING) {
            finish("{\"networks\":[],\"error\":\"Could not start Wi-Fi scan\"}");
            return;
        }
    }
    if (!active) return;

    const int count = WiFi.scanComplete();
    if (count == WIFI_SCAN_RUNNING && _wifiManager.wifiEnabled() &&
        millis() - startedAt < 12000) return;

    if (count < 0 || !_wifiManager.wifiEnabled()) {
        esp_wifi_scan_stop();
        WiFi.scanDelete();
        finish("{\"networks\":[],\"error\":\"Wi-Fi scan failed\"}");
        return;
    }

    JsonDocument doc;
    JsonArray networks = doc["networks"].to<JsonArray>();
    for (int index = 0; index < count; ++index) {
        JsonObject entry = networks.add<JsonObject>();
        entry["ssid"] = WiFi.SSID(index);
        entry["rssi"] = WiFi.RSSI(index);
        entry["enc"] = WiFi.encryptionType(index) != WIFI_AUTH_OPEN;
        entry["bssid"] = WiFi.BSSIDstr(index);
    }
    WiFi.scanDelete();
    String payload;
    serializeJson(doc, payload);
    finish(payload);
}
} // namespace NetScanCache
}

#if defined(WH_A_HAS_DISPLAY)
void displayWifiScanStart(){NetScanCache::request(true);}
String displayWifiScanResults(){return NetScanCache::result();}
#endif


namespace
{
JsonDocument scanTemperatureSensors()
{
    JsonDocument result;
    _temperatures.writeDetected(result);
    return result;
}

void sendJson(AsyncWebServerRequest *request, const JsonDocument &document)
{
    String payload;
    serializeJson(document, payload);
    auto *response = request->beginResponse(200, "application/json", payload);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
}

bool validSensorChoice(JsonArrayConst detected, const String &choice, const char *saved)
{
    if (choice.isEmpty() || choice == saved)
        return true;
    for (const char *rom : detected)
        if (choice == rom) return true;
    return false;
}
}

void setup()
{
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
    // HWCDC otherwise waits up to 20 x 100 ms when its host stops reading.
    Serial.setTxTimeoutMs(0);
#endif
#if defined(WH_A_BOARD_HOSYOND_4)
    // Onboard amplifier is active-low; keep it and the RGB LEDs quiet.
    for (int pin : {4, 5, 16, 17, 22}) { pinMode(pin, OUTPUT); digitalWrite(pin, HIGH); }
#if !defined(WH_A_HAS_DISPLAY)
    pinMode(PIN_DISPLAY_BL, OUTPUT); digitalWrite(PIN_DISPLAY_BL, LOW);
#endif
#endif
    _settings.begin();
    _heater.begin(_settings.get.heaterRxPin(), _settings.get.heaterTxPin(),
                  _settings.get.heaterNslpPin(), _settings.get.heaterBusMode(),
                  _settings.get.pollIntervalMs());

    _tank.begin(_settings);
    _temperatures.begin(_settings.get.ds18b20Pin(),_settings.get.flowSensorRom(),_settings.get.returnSensorRom());
#if defined(WH_A_HAS_DISPLAY)
    _display.begin(_heater, _tank, _mqtt, _temperatures, _wifiManager);
#endif
    _wifiManager.begin();
    _mqtt.begin(_settings, _heater, _tank, _wifiManager, &_temperatures);
    _otaUpdater.begin([] { return _wifiManager.getConnectionState() && !_wifiManager.isInApMode(); });

    _server.addMiddleware([](AsyncWebServerRequest *request, ArMiddlewareNext next) {
        if (!isAuthorized(request))
        {
            request->requestAuthentication();
            return;
        }

        const String &path = request->url();
        if (_wifiManager.isInApMode() &&
            path != "/" && path != "/style.css" && path != "/backgroundCanvas.js" &&
            path != "/netlist" && path != "/netconf.json" && path != "/submitConfig" &&
            path != "/api/status")
        {
            request->redirect(String("http://") + WiFi.softAPIP().toString() + "/");
            return;
        }
        next();
    });

    auto sendAsset = [](AsyncWebServerRequest *request, const char *mime,
                        const uint8_t *data, size_t length) {
        auto *response = request->beginResponse(200, mime, data, length);
        response->addHeader("Content-Encoding", "gzip");
        response->addHeader("Cache-Control", "no-cache");
        request->send(response);
    };

    auto serveAsset = [sendAsset](const char *path, const char *mime,
                                 const uint8_t *data, size_t length) {
        _server.on(path, HTTP_GET, [=](AsyncWebServerRequest *request) {
            sendAsset(request, mime, data, length);
        });
    };

    _server.on("/", HTTP_GET, [sendAsset](AsyncWebServerRequest *request) {
        if (_wifiManager.isInApMode())
            sendAsset(request, wifi_html_gz_mime, wifi_html_gz, wifi_html_gz_len);
        else
            sendAsset(request, index_html_gz_mime, index_html_gz, index_html_gz_len);
    });
    serveAsset("/wifisetup", wifi_html_gz_mime, wifi_html_gz, wifi_html_gz_len);
    serveAsset("/status", index_html_gz_mime, index_html_gz, index_html_gz_len);
    serveAsset("/backgroundCanvas.js", backgroundCanvas_js_gz_mime, backgroundCanvas_js_gz, backgroundCanvas_js_gz_len);
    serveAsset("/controls.css", controls_css_gz_mime, controls_css_gz, controls_css_gz_len);
    serveAsset("/dashboard.js", dashboard_js_gz_mime, dashboard_js_gz, dashboard_js_gz_len);
    serveAsset("/device.html", device_html_gz_mime, device_html_gz, device_html_gz_len);
    serveAsset("/priming.js", priming_js_gz_mime, priming_js_gz, priming_js_gz_len);
    serveAsset("/firmware.html", firmware_html_gz_mime, firmware_html_gz, firmware_html_gz_len);
    serveAsset("/index.html", index_html_gz_mime, index_html_gz, index_html_gz_len);
    serveAsset("/mqtt.html", mqtt_html_gz_mime, mqtt_html_gz, mqtt_html_gz_len);
    serveAsset("/mqtt.js", mqtt_js_gz_mime, mqtt_js_gz, mqtt_js_gz_len);
    serveAsset("/tank.js", tank_js_gz_mime, tank_js_gz, tank_js_gz_len);
    serveAsset("/settings.html", settings_html_gz_mime, settings_html_gz, settings_html_gz_len);
    serveAsset("/style.css", style_css_gz_mime, style_css_gz, style_css_gz_len);
    serveAsset("/webserial.html", webserial_html_gz_mime, webserial_html_gz, webserial_html_gz_len);
    serveAsset("/webserial.js", webserial_js_gz_mime, webserial_js_gz, webserial_js_gz_len);
    serveAsset("/wifi.html", wifi_html_gz_mime, wifi_html_gz, wifi_html_gz_len);
    auto *commands = new AsyncCallbackJsonWebHandler("/api/commands",
        [](AsyncWebServerRequest *request, JsonVariant &body) {
            JsonDocument result;
            const int code = executeHeaterCommand(_heater, body, result);
            String json; serializeJson(result, json);
            auto *response = request->beginResponse(code, "application/json", json);
            response->addHeader("Cache-Control", "no-store"); request->send(response);
        });
    commands->setMethod(HTTP_POST);
    commands->setMaxContentLength(512);
    _server.addHandler(commands);
    _server.on("/api/log", HTTP_GET, [](AsyncWebServerRequest *request) {
        uint64_t cursor = 0;
        if (request->hasParam("since")) {
            const String value = request->getParam("since")->value();
            if (value.isEmpty() || value.length() > 20)
                return request->send(400, "text/plain", "Invalid log cursor.");
            for (size_t i = 0; i < value.length(); ++i)
                if (value[i] < '0' || value[i] > '9')
                    return request->send(400, "text/plain", "Invalid log cursor.");
            errno = 0;
            cursor = strtoull(value.c_str(), nullptr, 10);
            if (errno == ERANGE) return request->send(400, "text/plain", "Invalid log cursor.");
        }
        const LogChunk chunk = LogSerial.read(cursor);
        JsonDocument doc;
        doc["text"] = String(chunk.text, chunk.length);
        doc["next"] = chunk.next;
        doc["dropped"] = chunk.dropped;
        sendJson(request, doc);
    });
    _server.on("/api/heater/config", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        doc["rx"] = _settings.get.heaterRxPin();
        doc["tx"] = _settings.get.heaterTxPin();
        doc["nslp"] = _settings.get.heaterNslpPin();
        doc["mode"] = _settings.get.heaterBusMode();
        doc["interval"] = _settings.get.pollIntervalMs();
        JsonArray allowed = doc["allowedPins"].to<JsonArray>();
        for (int pin = 0; pin <= 39; ++pin)
            if (WhA::usablePin(pin) && (!_settings.get.tankEnabled() ||
                (pin != _settings.get.tankTrigPin() && pin != _settings.get.tankEchoPin()))) allowed.add(pin);
        JsonArray inputs = doc["allowedRxPins"].to<JsonArray>();
        for (int pin=0;pin<=39;++pin)
            if (WhA::inputPin(pin) && (!_settings.get.tankEnabled() ||
                (pin!=_settings.get.tankTrigPin() && pin!=_settings.get.tankEchoPin()))) inputs.add(pin);
        JsonObject defaults = doc["defaults"].to<JsonObject>();
        defaults["rx"] = PIN_HEATER_RX_DEFAULT;
        defaults["tx"] = PIN_HEATER_TX_DEFAULT;
        defaults["nslp"] = PIN_HEATER_NSLP_DEFAULT;
        sendJson(request, doc);
    });
    _server.on("/api/heater/config", HTTP_POST, [](AsyncWebServerRequest *request) {
        for (const char *name : {"rx", "tx", "nslp", "mode", "interval"})
            if (!request->hasParam(name, true))
                return request->send(400, "text/plain", "Pins, mode and interval are required.");
        auto parsePin = [request](const char *name, int &pin) {
            const String value = request->getParam(name, true)->value();
            pin = value.toInt();
            return value == String(pin);
        };
        int rx, tx, nslp;
        if (!parsePin("rx", rx) || !parsePin("tx", tx) || !parsePin("nslp", nslp) ||
            !WhA::validPins(rx, tx, nslp))
            return request->send(400, "text/plain", "Choose different available GPIOs for RX, TX and NSLP.");
        if (_settings.get.tankEnabled() &&
            (rx==_settings.get.tankTrigPin() || rx==_settings.get.tankEchoPin() ||
             tx==_settings.get.tankTrigPin() || tx==_settings.get.tankEchoPin() ||
             (nslp>=0 && (nslp==_settings.get.tankTrigPin() || nslp==_settings.get.tankEchoPin()))))
            return request->send(400,"text/plain","GPIO is reserved by the enabled tank sensor.");
        const String mode = request->getParam("mode", true)->value();
        const String value = request->getParam("interval", true)->value();
        const int interval = value.toInt();
        if ((mode != "AUTO" && mode != "PASSIVE" && mode != "POLL") ||
            value != String(interval) || interval < 1000 || interval > 5000)
            return request->send(400, "text/plain", "Invalid mode or interval (1000-5000 ms).");
        _settings.set.heaterBusMode(mode);
        _settings.set.pollIntervalMs(interval);
        _settings.set.heaterRxPin(rx);
        _settings.set.heaterTxPin(tx);
        _settings.set.heaterNslpPin(nslp);
        if (!_settings.save()) return request->send(500, "text/plain", "Could not save settings.");
        g_restartAt = millis() + 1500;
        request->send(200, "text/plain", "Heater connection saved. Restarting.");
    });
    _server.on("/api/tank/config", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        doc["enabled"]=_settings.get.tankEnabled();doc["trig"]=_settings.get.tankTrigPin();doc["echo"]=_settings.get.tankEchoPin();
        doc["empty_cm"]=_settings.get.tankEmptyCm();doc["full_cm"]=_settings.get.tankFullCm();doc["capacity_l"]=_settings.get.tankCapacityL();
        doc["defaults"]["trig"]=PIN_TANK_TRIG_DEFAULT;doc["defaults"]["echo"]=PIN_TANK_ECHO_DEFAULT;
        auto trigger=doc["triggerPins"].to<JsonArray>(), echo=doc["echoPins"].to<JsonArray>();
        for(int pin=0;pin<=39;++pin){
            const bool free=pin!=_settings.get.heaterRxPin() && pin!=_settings.get.heaterTxPin() && pin!=_settings.get.heaterNslpPin() &&
                pin!=_settings.get.ds18b20Pin() && pin!=_settings.get.statusLedPin();
            if(free && Tank::outputPin(pin))trigger.add(pin);
            if(free && Tank::inputPin(pin))echo.add(pin);
        }
        _tank.writeStatus(doc);sendJson(request,doc);
    });
    _server.on("/api/tank/config", HTTP_POST, [](AsyncWebServerRequest *request) {
        for(const char *key:{"enabled","trig","echo","empty_cm","full_cm","capacity_l"})
            if(!request->hasParam(key,true))return request->send(400,"text/plain","Missing tank setting.");
        const String active=request->getParam("enabled",true)->value();
        const String trigText=request->getParam("trig",true)->value(),echoText=request->getParam("echo",true)->value();
        const int trig=trigText.toInt(),echo=echoText.toInt();
        auto number=[request](const char *key,double &out){
            const String text=request->getParam(key,true)->value();char *end=nullptr;
            out=strtod(text.c_str(),&end);return text.length() && end && *end==0 && std::isfinite(out);
        };
        double empty,full,capacity;
        if((active!="0" && active!="1") || trigText!=String(trig) || echoText!=String(echo) ||
            !Tank::outputPin(trig) || !Tank::inputPin(echo) || trig==echo ||
            !number("empty_cm",empty) || !number("full_cm",full) || !number("capacity_l",capacity) ||
            !Tank::calibrationValid(empty,full,capacity))
            return request->send(400,"text/plain","Choose distinct GPIOs, distances 2-400 cm, empty at least 0.5 cm greater than full, capacity 0-10000 L.");
        if(active=="1" && !Tank::pinsValid(trig,echo,_settings.get.heaterRxPin(),_settings.get.heaterTxPin(),_settings.get.heaterNslpPin(),
            _settings.get.ds18b20Pin(),_settings.get.statusLedPin()))
            return request->send(400,"text/plain","Tank GPIO conflicts with the heater, USB, temperature bus or LED.");
        _settings.set.tankEnabled(active=="1");_settings.set.tankTrigPin(trig);_settings.set.tankEchoPin(echo);
        _settings.set.tankEmptyCm(empty);_settings.set.tankFullCm(full);_settings.set.tankCapacityL(capacity);
        if(!_settings.save())return request->send(500,"text/plain","Could not save tank settings.");
        g_restartAt=millis()+1500;request->send(200,"text/plain","Tank settings saved. Restarting.");
    });
    _server.on("/api/settings/sensors", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (request->hasParam("scan")) _temperatures.requestScan();
        JsonDocument result = scanTemperatureSensors();
        result["flow"] = _settings.get.flowSensorRom();
        result["return"] = _settings.get.returnSensorRom();
        sendJson(request, result);
    });

    _server.on("/api/settings/sensors", HTTP_POST, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("flow", true) || !request->hasParam("return", true))
            return request->send(400, "text/plain", "Both sensor assignments are required.");

        const String flow = request->getParam("flow", true)->value();
        const String returnSensor = request->getParam("return", true)->value();
        const JsonDocument detected = scanTemperatureSensors();
        const JsonArrayConst sensors = detected["sensors"].as<JsonArrayConst>();
        if ((!flow.isEmpty() && flow == returnSensor) ||
            !validSensorChoice(sensors, flow, _settings.get.flowSensorRom()) ||
            !validSensorChoice(sensors, returnSensor, _settings.get.returnSensorRom()))
            return request->send(400, "text/plain", "Select two different detected sensors.");

        _settings.set.flowSensorRom(flow);
        _settings.set.returnSensorRom(returnSensor);
        if (!_settings.save())
            return request->send(500, "text/plain", "Could not save sensor assignments.");
        _temperatures.assignments(flow,returnSensor);
        request->send(200, "text/plain", "Sensor assignments saved.");
    });

    _server.on("/api/mqtt/config", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        doc["host"] = _settings.get.mqttHost(); doc["port"] = _settings.get.mqttPort();
        doc["username"] = _settings.get.mqttUser(); doc["password_set"] = *_settings.get.mqttPassword() != 0;
        doc["topic"] = _settings.get.mqttTopic(); doc["discovery"] = _settings.get.mqttHAEnabled();
        doc["refresh"] = _settings.get.mqttRefresh(); doc["connected"] = _mqtt.connected();
        doc["configured"] = _mqtt.configured(); doc["transport"] = "TCP";
        doc["json_mode"]=_settings.get.mqttJson();
        sendJson(request, doc);
    });
    _server.on("/api/mqtt/config", HTTP_POST, [](AsyncWebServerRequest *request) {
        for (const char *key : {"host", "port", "username", "topic", "discovery", "refresh"})
            if (!request->hasParam(key, true)) return request->send(400,"text/plain","Missing MQTT setting.");
        String host=request->getParam("host",true)->value(); host.trim();
        String topic=request->getParam("topic",true)->value(); topic.trim();
        const String portText=request->getParam("port",true)->value(), refreshText=request->getParam("refresh",true)->value();
        const int port=portText.toInt(), refresh=refreshText.toInt();
        const String username=request->getParam("username",true)->value();
        const String ha=request->getParam("discovery",true)->value();
        bool topicValid=topic.length()>0 && topic.length()<=64 && !topic.startsWith("/") && !topic.endsWith("/");
        for (size_t i=0;i<topic.length();++i) if(static_cast<uint8_t>(topic[i])<33 || topic[i]=='+' || topic[i]=='#') topicValid=false;
        bool hostValid=host.length()<=253;
        for (size_t i=0;i<host.length();++i) if(static_cast<uint8_t>(host[i])<33 || host[i]=='/')hostValid=false;
        if(!topicValid || !hostValid || port<1 || port>65535 || portText!=String(port) ||
            refresh<1 || refresh>3600 || refreshText!=String(refresh) || username.length()>128 ||
            (ha!="0" && ha!="1") ||
            (request->hasParam("password",true) && request->getParam("password",true)->value().length()>256))
            return request->send(400,"text/plain","Invalid MQTT settings. Prefix: 1-64 characters, no wildcards; heartbeat: 1-3600 s.");
        if(request->hasParam("json_mode",true)&&request->getParam("json_mode",true)->value()!="0"&&request->getParam("json_mode",true)->value()!="1")return request->send(400,"text/plain","Invalid MQTT output mode.");
        _settings.set.mqttHost(host); _settings.set.mqttPort(port); _settings.set.mqttUser(username);
        _settings.set.mqttTopic(topic); _settings.set.mqttHAEnabled(ha=="1"); _settings.set.mqttRefresh(refresh);
        _settings.set.mqttSSL(false); _settings.set.mqttJson(request->hasParam("json_mode",true)&&request->getParam("json_mode",true)->value()=="1");
        updatePassword(request,"password",&SettingsSetter::mqttPassword);
        if(!_settings.save())return request->send(500,"text/plain","Could not save MQTT settings.");
        g_restartAt=millis()+2000;
        request->send(200,"text/plain","MQTT settings saved. Device restarting.");
    });

    _server.on("/api/settings/backup", HTTP_GET, [](AsyncWebServerRequest *request) {
        auto *response = request->beginResponse(200, "application/json", _settings.backup(true));
        response->addHeader("Cache-Control", "no-store");
        response->addHeader("Content-Disposition", "attachment; filename=hcalory-wh-a-settings.json");
        request->send(response);
    });

    _server.on("/api/settings/restore", HTTP_POST, [](AsyncWebServerRequest *request) {
        if (!request->hasParam("backup", true))
            return request->send(400, "text/plain", "Choose a settings backup.");
        const String &backup = request->getParam("backup", true)->value();
        if (backup.length() > 8192)
            return request->send(413, "text/plain", "Settings backup is too large.");
        JsonDocument parsed;
        if (deserializeJson(parsed, backup) ||
            (!parsed["network"].is<JsonObject>() && !parsed["mqtt"].is<JsonObject>() &&
             !parsed["device"].is<JsonObject>() && !parsed["tank"].is<JsonObject>()) ||
            !_settings.restore(backup, true))
            return request->send(400, "text/plain", "Invalid settings backup.");
        g_restartAt = millis() + 2000;
        request->send(200, "text/plain", "Settings restored. The device will restart.");
    });

    _server.on("/api/ping", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(200, "application/json", "{\"ok\":true}");
    });
    _server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument status;
        status["apMode"] = _wifiManager.isInApMode();
        status["ip"] = _wifiManager.ipAddress();
        const bool wifiConnected=_wifiManager.wifiEnabled()&&WiFi.status()==WL_CONNECTED;
        status["wifi_enabled"]=_wifiManager.wifiEnabled();
        status["wifi_connected"]=wifiConnected;
        status["wifi_rssi"]=nullptr;if(wifiConnected)status["wifi_rssi"]=WiFi.RSSI();
        status["mqtt_configured"]=_mqtt.configured();
        status["mqtt_connected"]=_mqtt.connected()&&_wifiManager.getConnectionState()&&!_wifiManager.isInApMode();
        _heater.writeStatus(status);
        _tank.writeStatus(status);
        _temperatures.writeStatus(status);
        String json;
        serializeJson(status, json);
        request->send(200, "application/json", json);
    });
    _server.on("/netconf.json", HTTP_GET, [](AsyncWebServerRequest *request)
               {
        if (!isAuthorized(request))
        {
            return request->requestAuthentication();
        }

        JsonDocument doc;
        doc["apMode"] = _wifiManager.isInApMode();
        doc["deviceName"] = _settings.get.deviceName();
        doc["ssid0"] = _settings.get.wifiSsid0();
        doc["pass0Set"] = *_settings.get.wifiPassword0() != 0;
        doc["bssid0"] = _settings.get.wifiBssid0();
        doc["bssidLock"] = _settings.get.wifiBssidLock();
        doc["ssid1"] = _settings.get.wifiSsid1();
        doc["pass1Set"] = *_settings.get.wifiPassword1() != 0;
        doc["bssid1"] = _settings.get.wifiBssid1();

        IPAddress ip;
        IPAddress subnet;
        IPAddress gateway;
        IPAddress dns;
        doc["ip"] = (ip.fromString(_settings.get.staticIP()) && ip != IPAddress(0, 0, 0, 0)) ? _settings.get.staticIP() : "";
        doc["subnet"] = (subnet.fromString(_settings.get.staticSN()) && subnet != IPAddress(0, 0, 0, 0)) ? _settings.get.staticSN() : "";
        doc["gateway"] = (gateway.fromString(_settings.get.staticGW()) && gateway != IPAddress(0, 0, 0, 0)) ? _settings.get.staticGW() : "";
        doc["dns"] = (dns.fromString(_settings.get.staticDNS()) && dns != IPAddress(0, 0, 0, 0)) ? _settings.get.staticDNS() : "";

        doc["webUser"] = _settings.get.webUIuser();
        doc["webPassSet"] = *_settings.get.webUIPassword() != 0;
        doc["apPasswordSet"] = *_settings.get.apPassword() != 0;
        doc["lanSupported"] = _wifiManager.hasLanSupport();
        doc["ethEnabled"] = _settings.get.ethEnabled();
        doc["ethActive"] = _wifiManager.isEthActive();

        String json;
        serializeJson(doc, json);
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        response->addHeader("Cache-Control", "no-store");
        request->send(response); });

    _server.on("/netlist", HTTP_GET, [](AsyncWebServerRequest *request)
               {
        if (!isAuthorized(request))
        {
            return request->requestAuthentication();
        }

        if(!_wifiManager.wifiEnabled())return request->send(503,"application/json","{\"networks\":[],\"error\":\"Wi-Fi disabled\"}");
        NetScanCache::request(request->hasParam("force"));
        const String payload = NetScanCache::result();
        auto *response = request->beginResponse(200, "application/json",
            payload.isEmpty() ? String("{\"networks\":[],\"scanning\":true}") : payload);
        response->addHeader("Cache-Control", "no-store");
        request->send(response); });

    _server.on("/submitConfig", HTTP_POST, [](AsyncWebServerRequest *request)
               {
        if (!isAuthorized(request))
        {
            return request->requestAuthentication();
        }

        const bool wasApMode = _wifiManager.isInApMode();
        if (!validateApPassword(request)) return;
        const String oldApPassword = _settings.get.apPassword();
        const String oldDeviceName = _settings.get.deviceName();
        const String oldWifiSsid0 = _settings.get.wifiSsid0();
        const String oldWifiPassword0 = _settings.get.wifiPassword0();
        const String oldWifiBssid0 = _settings.get.wifiBssid0();
        const String oldWifiSsid1 = _settings.get.wifiSsid1();
        const String oldWifiPassword1 = _settings.get.wifiPassword1();
        const String oldWifiBssid1 = _settings.get.wifiBssid1();
        const String oldStaticIp = _settings.get.staticIP();
        const String oldStaticGw = _settings.get.staticGW();
        const String oldStaticSn = _settings.get.staticSN();
        const String oldStaticDns = _settings.get.staticDNS();
        const bool oldBssidLock = _settings.get.wifiBssidLock();
        const bool oldEthEnabled = _settings.get.ethEnabled();

        for (int i = 0; i < request->params(); ++i)
        {
            const AsyncWebParameter *param = request->getParam(i);
            const String &name = param->name();
            const String &value = param->value();

            if (name == "devicename") _settings.set.deviceName(value);
            else if (name == "ssid0") _settings.set.wifiSsid0(value);
            else if (name == "bssid0") _settings.set.wifiBssid0(value);
            else if (name == "bssidLock") _settings.set.wifiBssidLock(value.toInt() != 0);
            else if (name == "ssid1") _settings.set.wifiSsid1(value);
            else if (name == "bssid1") _settings.set.wifiBssid1(value);
            else if (name == "ip") _settings.set.staticIP(value);
            else if (name == "subnet") _settings.set.staticSN(value);
            else if (name == "gateway") _settings.set.staticGW(value);
            else if (name == "dns") _settings.set.staticDNS(value);
            else if (name == "webUser") _settings.set.webUIuser(value);
            else if (name == "ethEnabled") _settings.set.ethEnabled(value.toInt() != 0);
        }

        updatePassword(request, "password0", &SettingsSetter::wifiPassword0);
        updatePassword(request, "password1", &SettingsSetter::wifiPassword1);
        updatePassword(request, "webPass", &SettingsSetter::webUIPassword);
        updatePassword(request, "apPassword", &SettingsSetter::apPassword);
        _settings.save();

        const bool networkTransportChanged =
            oldApPassword != String(_settings.get.apPassword()) ||
            oldWifiSsid0 != String(_settings.get.wifiSsid0()) ||
            oldWifiPassword0 != String(_settings.get.wifiPassword0()) ||
            oldWifiBssid0 != String(_settings.get.wifiBssid0()) ||
            oldWifiSsid1 != String(_settings.get.wifiSsid1()) ||
            oldWifiPassword1 != String(_settings.get.wifiPassword1()) ||
            oldWifiBssid1 != String(_settings.get.wifiBssid1()) ||
            oldStaticIp != String(_settings.get.staticIP()) ||
            oldStaticGw != String(_settings.get.staticGW()) ||
            oldStaticSn != String(_settings.get.staticSN()) ||
            oldStaticDns != String(_settings.get.staticDNS()) ||
            oldBssidLock != _settings.get.wifiBssidLock() ||
            oldEthEnabled != _settings.get.ethEnabled();
        const bool deviceNameChanged = oldDeviceName != String(_settings.get.deviceName());
        const bool shouldReconfigureNetwork = wasApMode || networkTransportChanged;

        if (deviceNameChanged && !shouldReconfigureNetwork)
        {
            _wifiManager.refreshMdns();
        }

        if (shouldReconfigureNetwork)
        {
            g_networkReconfigureAt = millis() + 250;
            g_pendingNetworkReconfigure = true;
        }

        JsonDocument response;
        response["success"] = true;
        response["restartRequired"] = false;
        response["connectionMayChange"] = shouldReconfigureNetwork;
        response["hostName"] = _wifiManager.hostName();
        response["statusPath"] = "/status";
        response["statusUrlHint"] = String("http://") + _wifiManager.hostName() + ".local/status";
        response["statusUrlIpHint"] = "";
        if (*_settings.get.staticIP())
        {
            response["statusUrlIpHint"] = String("http://") + _settings.get.staticIP() + "/status";
        }
        response["message"] = shouldReconfigureNetwork
                                  ? "Network settings saved. Connection is being reconfigured."
                                  : "Settings saved.";
        String json;
        serializeJson(response, json);
        request->send(200, "application/json", json); });

    auto captiveRedirect = [](AsyncWebServerRequest *request) {
        if (_wifiManager.isInApMode())
            request->redirect(String("http://") + WiFi.softAPIP().toString() + "/");
        else
            request->send(404, "text/plain", "Not found");
    };
    for (const char *path : {"/generate_204", "/gen_204", "/connecttest.txt", "/ncsi.txt",
                            "/hotspot-detect.html", "/library/test/success.html",
                            "/canonical.html", "/success.txt"})
    {
        _server.on(path, HTTP_GET, captiveRedirect);
        _server.on(path, HTTP_HEAD, captiveRedirect);
    }

    _server.onNotFound(captiveRedirect);
    struct ManualUpdateContext
    {
        bool failed;
        bool rejected;
        bool complete;
        size_t bytes;
    };
    auto finishUpdate = [](AsyncWebServerRequest *request)
    {
        if (!isAuthorized(request))
            return request->requestAuthentication();
        auto *ctx = static_cast<ManualUpdateContext *>(request->_tempObject);
        if (!ctx || ctx->failed || !ctx->complete || ctx->bytes == 0)
        {
            firmwareWriter.cancel(request);
            request->send(ctx && ctx->rejected ? 409 : 500, "application/json", "{\"success\":false}");
            return;
        }
        // Finalize only after the full multipart request has been received, so
        // a second file cannot leave a committed image behind on rejection.
        if (!Update.end(true))
        {
            firmwareWriter.cancel(request);
            request->send(500, "application/json", "{\"success\":false}");
            return;
        }
        firmwareWriter.commit(request);
        g_restartAt = millis() + 500;
        request->send(200, "application/json", "{\"success\":true}");
    };

    auto uploadUpdate = [](AsyncWebServerRequest *request, const String &filename,
                               size_t index, uint8_t *data, size_t len, bool final)
    {
        if (_wifiManager.isInApMode() || !isAuthorized(request)) return;
        auto *ctx = static_cast<ManualUpdateContext *>(request->_tempObject);
        if (index == 0)
        {
            if (ctx)
            {
                ctx->failed = true;
                firmwareWriter.cancel(request);
                return;
            }
            ctx = static_cast<ManualUpdateContext *>(calloc(1, sizeof(ManualUpdateContext)));
            if (!ctx) return;
            request->_tempObject = ctx;
            request->onDisconnect([request]() { firmwareWriter.cancel(request); });
            if (!firmwareWriter.acquire(request))
            {
                ctx->failed = ctx->rejected = true;
                return;
            }
            if (!Update.begin(UPDATE_SIZE_UNKNOWN))
            {
                ctx->failed = true;
                firmwareWriter.cancel(request);
                return;
            }
        }
        if (!ctx || ctx->failed || ctx->complete) return;
        if (len && Update.write(data, len) != len)
        {
            ctx->failed = true;
            firmwareWriter.cancel(request);
            return;
        }
        ctx->bytes += len;
        if (final) ctx->complete = true;
    };

    _server.on("/update_firmware", HTTP_POST, finishUpdate, uploadUpdate);
    _server.on("/update", HTTP_POST, finishUpdate, uploadUpdate);

    _server.on("/ota/status", HTTP_GET, [](AsyncWebServerRequest *request)
               {
        if (!isAuthorized(request))
        {
            return request->requestAuthentication();
        }

        const String json = _otaUpdater.statusJson();
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        response->addHeader("Cache-Control", "no-store");
        request->send(response); });

    _server.on("/ota/check", HTTP_POST, [](AsyncWebServerRequest *request)
               {
        if (!isAuthorized(request))
        {
            return request->requestAuthentication();
        }

        _otaUpdater.requestCheck();
        const String json = _otaUpdater.statusJson();
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        response->addHeader("Cache-Control", "no-store");
        request->send(response); });

    _server.on("/ota/update", HTTP_POST, [](AsyncWebServerRequest *request)
               {
        if (!isAuthorized(request))
        {
            return request->requestAuthentication();
        }

        _otaUpdater.startUpdate();
        const String json = _otaUpdater.statusJson();
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        response->addHeader("Cache-Control", "no-store");
        request->send(response); });
    _server.begin();
}

void loop()
{
    if (g_pendingNetworkReconfigure && static_cast<int32_t>(millis() - g_networkReconfigureAt.load()) >= 0)
    {
        g_pendingNetworkReconfigure = false;
        _wifiManager.reconfigure();
    }
    const uint32_t now = millis();
    const uint32_t restartAt = g_restartAt.load();
    if (_otaUpdater.consumeRestartRequest(now) ||
        (restartAt != 0 && static_cast<int32_t>(now - restartAt) >= 0))
        ESP.restart();
    _heater.loop();
    _tank.loop();
    _temperatures.loop();
#if defined(WH_A_HAS_DISPLAY)
    _display.loop();
#endif
    static uint32_t lastDiagnostics = 0;
    if (now - lastDiagnostics >= 5000) {
        lastDiagnostics = now;
        JsonDocument diagnostics;
        _heater.writeStatus(diagnostics);
        JsonObject link = diagnostics["heater_link"];
        LogSerial.printf("[Health] uptime=%lus heap=%u AP=%d clients=%u WH-A=%s queries=%lu replies=%lu bad=%lu timeouts=%lu RX=%d\n",
            static_cast<unsigned long>(now / 1000), ESP.getFreeHeap(),
            _wifiManager.isInApMode(), WiFi.softAPgetStationNum(),
            diagnostics["heater_connected"].as<bool>() ? "connected" : "no valid reply",
            link["sent_queries"].as<unsigned long>(), link["received_frames"].as<unsigned long>(),
            link["rejected_frames"].as<unsigned long>(), link["timeouts"].as<unsigned long>(),
            _settings.get.heaterRxPin() >= 0 && _settings.get.heaterRxPin() <= 39
                ? digitalRead(_settings.get.heaterRxPin()) : -1);
    }
    NetScanCache::loop();
    _wifiManager.loop();
    _mqtt.loop(_wifiManager.wifiEnabled() && _wifiManager.getConnectionState() && !_wifiManager.isInApMode());
    delay(1);
}
