#include "core/WiFiManager.h"

#include "pins.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#if defined(WH_A_HAS_DISPLAY)
#include <Preferences.h>
#endif
#include <esp_wifi.h>
#include <ctype.h>

#if HAS_LAN
#include <ETH.h>
#endif

#include "core/LogSerial.h"
#include "core/SettingsPrefs.h"

extern Settings _settings;

namespace
{
DNSServer dnsServer;
IPAddress apIp(192, 168, 4, 1);

#if HAS_LAN
bool s_ethConnected = false;

const char *currentNetworkHostName()
{
    static char host[64];
    const char *source = _settings.get.deviceName();
    if (!source || !*source)
    {
        source = SOURCE_NAME;
    }

    size_t index = 0;
    bool lastDash = false;
    while (*source && index < sizeof(host) - 1)
    {
        const unsigned char c = static_cast<unsigned char>(*source++);
        if (isalnum(c))
        {
            host[index++] = static_cast<char>(tolower(c));
            lastDash = false;
        }
        else if (!lastDash && index > 0)
        {
            host[index++] = '-';
            lastDash = true;
        }
    }

    while (index > 0 && host[index - 1] == '-')
    {
        index--;
    }

    if (index == 0)
    {
        strcpy(host, "solar2mqtt");
        return host;
    }

    host[index] = '\0';
    return host;
}

void onNetworkEvent(WiFiEvent_t event)
{
    switch (event)
    {
    case ARDUINO_EVENT_ETH_START:
        LogSerial.println(F("[Network] ETH started"));
        ETH.setHostname(currentNetworkHostName());
        break;
    case ARDUINO_EVENT_ETH_CONNECTED:
        LogSerial.println(F("[Network] ETH connected (PHY link)"));
        break;
    case ARDUINO_EVENT_ETH_GOT_IP:
        s_ethConnected = true;
        LogSerial.printf("[Network] ETH got IP: %s\n", ETH.localIP().toString().c_str());
        break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
        s_ethConnected = false;
        LogSerial.println(F("[Network] ETH disconnected"));
        break;
    case ARDUINO_EVENT_ETH_STOP:
        s_ethConnected = false;
        LogSerial.println(F("[Network] ETH stopped"));
        break;
    default:
        break;
    }
}

String resolveEthIpString()
{
    const IPAddress ethIp = ETH.localIP();
    if (ETH.linkUp() && ethIp != IPAddress(0, 0, 0, 0))
    {
        return ethIp.toString();
    }

    return "";
}
#endif

int hexNibble(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F')
        return 10 + (c - 'A');
    return -1;
}

bool parseBssid(const char *value, uint8_t out[6])
{
    if (!value || !*value || !out)
    {
        return false;
    }

    size_t pos = 0;
    for (int i = 0; i < 6; ++i)
    {
        const int hi = hexNibble(value[pos]);
        const int lo = hexNibble(value[pos + 1]);
        if (hi < 0 || lo < 0)
        {
            return false;
        }

        out[i] = static_cast<uint8_t>((hi << 4) | lo);
        pos += 2;

        if (i < 5)
        {
            if (value[pos] != ':')
            {
                return false;
            }
            pos++;
        }
    }

    return value[pos] == '\0';
}
} // namespace

WiFiManager::WiFiManager(AsyncWebServer &server)
    : _server(server),
      _isApMode(false),
      _ethActive(false)
{
}

void WiFiManager::begin()
{
#if defined(WH_A_HAS_DISPLAY)
    Preferences prefs;
    if (prefs.begin("lcdnetwork", true)) {
        _wifiEnabled = prefs.getBool("wifiEnabled", true);
        prefs.end();
    }
    if (!_wifiEnabled) {
        WiFi.mode(WIFI_OFF);
        LogSerial.println(F("[Network] Starting with Wi-Fi off"));
        return;
    }
#endif
#if HAS_LAN
    WiFi.onEvent(onNetworkEvent);
#endif

    applySavedNetworkConfig();
    refreshMdns();
}

