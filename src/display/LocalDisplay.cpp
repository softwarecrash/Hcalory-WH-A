#include "LocalDisplay.h"
#include "NotoFonts.h"
#include "HeaterSideArtwork.h"
#include "MqttLogo.h"
#include "heater/WhARawTelemetry.h"
#include "DisplayIcons.h"
#include "heater/HeaterCommands.h"
#include "core/LogSerial.h"
#include <Preferences.h>
#include <WiFi.h>
#include "WifiScan.h"
using LocalTouch::Rect;
namespace {
uint16_t bg=0x10C4,fg=0xE75E,accent=0x4BF3,panelColor=0x1947,muted=0x95D8;
uint16_t border=0x2A0A,caption=0xADD9,wire=0x536F,fuelColor=0xDD8B,waterColor=0x657A;
constexpr uint16_t good=0x5EAC,error=0xFB2C;
constexpr Rect programButton{12,44,220,32}, lowButton{240,44,110,32}, highButton{358,44,110,32};
constexpr Rect powerButton{12,280,456,32}, backButton{12,280,456,32}, applyButton{12,240,456,32};
constexpr Rect minusButton{20,134,90,32},plusButton{370,134,90,32},gearButton{426,0,48,32};
constexpr Rect dataButton{12,86,456,32},primingButton{12,128,456,32},wifiButton{12,170,456,32},calButton{12,212,456,32};
constexpr LocalTouch::Point targets[4]={{24,60},{456,60},{24,280},{240,170}};
String number(JsonVariantConst value,const char *suffix,int digits=0){return value.isNull()?String("--"):String(value.as<double>(),digits)+suffix;}
String programName(const String &mode){return mode=="P1"?"P1 - Normal":mode=="P2"?"P2 - Cycle":mode=="P3"?"P3 - Constant temperature":"Program --";}
uint16_t blend(uint16_t color,int alpha){
    return ((((bg>>11)*(15-alpha)+(color>>11)*alpha+7)/15)<<11)
        |(((((bg>>5)&63)*(15-alpha)+((color>>5)&63)*alpha+7)/15)<<5)
        |(((bg&31)*(15-alpha)+(color&31)*alpha+7)/15);
}
void alphaMask(HosyondPanel &lcd,int x,int y,int width,const uint8_t *data,size_t size,uint16_t color){
    int position=0;lcd.startWrite();
    for(size_t i=0;i<size;++i){
        const int run=(data[i]>>4)+1,alpha=data[i]&15;
        if(alpha)for(int n=0;n<run;++n){const int p=position+n;lcd.drawPixel(x+p%width,y+p/width,blend(color,alpha));}
        position+=run;
    }
    lcd.endWrite();
}
}
void LocalDisplay::begin(WhAHeater &adapter,TankSensor &sensor,const HeaterMqtt &broker,TemperatureSensors &external,WiFiManager &wifi) {
    network=&wifi;
    temperatures=&external;
    heater=&adapter;tank=&sensor;mqtt=&broker;
    pinMode(PIN_DISPLAY_BL,OUTPUT);digitalWrite(PIN_DISPLAY_BL,LOW);
    lcd.init();lcd.applyBoardTuning();lcd.setRotation(1);lcd.setColorDepth(16);
    fontData[0].set(DisplayFonts::noto12,sizeof(DisplayFonts::noto12));
    fontData[1].set(DisplayFonts::noto18,sizeof(DisplayFonts::noto18));
    fontData[2].set(DisplayFonts::noto28,sizeof(DisplayFonts::noto28));
    fontsReady=true;
    for(int i=0;i<3;++i)if(!fonts[i].loadFont(&fontData[i]))fontsReady=false;
    if(!fontsReady)LogSerial.println("[Display] Noto font allocation failed; using fallback");
    selectFont(2);
    lcd.setTextWrap(false);pinMode(0,INPUT_PULLUP);
    displayIdle.begin(millis());
    Preferences prefs;
    bool loaded=false;
    if(prefs.begin("lcdtouch",false)){
        if(prefs.isKey("matrix")&&prefs.getBytesLength("matrix")==sizeof(transform.a))
            loaded=prefs.getBytes("matrix",transform.a,sizeof(transform.a))==sizeof(transform.a)&&transform.valid();
        prefs.end();
    }
    if (prefs.begin("lcddisplay", true)) {
        brightness = constrain(prefs.getUChar("brightness", 100), 10, 100);
        contrast = constrain(prefs.getUChar("contrast", 75), 0, 100);
        prefs.end();
    }
    applyContrast();
    backlightPwm = ledcAttach(PIN_DISPLAY_BL, 5000, 8);
    applyBacklight();
    if(!loaded)calibrate();else changePage(Home);
    LogSerial.printf("[Display] ST7796S + XPT2046, 480x320, touch=%s\n",loaded?"calibrated":"calibration required");
}
void LocalDisplay::applyBacklight() {
    if (backlightPwm)
        ledcWrite(PIN_DISPLAY_BL, displayIdle.lit ? (brightness * 255 + 50) / 100 : 0);
    else
        digitalWrite(PIN_DISPLAY_BL, displayIdle.lit ? HIGH : LOW);
}

