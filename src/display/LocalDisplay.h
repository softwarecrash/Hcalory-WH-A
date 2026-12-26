#pragma once
#include "HosyondPanel.h"
#include "TouchModel.h"
#include "ButtonRepeat.h"
#include "PrimingView.h"
#include "DisplayIdle.h"
#include "StatusLed.h"
#include "heater/WhAHeater.h"
#include "core/TankSensor.h"
#include "core/HeaterMqtt.h"
#include "core/TemperatureSensors.h"
#include "core/WiFiManager.h"
class LocalDisplay {
public:
    void begin(WhAHeater &heater,TankSensor &tank,const HeaterMqtt &mqtt,TemperatureSensors &temperatures,WiFiManager &network);
    void loop();
private:
    enum Page {Home,Program,Time,P1Max,Minimum,Maximum,Start,Details,SettingsPage,DisplaySettings,WifiList,WifiPassword};
    void startWifiScan();
    void drawWifi();
    void wifiTap(int x,int y);
    JsonDocument wifiNetworks;
    String wifiSsid,wifiPassword,wifiScanJson;
    bool wifiUpper=false,wifiSymbols=false,wifiShow=true,wifiJoining=false,wifiScanning=false;
    int wifiOffset=0;
    uint32_t wifiScanStarted=0;
    int detailTab=0;
    void drawDetails();
    HosyondPanel lcd;
    lgfx::PointerWrapper fontData[3];
    lgfx::VLWfont fonts[3];
    bool fontsReady=false;
    void selectFont(int size);
    WhAHeater *heater=nullptr;TankSensor *tank=nullptr;
    const HeaterMqtt *mqtt=nullptr;
    TemperatureSensors *temperatures=nullptr;
    WiFiManager *network=nullptr;
    void drawHeader(bool connected);
    void drawHeater(bool connected);
    void metricTile(int slot,int x,int y,const char *title,const String &value,const String &unit="");
    Page page=Home;
    JsonDocument status;
    String slots[40],message,editingMode;
    int edited=0,selectedProgram=0;
    bool calibrating=false,pressed=false,bootHandled=false;
    uint32_t lastTouch=0,lastStatus=0,pressedAt=0,bootAt=0;
    int downX=0,downY=0,lastX=0,lastY=0;
    LocalTouch::ButtonRepeat repeat;
    LocalTouch::PrimingView primingView;
    LocalTouch::DisplayIdle displayIdle;
    uint8_t ledColor=255;
    uint8_t brightness=100,contrast=75;
    uint8_t activeSlider=0;
    bool backlightPwm=false,displaySettingsDirty=false;
    void applyBacklight();
    void applyContrast();
    void saveDisplaySettings();
    void drawDisplaySlider(int slot, int y, const char *title, int value, int minimum);
    void updateDisplaySlider(int x);
    bool primingLocked()const{return primingView.locked;}
    int repeatDirection(int x,int y) const;
    void adjustEdited(int direction);
    void drawEditedValue();
    LocalTouch::Transform transform;
    LocalTouch::Point rawPoints[3];
    int calibrationStep=0,sampleCount=0;
    double sumX=0,sumY=0;
    uint32_t commandId=0;String commandKind,lastResult;
    void changePage(Page next);
    void draw();
    void label(int slot,int x,int y,int w,int h,const String &text,int size=2,uint16_t color=0);
    void button(int slot,LocalTouch::Rect rect,const String &text,bool enabled=true,bool selected=false);
    void touchTap(int x,int y);
    void calibrate();
    void calibrationSample(bool down,uint16_t x,uint16_t y,uint32_t now);
    bool command(JsonDocument &request);
};