void WiFiManager::loop()
{
    if (!_wifiEnabled) { if(WiFi.getMode()!=WIFI_OFF)WiFi.mode(WIFI_OFF); return; }
#if defined(WH_A_HAS_DISPLAY)
    if(_localJoining){
        if(_isApMode)dnsServer.processNextRequest();
        if(WiFi.status()==WL_CONNECTED&&WiFi.SSID()==_localSsid){
            WiFi.setAutoReconnect(true);
            _settings.set.wifiSsid0(_localSsid);_settings.set.wifiPassword0(_localPassword);
            _settings.set.wifiBssid0("");_settings.set.wifiBssidLock(false);
            const bool saved=_settings.save();
            _localPassword="";_localJoining=false;
            _localResult=saved?"Connected and saved":"Connected; settings could not be saved";
            LogSerial.println(saved?"[Network] Display Wi-Fi credentials saved":"[Network] Display Wi-Fi settings save failed");
            _resumeWifi=true;_resumeCandidate=-1;
        }else if(millis()-_localStarted>=20000){
            _localPassword="";_localJoining=false;_localResult="Connection failed; previous settings kept";
            WiFi.disconnect(false,false);_resumeWifi=true;_resumeCandidate=-1;
        }
        return;
    }
#endif
    if (_isApMode)
    {
        dnsServer.processNextRequest();
    }
    if (_scanActive) return;
    if (_resumeWifi) { resumeWifi(); return; }

    static unsigned long lastCheck = 0;
    if ((millis() - lastCheck) < 10000UL)
    {
        return;
    }
    lastCheck = millis();

    if (isEthActive())
    {
        if (_isApMode)
        {
            LogSerial.println(F("[Network] Ethernet active, stopping AP mode"));
            dnsServer.stop();
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_STA);
            _isApMode = false;
        }
        return;
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        if (_isApMode)
        {
            dnsServer.stop();
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_STA);
            _isApMode = false;
        }
        return;
    }

    if (!_isApMode)
    {
        LogSerial.println(F("[Network] Lost STA connection, switching to AP"));
        _isApMode = startApMode();
    }
    else if (WiFi.softAPgetStationNum() == 0)
    {
        _resumeWifi=true;_resumeCandidate=-1;
    }
}

bool WiFiManager::prepareScan()
{
    if (!_wifiEnabled) return false;
#if defined(WH_A_HAS_DISPLAY)
    if (_localJoining) return false;
#endif
    if (_resumeWifi && _resumeCandidate >= 0 && WiFi.status() != WL_CONNECTED)
    {
        WiFi.setAutoReconnect(false);
        WiFi.disconnect(false, false);
    }
    _resumeWifi = false;
    // Keep the setup portal available when the display starts a scan before
    // a saved network connects, including immediately after Wi-Fi is enabled.
    if (!_isApMode && !getConnectionState())
    {
        _isApMode = startApMode();
        if (!_isApMode) return false;
    }
    _scanActive = true;
    return true;
}

#if defined(WH_A_HAS_DISPLAY)
bool WiFiManager::setWifiEnabled(bool enabled)
{
    if (_wifiEnabled == enabled) return true;
    Preferences prefs;
    if (!prefs.begin("lcdnetwork", false)) return false;
    const bool saved = prefs.putBool("wifiEnabled", enabled) == 1;
    prefs.end();
    if (!saved) return false;

    _wifiEnabled = enabled;
    _resumeWifi = false;
    if (!enabled) {
        _localJoining=false;_localPassword="";_localResult="Wi-Fi disabled";
        dnsServer.stop();MDNS.end();WiFi.setAutoReconnect(false);
        WiFi.scanDelete();WiFi.softAPdisconnect(true);WiFi.disconnect(false,false);WiFi.mode(WIFI_OFF);
        _isApMode=false;
        LogSerial.println(F("[Network] WiFi radio disabled locally"));
    } else {
        _resumeWifi=true;_resumeCandidate=-1;
        LogSerial.println(F("[Network] WiFi radio enabled locally"));
    }
    return true;
}