void LocalDisplay::applyContrast() {
    const auto mix = [this](uint16_t from, uint16_t to) {
        uint16_t result = 0;
        for (const int shift : {0, 5, 11}) {
            const int mask = shift == 5 ? 63 : 31;
            const int a = (from >> shift) & mask;
            const int b = (to >> shift) & mask;
            result |= ((a * (100 - contrast) + b * contrast + 50) / 100) << shift;
        }
        return result;
    };
    bg = mix(0x10C4, 0x0000);
    fg = mix(0xE75E, 0xFFFF);
    caption = mix(0xADD9, 0xFFFF);
    muted = mix(0x95D8, 0xE71C);
    border = mix(0x2A0A, 0xC69F);
    wire = mix(0x536F, 0xC618);
    accent = mix(0x4BF3, 0x9EFF);
}

void LocalDisplay::saveDisplaySettings() {
    if (!displaySettingsDirty) return;
    Preferences prefs;
    if (prefs.begin("lcddisplay", false)) {
        const bool brightnessSaved = prefs.putUChar("brightness", brightness) == 1;
        const bool contrastSaved = prefs.putUChar("contrast", contrast) == 1;
        displaySettingsDirty = !(brightnessSaved && contrastSaved);
        prefs.end();
    }
    if (displaySettingsDirty) LogSerial.println("[Display] Could not save display settings");
}

void LocalDisplay::drawDisplaySlider(int slot, int y, const char *title, int value, int minimum) {
    const String description = String(title) + "  " + String(value) + "%";
    if (slots[slot] == description) return;
    label(slot, 24, y, 432, 26, description, 2);
    const int knob = 32 + (416 * (value - minimum)) / (100 - minimum);
    lcd.fillRect(22, y + 28, 436, 26, bg);
    lcd.fillRect(32, y + 39, 417, 4, border);
    lcd.fillRect(32, y + 39, knob - 31, 4, accent);
    lcd.fillCircle(knob, y + 41, 9, fg);
}

void LocalDisplay::updateDisplaySlider(int x) {
    const int position = constrain(x - 32, 0, 416);
    uint8_t &value = activeSlider == 1 ? brightness : contrast;
    const int minimum = activeSlider == 1 ? 10 : 0;
    const uint8_t next = minimum + (position * (100 - minimum) + 208) / 416;
    if (next == value) return;
    value = next;
    displaySettingsDirty = true;
    if (activeSlider == 1) {
        applyBacklight();
        drawDisplaySlider(2, 55, "Brightness", brightness, 10);
    } else {
        applyContrast();
        lastStatus = 0;
        for (auto &slot : slots) slot = "\x01";
        lcd.fillScreen(bg);
        lcd.drawFastHLine(0,32,480,accent);
        draw();
    }
}

