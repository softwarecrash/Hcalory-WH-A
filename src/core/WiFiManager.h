#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <atomic>

class WiFiManager
{
public:
    explicit WiFiManager(AsyncWebServer &server);

    void begin();
    void loop();
    void reconfigure();
    void refreshMdns();
    void setWifiEnabled(bool enabled);
    bool wifiEnabled() const { return _wifiEnabled; }

    bool getConnectionState() const;
    bool isInApMode() const;
    bool isEthActive() const;
    bool hasLanSupport() const;
    bool ethernetEnabled() const;
    int rssi() const;
    String ipAddress() const;
    const char *hostName() const { return networkHostName(); }

private:
    AsyncWebServer &_server;
    bool _isApMode;
    bool _ethActive;
    std::atomic<bool> _wifiEnabled{true};
    bool _resumeWifi=false;
    int _resumeCandidate=-1;
    uint32_t _resumeAt=0;
    bool startWifiCandidate(int index);
    void resumeWifi();

    bool connectToWifi();
    bool startApMode();
    bool initEthernet();
    bool applySavedNetworkConfig();
    const char *networkHostName() const;
};