bool WiFiManager::connectFromDisplay(const String &ssid,const String &password){
    if(!_wifiEnabled||_localJoining||ssid.isEmpty()||ssid.length()>32||password.length()>63||(!password.isEmpty()&&password.length()<8))return false;
    _resumeWifi=false;_localSsid=ssid;_localPassword=password;
    WiFi.persistent(false);WiFi.mode(_isApMode?WIFI_AP_STA:WIFI_STA);
    WiFi.setHostname(networkHostName());
    WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);
    WiFi.begin(ssid.c_str(),password.c_str());
    _localJoining=true;_localStarted=millis();_localResult="Connecting...";
    return true;
}
#endif

void WiFiManager::resumeWifi()
{
    if(WiFi.status()==WL_CONNECTED){
        _resumeWifi=false;
        if (_isApMode) {
            dnsServer.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); _isApMode = false;
        }
        refreshMdns();return;
    }
    if (_isApMode && WiFi.softAPgetStationNum() > 0) {
        if (_resumeCandidate >= 0) {
            WiFi.setAutoReconnect(false);
            WiFi.disconnect(false, false);
        }
        _resumeWifi = false;
        return;
    }
    if(_resumeCandidate>=0&&millis()-_resumeAt<6000)return;
    while(++_resumeCandidate<2){
        if(startWifiCandidate(_resumeCandidate)){_resumeAt=millis();return;}
    }
    _resumeWifi=false;
    if(!_isApMode){_isApMode=startApMode();refreshMdns();}
}

bool WiFiManager::getConnectionState() const
{
    return isEthActive() || (_wifiEnabled && WiFi.status() == WL_CONNECTED);
}

void WiFiManager::reconfigure()
{
    if(!_wifiEnabled)return;
    _resumeWifi=false;
    LogSerial.println(F("[Network] Reconfiguring network"));
    dnsServer.stop();
    WiFi.scanDelete();

#if HAS_LAN
    if (_ethActive)
    {
        ETH.end();
        s_ethConnected = false;
        _ethActive = false;
    }
#endif

    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true, true);
    _isApMode = false;
    delay(50);

    applySavedNetworkConfig();
    refreshMdns();
}

void WiFiManager::refreshMdns()
{
    MDNS.end();
    if(!_wifiEnabled&&!isEthActive())return;
    if (MDNS.begin(networkHostName()))
    {
        MDNS.addService("http", "tcp", 80);
        LogSerial.printf("[Network] mDNS started: http://%s.local (IP: %s)\n",
                         networkHostName(),
                         ipAddress().c_str());
    }
}

bool WiFiManager::isInApMode() const
{
    return _isApMode;
}

bool WiFiManager::isEthActive() const
{
#if HAS_LAN
    return _ethActive && s_ethConnected && ETH.linkUp() && ETH.localIP() != IPAddress(0, 0, 0, 0);
#else
    return false;
#endif
}

bool WiFiManager::hasLanSupport() const
{
#if HAS_LAN
    return true;
#else
    return false;
#endif
}

bool WiFiManager::ethernetEnabled() const
{
#if HAS_LAN
    return _settings.get.ethEnabled();
#else
    return false;
#endif
}

int WiFiManager::rssi() const
{
    return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
}

String WiFiManager::ipAddress() const
{
#if HAS_LAN
    const String ethIp = resolveEthIpString();
    if (ethIp.length() > 0)
    {
        return ethIp;
    }
#endif

    if (WiFi.status() == WL_CONNECTED)
    {
        return WiFi.localIP().toString();
    }

    return WiFi.softAPIP().toString();
}