void LocalDisplay::selectFont(int size) {
    if(fontsReady){lcd.setFont(&fonts[size<=1?0:size==2?1:2]);lcd.setTextSize(1);}
    else{lcd.setFont(&lgfx::fonts::Font0);lcd.setTextSize(size);}
}
void LocalDisplay::label(int slot,int x,int y,int w,int h,const String &text,int size,uint16_t color) {
    if(slots[slot]==text)return;slots[slot]=text;
    lcd.fillRect(x,y,w,h,bg);lcd.setTextColor(color ? color : fg,bg);selectFont(size);lcd.setCursor(x,y+2);
    String fitted=text;while(fitted.length()&&lcd.textWidth(fitted)>w)fitted.remove(fitted.length()-1);
    lcd.print(fitted);
}
void LocalDisplay::button(int slot,Rect r,const String &text,bool enabled,bool selected) {
    const String key=text+(enabled?"+":"-")+(selected?"*":"");if(slots[slot]==key)return;slots[slot]=key;
    lcd.fillRoundRect(r.x,r.y,r.w,r.h,5,panelColor);lcd.drawRoundRect(r.x,r.y,r.w,r.h,5,enabled?accent:muted);
    selectFont(2);if(lcd.textWidth(text)>r.w-8)selectFont(1);
    lcd.setTextColor(enabled?(selected?accent:fg):muted,panelColor);
    lcd.setCursor(r.x+(r.w-lcd.textWidth(text))/2,r.y+(r.h-lcd.fontHeight())/2);lcd.print(text);
}
void LocalDisplay::changePage(Page next) {
    if(primingLocked()&&next!=SettingsPage)return;
    if(page==WifiPassword&&next!=WifiPassword)wifiPassword="";
    repeat.reset();
    page=next;for(auto &slot:slots)slot="\x01";lcd.fillScreen(bg);
    lcd.drawFastHLine(0,32,480,accent);
    lastStatus=0;
}
void LocalDisplay::calibrate() {
    if(primingLocked())return;
    repeat.reset();
    calibrating=true;pressed=false;sampleCount=0;calibrationStep=0;sumX=sumY=0;
    lcd.fillScreen(bg);selectFont(2);lcd.setTextColor(fg,bg);lcd.setCursor(12,10);lcd.print("Touch calibration");
    selectFont(1);lcd.setCursor(90,35);lcd.print("Hold each cross, then release");
    const auto p=targets[0];lcd.drawCircle(p.x,p.y,12,accent);lcd.drawLine(p.x-18,p.y,p.x+18,p.y,accent);lcd.drawLine(p.x,p.y-18,p.x,p.y+18,accent);
}
void LocalDisplay::calibrationSample(bool down,uint16_t x,uint16_t y,uint32_t now) {
    if(down){
        if(!pressed){pressed=true;pressedAt=now;sampleCount=0;sumX=sumY=0;}
        if(now-pressedAt>80){sumX+=x;sumY+=y;++sampleCount;}
        return;
    }
    if(!pressed)return;pressed=false;
    if(sampleCount<5)return;
    LocalTouch::Point sample{static_cast<float>(sumX/sampleCount),static_cast<float>(sumY/sampleCount)};
    if(calibrationStep<3){
        rawPoints[calibrationStep]=sample;
        if(calibrationStep==2&&!transform.fit(rawPoints,targets)){calibrate();return;}
    }else{
        const auto mapped=transform.map(sample);
        if(std::abs(mapped.x-targets[3].x)>25||std::abs(mapped.y-targets[3].y)>25){calibrate();return;}
        Preferences prefs;bool saved=false;
        if(prefs.begin("lcdtouch",false)){saved=prefs.putBytes("matrix",transform.a,sizeof(transform.a))==sizeof(transform.a);prefs.end();}
        calibrating=false;message=saved?"Touch calibration saved":"Touch ready; calibration not saved";changePage(page==DisplaySettings?DisplaySettings:Home);return;
    }
    const auto old=targets[calibrationStep];lcd.fillRect(old.x-19,old.y-19,39,39,bg);
    ++calibrationStep;const auto p=targets[calibrationStep];lcd.drawCircle(p.x,p.y,12,accent);
    lcd.drawLine(p.x-18,p.y,p.x+18,p.y,accent);lcd.drawLine(p.x,p.y-18,p.x,p.y+18,accent);
}
void LocalDisplay::drawHeader(bool connected) {
    const bool wifi=network->wifiEnabled()&&WiFi.status()==WL_CONNECTED,ap=network->wifiEnabled()&&(WiFi.getMode()&WIFI_AP)!=0;
    const int rssi=wifi?WiFi.RSSI():0;
    const bool broker=mqtt&&mqtt->connected();
    const int strength=!wifi?0:rssi>=-55?3:rssi>=-70?2:1;
    const String mode=status["mode"]|"--";
    String summary=String(connected?(status["heater_state"]|"Unknown"):"Offline")+" / "+mode;
    summary+=mode=="P1"?"   "+number(status["heating_time_minutes"]," min")+" / Max "+number(status["p1_max_temperature_c"]," C"):
        "   Min "+number(status["min_temperature_c"]," C")+" / Max "+number(status["max_temperature_c"]," C");
    if(!connected)summary="Heater offline";
    const String key=String(wifi)+":"+String(ap)+":"+String(strength)+":"+String(broker)+":"+summary;
    if(slots[20]==key)return;slots[20]=key;
    lcd.fillRect(0,0,480,31,bg);
    const uint16_t wifiColor=wifi?good:ap?accent:muted;
    lcd.fillCircle(24,24,2,wifiColor);
    for(int ring=1;ring<=3;++ring){
        const uint16_t color=(wifi&&ring<=strength)||ap?wifiColor:muted;
        const float radius=ring*6;
        for(int angle=-135;angle<-45;angle+=5){
            const float a=angle*0.017453293f,b=(angle+5)*0.017453293f;
            lcd.drawLine(lround(24+radius*cos(a)),lround(24+radius*sin(a)),lround(24+radius*cos(b)),lround(24+radius*sin(b)),color);
        }
    }
    selectFont(1);
    alphaMask(lcd,48,4,MqttLogo::width,MqttLogo::alpha,sizeof(MqttLogo::alpha),broker?good:muted);
    while(summary.length()&&lcd.textWidth(summary)>340)summary.remove(summary.length()-1);
    lcd.setTextColor(connected?muted:error,bg);lcd.setCursor(84+(340-lcd.textWidth(summary))/2,(32-lcd.fontHeight())/2);lcd.print(summary);
    lcd.startWrite();
    for(int i=0;i<32*32;++i){
        const uint8_t packed=DisplayIcons::gear[i/2];const int a=((i&1)?packed&15:packed>>4);
        if(!a)continue;
        const uint16_t color=((((bg>>11)*(15-a)+(fg>>11)*a+7)/15)<<11)
            |(((((bg>>5)&63)*(15-a)+((fg>>5)&63)*a+7)/15)<<5)
            |(((bg&31)*(15-a)+(fg&31)*a+7)/15);
        lcd.drawPixel(434+i%32,i/32,color);
    }
    lcd.endWrite();
}
void LocalDisplay::metricTile(int slot,int x,int y,const char *title,const String &value,const String &unit) {
    const String key=String(title)+":"+value+":"+unit;
    if(slots[slot]==key)return;slots[slot]=key;
    lcd.fillRoundRect(x,y,110,40,5,panelColor);lcd.drawRoundRect(x,y,110,40,5,border);
    selectFont(1);lcd.setTextColor(caption,panelColor);lcd.setCursor(x+8,y+5);lcd.print(title);
    const int unitWidth=lcd.textWidth(unit);
    lcd.setCursor(x+102-unitWidth,y+23);lcd.print(unit);
    selectFont(2);String fitted=value;
    const int available=unit.length()?90-unitWidth:94;
    if(lcd.textWidth(fitted)>available)selectFont(1);
    while(fitted.length()&&lcd.textWidth(fitted)>available)fitted.remove(fitted.length()-1);
    lcd.setTextColor(fg,panelColor);lcd.setCursor(x+8,y+20);lcd.print(fitted);
}
void LocalDisplay::drawHeater(bool connected) {
    const String key=String(connected);if(slots[22]==key)return;slots[22]=key;
    for(int i=0;i<20;++i)slots[i]="\x01";
    lcd.fillRect(12,40,456,218,bg);
    alphaMask(lcd,155,80,HeaterSideArtwork::width,HeaterSideArtwork::alpha,sizeof(HeaterSideArtwork::alpha),connected?0xB63A:muted);
    // Orthogonal leaders from the approved 480x320 side-view preview.
    auto segment=[&](int x1,int y1,int x2,int y2,bool dashed=false){
        if(!dashed){lcd.drawLine(x1,y1,x2,y2,wire);return;}
        const int length=abs(x2-x1)+abs(y2-y1),dx=(x2>x1)-(x2<x1),dy=(y2>y1)-(y2<y1);
        for(int p=0;p<=length;++p)if(p%6<3)lcd.drawPixel(x1+p*dx,y1+p*dy,wire);
    };
    segment(358,64,346,64,true);segment(346,64,346,84,true);segment(346,84,233,84,true);segment(233,84,233,100,true);
    segment(358,110,340,110,true);segment(340,110,340,94,true);segment(340,94,249,94,true);segment(249,94,249,100,true);
    segment(122,110,132,110);segment(132,110,132,125);segment(132,125,219,125);
    segment(122,156,136,156);segment(136,156,136,147);segment(136,147,219,147);
    segment(358,156,348,156);segment(348,156,348,116);segment(348,116,310,116);
    segment(122,202,130,202);segment(130,202,130,237);segment(130,237,144,237);
    segment(358,202,350,202);segment(350,202,350,237);segment(350,237,337,237);
    segment(264,207,264,218);segment(264,218,240,218);segment(240,218,240,226);
    auto pump=[&](int x,int y,uint16_t color){
        lcd.fillRoundRect(x,y,22,10,3,bg);lcd.drawRoundRect(x,y,22,10,3,color);
        lcd.drawLine(x+5,y,x+5,y+9,color);lcd.drawLine(x+17,y,x+17,y+9,color);
        lcd.drawLine(x-6,y+5,x,y+5,color);lcd.drawLine(x+22,y+5,x+28,y+5,color);
    };
    pump(144,232,fuelColor);pump(315,232,waterColor);
}

