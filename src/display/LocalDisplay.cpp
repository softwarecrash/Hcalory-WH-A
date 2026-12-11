#include "LocalDisplay.h"
#include "NotoFonts.h"
#include "HeaterArtwork.h"
#include "DisplayIcons.h"
#include "heater/HeaterCommands.h"
#include "core/LogSerial.h"
#include <Preferences.h>
#include <WiFi.h>
using LocalTouch::Rect;
namespace {
constexpr uint16_t bg=0x0843,fg=0xEF5D,accent=0xEDE7,panelColor=0x18C6,muted=0x73AE;
constexpr uint16_t good=0x5EAC,error=0xFB2C;
constexpr Rect programButton{12,52,220,32}, lowButton{240,52,110,32}, highButton{358,52,110,32};
constexpr Rect powerButton{12,280,456,32}, backButton{12,280,456,32}, applyButton{12,240,456,32};
constexpr Rect minusButton{20,134,90,32},plusButton{370,134,90,32},gearButton{426,0,48,32};
constexpr Rect dataButton{12,100,456,32},wifiButton{12,148,456,32},calButton{12,196,456,32};
constexpr LocalTouch::Point targets[4]={{24,60},{456,60},{24,280},{240,170}};
String number(JsonVariantConst value,const char *suffix,int digits=0){return value.isNull()?String("--"):String(value.as<double>(),digits)+suffix;}
String programName(const String &mode){return mode=="P1"?"P1 - Normal":mode=="P2"?"P2 - Cycle":mode=="P3"?"P3 - Constant temperature":"Program --";}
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
    lcd.setTextWrap(false);digitalWrite(PIN_DISPLAY_BL,HIGH);pinMode(0,INPUT_PULLUP);
    Preferences prefs;
    bool loaded=false;
    if(prefs.begin("lcdtouch",false)){
        if(prefs.isKey("matrix")&&prefs.getBytesLength("matrix")==sizeof(transform.a))
            loaded=prefs.getBytes("matrix",transform.a,sizeof(transform.a))==sizeof(transform.a)&&transform.valid();
        prefs.end();
    }
    if(!loaded)calibrate();else changePage(Home);
    LogSerial.printf("[Display] ST7796S + XPT2046, 480x320, touch=%s\n",loaded?"calibrated":"calibration required");
}
void LocalDisplay::selectFont(int size) {
    if(fontsReady){lcd.setFont(&fonts[size<=1?0:size==2?1:2]);lcd.setTextSize(1);}
    else{lcd.setFont(&lgfx::fonts::Font0);lcd.setTextSize(size);}
}
void LocalDisplay::label(int slot,int x,int y,int w,int h,const String &text,int size,uint16_t color) {
    if(slots[slot]==text)return;slots[slot]=text;
    lcd.fillRect(x,y,w,h,bg);lcd.setTextColor(color,bg);selectFont(size);lcd.setCursor(x,y+2);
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
    repeat.reset();
    page=next;for(auto &slot:slots)slot="\x01";lcd.fillScreen(bg);
    lcd.drawFastHLine(0,32,480,accent);
    lastStatus=0;
}
void LocalDisplay::calibrate() {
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
        calibrating=false;message=saved?"Touch calibration saved":"Touch ready; calibration not saved";changePage(Home);return;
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
    const String voltage=status["supply_voltage_v"].isNull()?"-- V":number(status["supply_voltage_v"]," V",1);
    const String key=String(wifi)+":"+String(ap)+":"+String(strength)+":"+String(broker)+":"+String(connected)+":"+voltage;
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
    lcd.fillCircle(73,16,4,broker?good:muted);lcd.setTextColor(broker?good:muted,bg);lcd.setCursor(84,8);lcd.print("MQTT");
    lcd.fillCircle(171,16,4,connected?good:error);lcd.setTextColor(connected?good:error,bg);lcd.setCursor(182,8);lcd.print(connected?"Heater online":"Heater offline");
    lcd.fillRect(383,2,6,4,fg);lcd.fillRect(399,2,6,4,fg);
    lcd.drawRoundRect(377,6,34,25,3,fg);
    const String batteryValue=status["supply_voltage_v"].isNull()?"--V":number(status["supply_voltage_v"],"V",1);
    selectFont(1);lcd.setTextColor(fg,bg);lcd.setTextSize(0.9f,1.0f);
    lcd.setCursor(394-lcd.textWidth(batteryValue)/2,12);lcd.print(batteryValue);lcd.setTextSize(1);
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
void LocalDisplay::drawTank() {
    const auto value=status["tank_level_percent"];
    const String key=number(value," %",1)+number(status["tank_volume_l"]," L",1);if(slots[21]==key)return;slots[21]=key;
    lcd.fillRect(330,36,142,210,bg);
    // Technical reservoir with a shallow top/right face and actual liquid level.
    lcd.fillTriangle(346,82,358,70,456,70,panelColor);lcd.fillTriangle(346,82,456,70,444,82,panelColor);
    lcd.fillTriangle(444,82,456,70,456,210,panelColor);lcd.fillTriangle(444,82,456,210,444,222,panelColor);
    lcd.drawLine(346,82,358,70,fg);lcd.drawLine(358,70,456,70,fg);lcd.drawLine(456,70,456,210,fg);
    lcd.drawLine(456,70,444,82,fg);lcd.drawLine(456,210,440,222,fg);
    lcd.drawRoundRect(346,82,98,140,6,fg);lcd.drawEllipse(403,75,12,3,fg);
    constexpr uint16_t fuel=0x2946;
    const int height=value.isNull()?0:lround(constrain(value.as<float>(),0.0f,100.0f)*1.28f);
    const int surface=216-height;
    if(height>0){lcd.fillRect(350,surface,90,height,fuel);lcd.drawFastHLine(350,surface,7,accent);lcd.drawFastHLine(433,surface,7,accent);}
    auto text=[&](const String &s,int y,int size,uint16_t color){
        selectFont(size);const int x=395-lcd.textWidth(s)/2;
        if(surface>88){lcd.setClipRect(350,88,90,surface-88);lcd.setTextColor(color,bg);lcd.setCursor(x,y);lcd.print(s);}
        if(height>0){lcd.setClipRect(350,surface,90,height);lcd.setTextColor(color,fuel);lcd.setCursor(x,y);lcd.print(s);}
        lcd.clearClipRect();
    };
    text("Tank",108,1,fg);
    text(value.isNull()?String("-- %"):String(value.as<float>(),0)+" %",133,3,fg);
    text(number(status["tank_volume_l"]," L",1),178,1,fg);
}
void LocalDisplay::drawHeater(bool connected) {
    const bool flow=!status["flow_temperature_c"].isNull(),ret=!status["return_temperature_c"].isNull();
    const String key=String(connected)+String(flow)+String(ret);if(slots[22]==key)return;slots[22]=key;
    slots[5]=slots[8]="\x01";
    lcd.fillRect(96,49,234,195,bg);
    const uint16_t outline=connected?fg:muted;
    // Actual WH-A technical illustration from the manufacturer's manual cover.
    lcd.startWrite();
    for(const auto &s:HeaterArtwork::segments)lcd.drawLine(100+lround(s[0]*1.2f),54+lround(s[1]*1.2f),100+lround(s[2]*1.2f),54+lround(s[3]*1.2f),outline);
    lcd.endWrite();
    // Value callouts stay outside the original illustration.
    lcd.drawLine(276,199,276,215,accent);
    lcd.drawLine(90,116,98,116,muted);lcd.drawLine(98,116,134,150,muted);lcd.fillCircle(134,150,2,fg);
    lcd.drawLine(90,202,114,202,muted);lcd.drawLine(114,202,152,188,muted);lcd.fillCircle(152,188,2,fg);
    if(flow){lcd.drawLine(160,49,160,56,muted);lcd.drawLine(160,56,183,72,muted);lcd.fillCircle(183,72,2,fg);}
    if(ret){lcd.drawLine(268,49,268,57,muted);lcd.drawLine(268,57,226,80,muted);lcd.fillCircle(226,80,2,fg);}
}
void LocalDisplay::draw() {
    const bool connected=status["heater_connected"]|false,canEdit=status["can_settings"]|false;
    const String mode=status["mode"]|"--";
    if(page==Home){
        drawHeader(connected);
        label(0,12,40,84,24,connected?(status["heater_state"]|"Unknown"):"Offline");
        drawHeater(connected);
        label(2,12,84,78,16,"Internal 1",1,muted);
        label(4,12,104,78,24,number(status["sensor_byte7_fahrenheit_c"]," C",1));
        label(6,12,170,78,16,"Internal 2",1,muted);
        label(7,12,190,78,24,number(status["sensor_byte12_fahrenheit_c"]," C",1));
        label(5,272,218,56,24,number(status["exhaust_temperature_c"]," C"),2,accent);
        label(16,110,34,100,15,status["flow_temperature_c"].isNull()?String(""):"Flow "+number(status["flow_temperature_c"]," C",1),1);
        label(17,214,34,114,15,status["return_temperature_c"].isNull()?String(""):"Return "+number(status["return_temperature_c"]," C",1),1);
        drawTank();
        const String fault=status["fault"]["code"]|"";
        label(8,12,226,240,18,programName(mode),1,muted);
        const bool stop=!connected||status["state_raw"].as<int>()!=0xF0;
        button(11,powerButton,stop?(connected?"Stop heater":"Send STOP (status unknown)"):"Start heater",status[stop?"can_stop":"can_start"]|false);
        label(12,12,246,456,16,fault.length()?fault+"  "+String(status["fault"]["message"]|""):message,1,fault.length()?error:accent);
    }else if(page==SettingsPage){
        label(0,12,2,456,28,"Settings");
        button(8,programButton,programName(mode),canEdit);
        button(9,lowButton,mode=="P1"?"Time "+number(status["heating_time_minutes"],"m"):"Min "+number(status["min_temperature_c"],"C"),canEdit);
        button(10,highButton,"Max "+number(mode=="P1"?status["p1_max_temperature_c"]:status["max_temperature_c"],"C"),canEdit);
        button(14,dataButton,"Live data");
        button(15,wifiButton,network->wifiEnabled()?"Turn Wi-Fi off":"Turn Wi-Fi on");
        button(1,calButton,"Calibrate touch");button(16,backButton,"Back");
        label(12,12,240,456,24,message,1,accent);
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
    if(!(page==Time||page==P1Max||page==Minimum||page==Maximum)||!(status["can_settings"]|false))return 0;
    return minusButton.contains(x,y)?-1:plusButton.contains(x,y)?1:0;
}
void LocalDisplay::adjustEdited(int direction){
    const int value=LocalTouch::adjustEditorValue(edited,direction,page==Time);
    if(value!=edited){edited=value;drawEditedValue();}
}
void LocalDisplay::drawDetails() {
    label(0,12,2,456,28,"Live data");
    const char *tabs[]={"Sensors","Heater","Bus"};
    for(int i=0;i<3;++i)button(i+1,{12+i*156,40,144,32},tabs[i],true,detailTab==i);
    button(4,backButton,"Back");
    auto row=[&](int i,const String &name,const String &value){label(5+i*2,12,80+i*16,214,16,name,1,muted);label(6+i*2,230,80+i*16,238,16,value,1);};
    const auto link=status["heater_link"];
    auto n=[&](const char *name,const char *suffix="",int digits=0){return number(status[name],suffix,digits);};
    if(detailTab==0){
        row(0,"Supply voltage",n("supply_voltage_v"," V",2));
        row(1,"Exhaust / raw",n("exhaust_temperature_c"," C")+" / "+n("exhaust_raw"));
        row(2,"Internal 1 (T7) / raw",n("sensor_byte7_fahrenheit_c"," C",1)+" / "+n("sensor_byte7_raw"));
        row(3,"Internal 2 (T12) / raw",n("sensor_byte12_fahrenheit_c"," C",1)+" / "+n("sensor_byte12_raw"));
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
    }else{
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
    }
}
bool LocalDisplay::command(JsonDocument &request) {
    JsonDocument result;executeHeaterCommand(*heater,request.as<JsonVariantConst>(),result);
    if(result["accepted"].as<bool>()){
        commandId=result["id"];commandKind=result["kind"].as<String>();lastResult="queued";message="Command queued; waiting for heater";return true;
    }
    message=result["message"]|"Command rejected";return false;
}
void LocalDisplay::touchTap(int x,int y) {
    const bool canEdit=status["can_settings"]|false;
    const String mode=status["mode"]|"";
    if(page==Home){
        if(gearButton.contains(x,y)){message="";changePage(SettingsPage);return;}
        if(powerButton.contains(x,y)){
            const bool stop=!(status["heater_connected"]|false)||status["state_raw"].as<int>()!=0xF0;
            if(stop&&(status["can_stop"]|false)){
                JsonDocument request;request["action"]="set_power";request["power"]="off";command(request);
            }else if(!stop&&(status["can_start"]|false)){message="";changePage(Start);}
        }
    }else if(page==SettingsPage){
        if(backButton.contains(x,y)){message="";changePage(Home);return;}
        if(dataButton.contains(x,y)){detailTab=0;changePage(Details);return;}
        if(calButton.contains(x,y)){calibrate();return;}
        if(wifiButton.contains(x,y)){network->setWifiEnabled(!network->wifiEnabled());message=network->wifiEnabled()?"Wi-Fi enabled":"Wi-Fi off until restart";return;}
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
        if(page==Details){for(int i=0;i<3;++i)if(Rect{12+i*156,40,144,32}.contains(x,y)){detailTab=i;changePage(Details);return;}return;}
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
        if(calibrating)calibrationSample(down,rx,ry,now);
        else{
            const auto mapped=transform.map({static_cast<float>(rx),static_cast<float>(ry)});
            if(down){lastX=lround(mapped.x);lastY=lround(mapped.y);}
            if(down&&!pressed){pressed=true;pressedAt=now;downX=lastX;downY=lastY;repeat.begin(repeatDirection(lastX,lastY),now);}
            if(down&&pressed){const int dir=repeat.update(repeatDirection(lastX,lastY),now);if(dir)adjustEdited(dir);}
            if(!down&&pressed){
                const bool captured=repeat.captured;
                if(captured&&!repeat.stepped){const int dir=repeat.update(repeatDirection(lastX,lastY),now);if(dir)adjustEdited(dir);}
                pressed=false;repeat.reset();
                if(!captured&&now-pressedAt>=60&&now-pressedAt<=1500&&abs(lastX-downX)<24&&abs(lastY-downY)<24)touchTap(downX,downY);
            }
        }
    }
    if(calibrating)return;
    if(now-lastStatus>=250||lastStatus==0){
        lastStatus=now;status.clear();heater->writeStatus(status);tank->writeStatus(status);
        temperatures->writeStatus(status);
        if(commandId){
            JsonVariantConst actual=status[commandKind=="power"?"power_command":"settings_command"];
            const String result=actual["id"].as<uint32_t>()==commandId?String(actual["result"]|""):String("superseded");
            if(result!=lastResult){lastResult=result;message=String("Heater command: ")+result;}
        }
        draw();
    }
}