bool WiFiManager::initEthernet()
{
#if !HAS_LAN
    return false;
#else
    if (!_settings.get.ethEnabled())
    {
        LogSerial.println(F("[Network] Ethernet disabled in settings"));
        _ethActive = false;
        return false;
    }

    IPAddress ip;
    IPAddress gw;
    IPAddress sn;
    IPAddress dns;
    const bool useStatic =
        ip.fromString(_settings.get.staticIP()) &&
        gw.fromString(_settings.get.staticGW()) &&
        sn.fromString(_settings.get.staticSN()) &&
        dns.fromString(_settings.get.staticDNS()) &&
        ip != IPAddress(0, 0, 0, 0);

    if (useStatic)
    {
        ETH.config(ip, gw, sn, dns);
        LogSerial.printf("[Network] ETH static IP %s / GW %s / SN %s / DNS %s\n",
                         ip.toString().c_str(),
                         gw.toString().c_str(),
                         sn.toString().c_str(),
                         dns.toString().c_str());
    }
    else
    {
        LogSerial.println(F("[Network] ETH using DHCP"));
    }

    ETH.setHostname(networkHostName());
    s_ethConnected = false;

#if defined(ETH_SPI_W5500) && ETH_SPI_W5500
    LogSerial.println(F("[Network] Initializing Ethernet (W5500 SPI)..."));
    const bool ok = ETH.begin(ETH_PHY_W5500,
                              ETH_PHY_ADDR_AUTO,
                              PIN_ETH_SPI_CS,
                              PIN_ETH_SPI_INT,
                              PIN_ETH_SPI_RST,
                              SPI2_HOST,
                              PIN_ETH_SPI_SCLK,
                              PIN_ETH_SPI_MISO,
                              PIN_ETH_SPI_MOSI);
#else
    LogSerial.println(F("[Network] Initializing Ethernet (LAN8720)..."));
    const bool ok = ETH.begin(ETH_PHY_LAN8720,
                              PIN_ETH_PHY_ADDR,
                              PIN_ETH_MDC,
                              PIN_ETH_MDIO,
                              PIN_ETH_POWER,
                              ETH_CLOCK_GPIO0_IN);
#endif

    if (!ok)
    {
        LogSerial.println(F("[Network] Ethernet init failed, falling back to WiFi"));
        _ethActive = false;
        return false;
    }

    _ethActive = true;

    const uint32_t start = millis();
    while ((millis() - start) < 10000UL)
    {
        if (isEthActive())
        {
            LogSerial.printf("[Network] Ethernet ready, IP: %s\n", ipAddress().c_str());
            return true;
        }
        delay(100);
    }

    LogSerial.println(F("[Network] Ethernet IP timeout, falling back to WiFi"));
    return false;
#endif
}

bool WiFiManager::startWifiCandidate(int index)
{
    if(!_wifiEnabled||index<0||index>1)return false;
    const char *ssid=index?_settings.get.wifiSsid1():_settings.get.wifiSsid0();
    const char *password=index?_settings.get.wifiPassword1():_settings.get.wifiPassword0();
    const char *savedBssid=index?_settings.get.wifiBssid1():_settings.get.wifiBssid0();
    if(!ssid||!ssid[0])return false;
    WiFi.persistent(false);
    WiFi.mode(_isApMode ? WIFI_AP_STA : WIFI_STA);
    WiFi.setHostname(networkHostName());
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.disconnect();

        IPAddress ip;
        IPAddress gw;
        IPAddress sn;
        IPAddress dns;
        const bool useStatic =
            ip.fromString(_settings.get.staticIP()) &&
            gw.fromString(_settings.get.staticGW()) &&
            sn.fromString(_settings.get.staticSN()) &&
            dns.fromString(_settings.get.staticDNS()) &&
            ip != IPAddress(0, 0, 0, 0);

        if (useStatic)
        {
            WiFi.config(ip, gw, sn, dns);
        }

        uint8_t bssid[6] = {};
        const bool bssidLockRequested = _settings.get.wifiBssidLock();
        const bool lockBssid = bssidLockRequested && parseBssid(savedBssid, bssid);

        LogSerial.printf("[Network] Trying SSID: %s\n", ssid);
        if (bssidLockRequested && !lockBssid)
        {
            LogSerial.println(F("[Network] BSSID lock requested, but stored BSSID is missing/invalid. Falling back to strongest AP for the SSID."));
        }

        if (lockBssid)
        {
            WiFi.setScanMethod(WIFI_FAST_SCAN);
            WiFi.begin(ssid, password, 0, bssid, true);
        }
        else
        {
            WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
            WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
            WiFi.begin(ssid, password);
        }

    return true;
}

