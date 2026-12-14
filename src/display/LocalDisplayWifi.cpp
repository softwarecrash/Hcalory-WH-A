#include "LocalDisplay.h"
#include "WifiScan.h"
#include "DisplayKeyboard.h"
#include <WiFi.h>
using LocalTouch::Rect;
void LocalDisplay::startWifiScan(){
    if(primingLocked())return;
    wifiPassword="";wifiJoining=false;wifiOffset=0;wifiNetworks.clear();wifiScanJson="";
    network->setWifiEnabled(true);network->holdDisplayScan(true);displayWifiScanStart();wifiScanning=true;wifiScanStarted=millis();
    message="Scanning...";changePage(WifiList);
}
void LocalDisplay::drawWifi(){
    label(0,12,2,456,28,page==WifiList?"Wi-Fi networks":"Wi-Fi password");
    if(page==WifiList){
        if(wifiScanning){
            const String result=displayWifiScanResults();
            if(!result.isEmpty()){
                wifiScanning=false;network->holdDisplayScan(false);wifiScanJson=result;deserializeJson(wifiNetworks,result);
                message=wifiNetworks["networks"].size()?"Select your network":"No networks found; scan again";
            }else if(millis()-wifiScanStarted>15000){wifiScanning=false;network->holdDisplayScan(false);message="Scan failed; try again";}
        }
        label(1,12,36,456,26,message,1);
        auto networks=wifiNetworks["networks"].as<JsonArray>();
        for(int i=0;i<4;++i){
            auto n=networks[wifiOffset+i];const String ssid=n["ssid"]|"";
            button(2+i,Rect{12,68+i*40,456,32},ssid.isEmpty()?"--":ssid+"  "+String(n["rssi"].as<int>())+" dBm"+((n["enc"]|false)?" [locked]":" [open]"),!ssid.isEmpty()&&!wifiScanning);
        }
        button(6,Rect{12,232,140,32},"Previous",wifiOffset>0);
        button(7,Rect{170,232,140,32},"Scan",!wifiScanning);
        button(8,Rect{328,232,140,32},"Next",wifiOffset+4<int(networks.size()));
    }else{
        if(wifiJoining){
            message=network->displayConnectionResult();
            if(message!="Connecting..."){wifiJoining=false;wifiPassword="";}
        }
        label(1,12,36,456,28,message.isEmpty()?wifiSsid:message,1);
        String shown=wifiPassword;
        if(!wifiShow){shown="";for(unsigned i=0;i<wifiPassword.length();++i)shown+='*';}
        while(shown.length()>36)shown.remove(0,1);
        label(2,12,68,456,30,wifiJoining?message:shown+"|",1);
        const String keyLayout=String(LocalTouch::wifiKeys(wifiUpper,wifiSymbols))+(wifiJoining?"-":"+");
        if(slots[26]!=keyLayout){
            slots[26]=keyLayout;const char *keys=LocalTouch::wifiKeys(wifiUpper,wifiSymbols);
            for(int i=0;i<40;++i){
                const int x=12+(i%10)*46,y=104+(i/10)*32;
                lcd.fillRoundRect(x,y,42,28,5,0x1947);lcd.drawRoundRect(x,y,42,28,5,0x95D8);
                selectFont(2);lcd.setTextColor(wifiJoining?0x95D8:0xE75E,0x1947);
                const String k=String(keys[i]);lcd.setCursor(x+(42-lcd.textWidth(k))/2,y+(28-lcd.fontHeight())/2);lcd.print(k);
            }
        }
        const char *names[]={"Shift","#+=",wifiShow?"Hide":"Show","Del","Space","Connect"};
        for(int i=0;i<6;++i)button(10+i,Rect{12+i*76,236,72,32},names[i],!wifiJoining);
    }
    button(20,Rect{12,280,456,32},"Back");
}
void LocalDisplay::wifiTap(int x,int y){
    if(primingLocked())return;
    if(Rect{12,280,456,32}.contains(x,y)){wifiPassword="";message="";changePage(page==WifiList?Home:WifiList);return;}
    if(page==WifiList){
        const int count=wifiNetworks["networks"].size();
        if(Rect{170,232,140,32}.contains(x,y)&&!wifiScanning){startWifiScan();return;}
        if(Rect{12,232,140,32}.contains(x,y)&&wifiOffset>0)wifiOffset-=4;
        if(Rect{328,232,140,32}.contains(x,y)&&wifiOffset+4<count)wifiOffset+=4;
        for(int i=0;i<4&&!wifiScanning;++i)if(Rect{12,68+i*40,456,32}.contains(x,y)&&wifiOffset+i<count){
            auto n=wifiNetworks["networks"][wifiOffset+i];wifiSsid=n["ssid"]|"";
            if(wifiSsid.isEmpty())return;
            wifiPassword="";wifiUpper=false;wifiSymbols=false;wifiShow=true;wifiJoining=false;
            message=(n["enc"]|false)?"Enter password (8-63 characters)":"Open network: press Connect";
            changePage(WifiPassword);return;
        }
        return;
    }
    if(wifiJoining)return;
    const char key=LocalTouch::wifiKey(x,y,wifiUpper,wifiSymbols);
    if(key&&wifiPassword.length()<63){wifiPassword+=key;message="";return;}
    for(int i=0;i<6;++i)if(Rect{12+i*76,236,72,32}.contains(x,y)){
        if(i==0)wifiUpper=!wifiUpper;
        if(i==1)wifiSymbols=!wifiSymbols;
        if(i==2)wifiShow=!wifiShow;
        if(i==3&&wifiPassword.length())wifiPassword.remove(wifiPassword.length()-1);
        if(i==4&&wifiPassword.length()<63)wifiPassword+=' ';
        if(i==5){
            wifiJoining=network->connectFromDisplay(wifiSsid,wifiPassword);
            message=wifiJoining?"Connecting...":"Password must be 8-63 characters (or empty for open Wi-Fi)";
            if(wifiJoining)wifiPassword="";
        }
        return;
    }
}