void LocalDisplay::draw() {
    if(page==WifiList||page==WifiPassword){drawWifi();return;}
    const bool connected=status["heater_connected"]|false,canEdit=status["can_settings"]|false;
    const String mode=status["mode"]|"--";
    if(page==Home){
        drawHeader(connected);drawHeater(connected);
        if (status["tank_enabled"] | false) {
            metricTile(10,185,40,"Tank level",number(status["tank_level_percent"],""),"%");
        }
        metricTile(0,12,44,"Supply",number(status["supply_voltage_v"],"",1),"V");
        metricTile(1,12,90,"Water temp",number(status["current_temperature_c"],"",1),"C");
        metricTile(2,12,136,"Internal 2",number(status["sensor_byte12_temperature_c"],"",1),"C");
        metricTile(4,358,44,"Flow",number(status["flow_temperature_c"],"",1),"C");
        metricTile(5,358,90,"Return",number(status["return_temperature_c"],"",1),"C");
        auto output=[&](const char *name,const char *rate,const char *defaultUnit,int digits,String &unit){
            unit=defaultUnit;const auto a=status["actuators"][name];
            if(String(a["mapping"]|"unassigned")!="mapped")return String("--");
            if(rate&&!a[rate].isNull())return number(a[rate],"",digits);
            if(!a["percent"].isNull()){unit="%";return number(a["percent"],"",0);}
            unit="";return a["running"].isNull()?String("--"):String(a["running"].as<bool>()?"On":"Off");
        };
        String unit;String value=output("blower","rpm","rpm",0,unit);metricTile(6,358,136,"Blower",value,unit);
        value=output("dosing_pump","hz","Hz",1,unit);metricTile(3,12,182,"Dosing pump",value,unit);
        value=output("circulation_pump",nullptr,"",0,unit);metricTile(7,358,182,"Water pump*",value,unit);
        const String exhaust=number(status["exhaust_temperature_c"],"");
        if(slots[8]!=exhaust){
            slots[8]=exhaust;lcd.fillRoundRect(192,226,96,30,5,panelColor);lcd.drawRoundRect(192,226,96,30,5,border);
            selectFont(1);lcd.setTextColor(caption,panelColor);lcd.setCursor(200,235);lcd.print("Exhaust");lcd.setCursor(277,239);lcd.print("C");
            selectFont(2);if(lcd.textWidth(exhaust)>30)selectFont(1);
            lcd.setTextColor(fg,panelColor);lcd.setCursor(249,231);lcd.print(exhaust);
        }
        const String fault=status["fault"]["code"]|"";
        const String faultText=status["fault"]["message"]|"";
        const String faultLabel=fault+(fault.length()&&faultText.length()?" - "+faultText:String(""));
        label(9,12,260,456,16,fault.length()?faultLabel:message,1,fault.length()?error:accent);
        const bool stop=!connected||status["state_raw"].as<int>()!=0xF0;
        const bool cooling = connected && (status["cooldown"] | false);
        button(11,powerButton,cooling?"Cooling down...":stop?(connected?"Stop heater":"Send STOP (status unknown)"):"Start heater",
               !cooling && (status[stop?"can_stop":"can_start"]|false));
    }else if(page==SettingsPage){
        const bool locked=primingLocked();
        label(0,12,2,456,28,"Settings");
        button(8,programButton,programName(mode),canEdit&&!locked);
        button(9,lowButton,mode=="P1"?"Time "+number(status["heating_time_minutes"],"m"):"Min "+number(status["min_temperature_c"],"C"),canEdit&&!locked);
        button(10,highButton,"Max "+number(mode=="P1"?status["p1_max_temperature_c"]:status["max_temperature_c"],"C"),canEdit&&!locked);
        button(14,dataButton,"Live data",!locked);
        const bool primeOff=locked||(status["fuel_priming"]|false)||(status["priming_command"]["owns_session"]|false)||(status["priming_command"]["possible_active"]|false);
        String primeText=primeOff?"Stop fuel priming":"Start fuel priming (2 min)";
        if((status["priming_command"]["owns_session"]|false)&&(status["priming_command"]["requested_on"]|false)){
            char remaining[12];LocalTouch::primingCountdown(remaining,sizeof(remaining),status["priming_command"]["remaining_seconds"]|0U);
            primeText="Stop fuel priming ("+String(remaining)+")";
        }else if(String(status["priming_command"]["result"]|"")=="stopping")primeText="Stopping fuel priming...";
        button(17,primingButton,primeText,status[primeOff?"can_priming_off":"can_priming_on"]|false);
        button(15,wifiButton,network->wifiEnabled()?"Turn Wi-Fi off":"Turn Wi-Fi on",!locked);
        button(1,calButton,"Display Settings",!locked);button(16,backButton,"Back",!locked);
        label(12,12,250,456,18,message.length()?message:locked?"Stop fuel priming to leave Settings":"",1,accent);
    }else if(page==DisplaySettings){
        label(0,12,2,456,28,"Display Settings");
        drawDisplaySlider(2,55,"Brightness",brightness,10);
        drawDisplaySlider(3,130,"Contrast",contrast,0);
        button(4,calButton,"Calibrate touch");
        button(16,backButton,"Back");
    }else if(page==Details){
        drawDetails();
    }else if(page==Program){
        label(0,12,2,456,28,"Select program");
        for(int i=0;i<3;++i)button(i+1,{12,52+i*48,456,32},programName("P"+String(i+1)),canEdit,selectedProgram==i);
        button(5,backButton,"Back");button(6,applyButton,"Apply",canEdit);
        label(7,12,216,456,18,message,1,accent);
    }else if(page==Start){
        label(0,12,2,456,28,"Confirm heater start");
        label(1,20,90,440,28,"Start heater in "+mode+"?");
        button(2,backButton,"Cancel");button(3,applyButton,"START",status["can_start"]|false);
        label(4,12,198,456,30,message,1,accent);
    }else{
        const char *title=page==Time?"P1 heating time":page==P1Max?"P1 maximum temperature":page==Minimum?"P2/P3 minimum temperature":"P2/P3 maximum temperature";
        label(0,12,2,456,28,title);
        drawEditedValue();
        button(2,minusButton,"-",canEdit);button(3,plusButton,"+",canEdit);button(4,backButton,"Back");button(5,applyButton,"Apply",canEdit);
        label(6,12,198,456,30,message,1,accent);
    }
}
void LocalDisplay::drawEditedValue(){
    const String value=String(edited)+(page==Time?" min":" C");
    if(slots[1]==value)return;slots[1]=value;
    lcd.fillRect(122,128,236,44,bg);selectFont(3);lcd.setTextColor(fg,bg);
    lcd.setCursor(122+(236-lcd.textWidth(value))/2,128+(44-lcd.fontHeight())/2);lcd.print(value);
}
int LocalDisplay::repeatDirection(int x,int y) const{
    if(primingLocked())return 0;
    if(!(page==Time||page==P1Max||page==Minimum||page==Maximum)||!(status["can_settings"]|false))return 0;
    return minusButton.contains(x,y)?-1:plusButton.contains(x,y)?1:0;
}
void LocalDisplay::adjustEdited(int direction){
    const int value=LocalTouch::adjustEditorValue(edited,direction,page==Time);
    if(value!=edited){edited=value;drawEditedValue();}
}
void LocalDisplay::drawDetails() {
    label(0,12,2,456,28,"Live data");
    const char *tabs[]={"Sensors","Heater","Bus","Outputs"};
    for(int i=0;i<4;++i)button(i+1,{12+i*116,40,108,32},tabs[i],true,detailTab==i);
    button(27,backButton,"Back");
    auto row=[&](int i,const String &name,const String &value){label(5+i*2,12,80+i*16,214,16,name,1,muted);label(6+i*2,230,80+i*16,238,16,value,1);};
    const auto link=status["heater_link"];
    auto n=[&](const char *name,const char *suffix="",int digits=0){return number(status[name],suffix,digits);};
    if(detailTab==0){
        row(0,"Supply voltage",n("supply_voltage_v"," V",2));
        row(1,"Exhaust / raw",n("exhaust_temperature_c"," C")+" / "+n("exhaust_raw"));
        row(2,"Water temp (T7) / raw",n("sensor_byte7_temperature_c"," C",1)+" / "+n("sensor_byte7_raw"));
        row(3,"Internal 2 (T12) / raw",n("sensor_byte12_temperature_c"," C",1)+" / "+n("sensor_byte12_raw"));
        row(4,"Current temperature",n("current_temperature_c"," C",1));
        row(5,"Flow temperature",n("flow_temperature_c"," C",1));
        row(6,"Return temperature",n("return_temperature_c"," C",1));
        row(7,"Tank level / volume",n("tank_level_percent"," %",1)+" / "+n("tank_volume_l"," L",1));
        row(8,"Tank status",status["tank_status"]|"--");
        row(9,"Tank sensor",(status["tank_enabled"]|false)?"Enabled":"Disabled");
        label(26,12,240,456,14,"",1,accent);
    }else if(detailTab==1){
        row(0,"Program",programName(status["mode"]|""));
        row(1,"State / raw",String(status["heater_state"]|"--")+" / "+n("state_raw"));
        row(2,"P1 heating time",n("heating_time_minutes"," min"));
        row(3,"P1 maximum",n("p1_max_temperature_c"," C"));
        row(4,"P2/P3 min / max",n("min_temperature_c"," C")+" / "+n("max_temperature_c"," C"));
        row(5,"Remaining time",n("remaining_seconds"," s"));
        row(6,"Power command",status["power_command"]["result"]|"--");
        row(7,"Settings command",status["settings_command"]["result"]|"--");
        row(8,"Fault",status["fault"]["code"]|"none");
        label(23,12,224,456,16,status["control_reason"]|"",1,accent);
        label(26,12,240,456,14,status["fault"]["message"]|"",1,error);
    }else if(detailTab==2){
        row(0,"Bus mode / baud",String(link["mode"]|"--")+" / "+number(link["baud"],""));
        row(1,"RX / TX / NSLP",number(link["rx_pin"],"")+" / "+number(link["tx_pin"],"")+" / "+number(link["nslp_pin"],""));
        row(2,"Poll / stale threshold",number(link["poll_interval_ms"]," ms")+" / "+number(link["stale_after_ms"]," ms"));
        row(3,"Queries / replies",number(link["sent_queries"],"")+" / "+number(link["received_frames"],""));
        row(4,"Rejected / timeouts",number(link["rejected_frames"],"")+" / "+number(link["timeouts"],""));
        row(5,"Last reply age",number(link["last_response_age_ms"]," ms"));
        row(6,"Waiting / enabled",String((link["waiting"]|false)?"yes":"no")+" / "+((link["enabled"]|false)?"yes":"no"));
        row(7,"Can start / stop / edit",String((status["can_start"]|false)?"yes":"no")+" / "+((status["can_stop"]|false)?"yes":"no")+" / "+((status["can_settings"]|false)?"yes":"no"));
        const String frame=link["last_frame"]|"--";
        label(21,12,208,456,16,frame.substring(0,30),1);label(23,12,224,456,16,frame.substring(30),1);
        const String ip=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():WiFi.softAPIP().toString();
        label(26,12,240,456,14,"IP "+ip,1,muted);
    }else{
        auto rawByte=[&](int position){
            const String key="raw_byte_"+String(position);const auto value=status[key];if(value.isNull())return String("--");
            const uint8_t raw=value.as<uint8_t>();char bits[9],text[32];WhA::bits8(raw,bits);snprintf(text,sizeof text,"0x%02X / %u / %s",raw,raw,bits);return String(text);
        };
        auto output=[&](const char *name,const char *field,const char *unit){
            const auto a=status["actuators"][name];if(String(a["mapping"]|"unassigned")!="mapped")return String("Unassigned");
            const auto value=a[field];if(value.isNull())return String("--");
            if(String(field)=="running")return String(value.as<bool>()?"On":"Off");return number(value,unit,String(field)=="percent"?0:1);
        };
        row(0,"Blower running",output("blower","running",""));
        row(1,"Blower output",output("blower","percent"," %"));
        row(2,"Dosing pump running",output("dosing_pump","running",""));
        row(3,"Dosing pump rate",output("dosing_pump","hz"," Hz"));
        row(4,"Water pump (inferred)",output("circulation_pump","running",""));
        const int positions[]={2,11,13,15,17};
        for(int i=0;i<5;++i)row(5+i,"Byte "+String(positions[i]),rawByte(positions[i]));
        label(26,12,240,456,14,"State byte 3: "+rawByte(3),1,muted);
    }
}
bool LocalDisplay::command(JsonDocument &request) {
    JsonDocument result;executeHeaterCommand(*heater,request.as<JsonVariantConst>(),result);
    if(result["accepted"].as<bool>()){
        commandId=result["id"];commandKind=result["kind"].as<String>();
        if(commandKind=="priming"&&String(request["power"]|"")=="on")primingView.start(commandId);
        lastResult="queued";message="Command queued; waiting for heater";return true;
    }
    message=result["message"]|"Command rejected";return false;
}
void LocalDisplay::touchTap(int x,int y) {
    if (page == DisplaySettings) {
        if (primingLocked()) return;
        if (backButton.contains(x,y)) {
            saveDisplaySettings();
            changePage(SettingsPage);
        } else if (calButton.contains(x,y)) {
            calibrate();
        }
        return;
    }
    if(page==WifiList||page==WifiPassword){wifiTap(x,y);return;}
    const bool canEdit=status["can_settings"]|false;
    const String mode=status["mode"]|"";
    if(page==Home){
        if(Rect{0,0,44,32}.contains(x,y)){
            if(!primingLocked()) {
                if(network->wifiEnabled()) startWifiScan();
                else message="Wi-Fi is off. Enable it in Settings.";
            }
            return;
        }
        if(gearButton.contains(x,y)){message="";changePage(SettingsPage);return;}
        if(powerButton.contains(x,y)){
            if (status["cooldown"] | false) return;
            const bool stop=!(status["heater_connected"]|false)||status["state_raw"].as<int>()!=0xF0;
            if(stop&&(status["can_stop"]|false)){
                JsonDocument request;request["action"]="set_power";request["power"]="off";command(request);
            }else if(!stop&&(status["can_start"]|false)){message="";changePage(Start);}
        }
    }else if(page==SettingsPage){
        if(primingButton.contains(x,y)){
            const bool off=primingLocked()||(status["fuel_priming"]|false)||(status["priming_command"]["owns_session"]|false)||(status["priming_command"]["possible_active"]|false);
            if(status[off?"can_priming_off":"can_priming_on"]|false){JsonDocument request;request["action"]="set_priming";request["power"]=off?"off":"on";command(request);}
            return;
        }
        if(primingLocked())return;
        if(backButton.contains(x,y)){message="";changePage(Home);return;}
        if(dataButton.contains(x,y)){detailTab=0;changePage(Details);return;}
        if(calButton.contains(x,y)){changePage(DisplaySettings);return;}
        if(wifiButton.contains(x,y)){
            if(network->setWifiEnabled(!network->wifiEnabled()))
                message=network->wifiEnabled()?"Wi-Fi on (saved)":"Wi-Fi off (saved)";
            else
                message="Could not save Wi-Fi setting";
            return;
        }
        if(programButton.contains(x,y)&&canEdit){selectedProgram=mode=="P2"?1:mode=="P3"?2:0;message="";changePage(Program);return;}
        if((lowButton.contains(x,y)||highButton.contains(x,y))&&canEdit){
            editingMode=mode;const bool low=lowButton.contains(x,y);
            Page target=low?(mode=="P1"?Time:Minimum):(mode=="P1"?P1Max:Maximum);
            const char *field=target==Time?"heating_time_minutes":target==P1Max?"p1_max_temperature_c":target==Minimum?"min_temperature_c":"max_temperature_c";
            if(status[field].isNull()){message="Setting unavailable";return;}
            edited=status[field].as<int>();message="";changePage(target);return;
        }
    }else{
        if(backButton.contains(x,y)){message="";changePage(page==Start?Home:SettingsPage);return;}
        if(page==Details){for(int i=0;i<4;++i)if(Rect{12+i*116,40,108,32}.contains(x,y)){detailTab=i;changePage(Details);return;}return;}
        if(page==Program){
            for(int i=0;i<3;++i)if(Rect{12,52+i*48,456,32}.contains(x,y)&&canEdit){selectedProgram=i;return;}
        }else if(page!=Start){
            if(canEdit&&minusButton.contains(x,y))adjustEdited(-1);
            if(canEdit&&plusButton.contains(x,y))adjustEdited(1);
        }
        if(applyButton.contains(x,y)){
            JsonDocument request;
            if(page==Start){request["action"]="set_power";request["power"]="on";request["confirmed"]=true;}
            else if(page==Program){request["action"]="set_mode";request["mode"]="P"+String(selectedProgram+1);}
            else{
                if(editingMode!=mode){message="Program changed; reopen editor";return;}
                request["action"]=page==Time?"set_heating_time":page==P1Max?"set_p1_max":page==Minimum?"set_min_temperature":"set_max_temperature";
                request[page==Time?"heating_time_minutes":page==Minimum?"min_temperature_c":"max_temperature_c"]=edited;
            }
            if(command(request))changePage(page==Start?Home:SettingsPage);
        }
    }
}
void LocalDisplay::loop() {
    const uint32_t now=millis();
    if(digitalRead(0)==LOW){if(!bootAt)bootAt=now;if(!bootHandled&&now-bootAt>=2000){bootHandled=true;calibrate();}}
    else{bootAt=0;bootHandled=false;}
    if(now-lastTouch>=20){
        lastTouch=now;uint16_t rx=0,ry=0;const bool down=lcd.getTouchRaw(&rx,&ry);
        const bool active=LocalTouch::DisplayIdle::heaterActive(status["heater_connected"]|false,status["state_raw"]|-1);
        const bool wasLit=displayIdle.lit;
        const bool wakeOnly=displayIdle.update(now,down,active);
        if(wasLit!=displayIdle.lit)applyBacklight();
        const uint8_t color=LocalTouch::statusLed(displayIdle.lit,status["heater_connected"]|false,
            status["state_raw"]|-1,network->wifiEnabled()&&WiFi.status()==WL_CONNECTED,
            mqtt&&mqtt->configured(),mqtt&&mqtt->connected(),now);
        if(color!=ledColor){
            ledColor=color;
            digitalWrite(22,(color&4)?LOW:HIGH);
            digitalWrite(16,(color&2)?LOW:HIGH);
            digitalWrite(17,(color&1)?LOW:HIGH);
        }
        if(wakeOnly){pressed=false;repeat.reset();}
        else if(calibrating)calibrationSample(down,rx,ry,now);
        else{
            const auto mapped=transform.map({static_cast<float>(rx),static_cast<float>(ry)});
            if(down){lastX=lround(mapped.x);lastY=lround(mapped.y);}
            if(down&&!pressed){pressed=true;pressedAt=now;downX=lastX;downY=lastY;repeat.begin(repeatDirection(lastX,lastY),now);}
            if (down && pressed && page == DisplaySettings && !primingLocked()) {
                if (!activeSlider) {
                    if (Rect{22,83,436,30}.contains(downX,downY)) activeSlider = 1;
                    else if (Rect{22,158,436,30}.contains(downX,downY)) activeSlider = 2;
                }
                if (activeSlider) updateDisplaySlider(lastX);
            }
            if(down&&pressed){const int dir=repeat.update(repeatDirection(lastX,lastY),now);if(dir)adjustEdited(dir);}
            if(!down&&pressed){
                const bool sliderCaptured = activeSlider != 0;
                if (sliderCaptured) {
                    activeSlider = 0;
                    saveDisplaySettings();
                }
                const bool captured=repeat.captured;
                if(captured&&!repeat.stepped){const int dir=repeat.update(repeatDirection(lastX,lastY),now);if(dir)adjustEdited(dir);}
                pressed=false;repeat.reset();
                if(!sliderCaptured&&!captured&&now-pressedAt>=60&&now-pressedAt<=1500&&abs(lastX-downX)<24&&abs(lastY-downY)<24)touchTap(downX,downY);
            }
        }
    }
    if(calibrating)return;
    if(now-lastStatus>=250||lastStatus==0){
        lastStatus=now;status.clear();heater->writeStatus(status);tank->writeStatus(status);
        temperatures->writeStatus(status);
        const auto prime=status["priming_command"];
        const bool knownOff=(status["heater_connected"]|false)&&!status["fuel_priming"].isNull()&&!status["fuel_priming"].as<bool>();
        primingView.update(status["fuel_priming"]|false,prime["owns_session"]|false,prime["possible_active"]|false,knownOff,prime["id"]|0U);
        if(primingLocked()&&page!=SettingsPage)changePage(SettingsPage);
        if(commandId){
            JsonVariantConst actual=status[commandKind=="power"?"power_command":commandKind=="priming"?"priming_command":"settings_command"];
            const String result=actual["id"].as<uint32_t>()==commandId?String(actual["result"]|""):String("superseded");
            if(result!=lastResult){lastResult=result;message=String("Heater command: ")+result;}
        }
        draw();
    }
}