bool WiFiManager::connectToWifi()
{
    if(!_wifiEnabled)return false;
    for(int index=0;index<2;++index){
        if(!startWifiCandidate(index))continue;
        for (int attempt = 0; attempt < 12; ++attempt)
        {
            if (WiFi.status() == WL_CONNECTED)
            {
                LogSerial.printf("[Network] WiFi connected, IP: %s\n", WiFi.localIP().toString().c_str());
                return true;
            }
            delay(500);
        }
    }

    return false;
}

bool WiFiManager::applySavedNetworkConfig()
{
    bool haveEthernet = false;

#if HAS_LAN
    haveEthernet = initEthernet();
#endif

    if (!haveEthernet && !connectToWifi())
    {
        _isApMode = startApMode();
        return false;
    }

    _isApMode = false;
    return true;
}

bool WiFiManager::startApMode()
{
    if(!_wifiEnabled)return false;
    WiFi.persistent(false);
    // Initialize Wi-Fi before calling station disconnect on a clean first boot.
    if (!WiFi.mode(WIFI_AP_STA)) {
        LogSerial.println(F("[Network] WiFi AP/STA mode failed"));
        return false;
    }
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, false);
    if (!WiFi.softAPConfig(apIp, apIp, IPAddress(255, 255, 255, 0))) {
        LogSerial.println(F("[Network] AP IP configuration failed"));
        return false;
    }
    const String ssid = String(SOURCE_NAME) + "-AP";
    const String password = _settings.get.apPassword();
    // Explicit channel 1, visible SSID, four clients. Empty password means OPEN.
    if (!WiFi.softAP(ssid.c_str(), password.isEmpty() ? nullptr : password.c_str(), 1, 0, 4)) {
        LogSerial.println(F("[Network] AP start failed"));
        return false;
    }
    wifi_config_t config = {};
    const esp_err_t readResult = esp_wifi_get_config(WIFI_IF_AP, &config);
    if (readResult == ESP_OK) {
        LogSerial.printf("[Network] AP radio: SSID=%.*s hidden=%u auth=%u channel=%u\n",
            static_cast<int>(config.ap.ssid_len), reinterpret_cast<const char *>(config.ap.ssid),
            config.ap.ssid_hidden, config.ap.authmode, config.ap.channel);
    } else {
        LogSerial.printf("[Network] AP radio configuration read failed: %d\n", readResult);
    }
    dnsServer.start(53, "*", apIp);
    LogSerial.printf("[Network] AP SSID=%s security=%s channel=1 IP=%s MAC=%s\n",
        ssid.c_str(), password.isEmpty() ? "OPEN" : "WPA2",
        WiFi.softAPIP().toString().c_str(), WiFi.softAPmacAddress().c_str());
    return true;
}

const char *WiFiManager::networkHostName() const
{
#if HAS_LAN
    return currentNetworkHostName();
#else
    static char host[64];
    const char *source = _settings.get.deviceName();
    if (!source || !*source)
    {
        source = SOURCE_NAME;
    }

    size_t index = 0;
    bool lastDash = false;
    while (*source && index < sizeof(host) - 1)
    {
        const unsigned char c = static_cast<unsigned char>(*source++);
        if (isalnum(c))
        {
            host[index++] = static_cast<char>(tolower(c));
            lastDash = false;
        }
        else if (!lastDash && index > 0)
        {
            host[index++] = '-';
            lastDash = true;
        }
    }

    while (index > 0 && host[index - 1] == '-')
    {
        index--;
    }

    if (index == 0)
    {
        strcpy(host, "solar2mqtt");
        return host;
    }

    host[index] = '\0';
    return host;
#endif
}
