#include "TemperatureSensors.h"
#include "TemperatureDecode.h"
#include <cstdlib>
#include <cmath>
namespace {
bool romBytes(const String &text,uint8_t *rom){
    if(text.length()!=16)return false;
    for(int i=0;i<8;++i){char pair[3]={text[i*2],text[i*2+1],0};char *end=nullptr;const long n=strtol(pair,&end,16);if(*end)return false;rom[i]=n;}
    return rom[0]==0x28&&OneWire::crc8(rom,7)==rom[7];
}
}
void TemperatureSensors::begin(int pin,const String &flow,const String &returnRom){
    busPin=pin;enabled=pin>=0;if(enabled)bus.begin(pin);assignments(flow,returnRom);lastScan=millis()-10000;lastCycle=millis()-2000;
}
void TemperatureSensors::assignments(const String &flow,const String &returnRom){
    uint8_t rom[2][8]={};bool selected[2]={romBytes(flow,rom[0]),romBytes(returnRom,rom[1])};
    portENTER_CRITICAL(&mux);memcpy(state.assigned,rom,sizeof rom);memcpy(state.selected,selected,sizeof selected);state.valid[0]=state.valid[1]=false;++state.generation;portEXIT_CRITICAL(&mux);
}
void TemperatureSensors::requestScan() {
    portENTER_CRITICAL(&mux);
    if (!scanRunning) scanRequested = true;
    portEXIT_CRITICAL(&mux);
}

void TemperatureSensors::loop(){
    if(!enabled)return;const uint32_t now=millis();
    portENTER_CRITICAL(&mux);
    const bool runScan = !converting && (scanRequested || now-lastScan>=10000);
    if (runScan) {
        scanRequested = false;
        scanRunning = true;
    }
    portEXIT_CRITICAL(&mux);
    if(runScan){
        const bool present = bus.reset();
        uint8_t found[8][8]={},rom[8];int count=0;bus.reset_search();
        while(present&&count<8&&bus.search(rom))if(rom[0]==0x28&&OneWire::crc8(rom,7)==rom[7])memcpy(found[count++],rom,8);
        portENTER_CRITICAL(&mux);memcpy(state.rom,found,sizeof found);state.count=count;busPresent=present;scanRunning=false;portEXIT_CRITICAL(&mux);lastScan=now;
    }
    Snapshot s;portENTER_CRITICAL(&mux);s=state;portEXIT_CRITICAL(&mux);
    if(converting){
        if(now-convertedAt<800)return;
        bool valid[2]={};float c[2]={};
        for(int i=0;i<2;++i)if(s.selected[i]&&bus.reset()){
            bus.select(s.assigned[i]);bus.write(0xBE);uint8_t bytes[9];for(auto &b:bytes)b=bus.read();
            valid[i]=ExternalTemperature::decode(bytes,c[i]);
        }
        portENTER_CRITICAL(&mux);if(state.generation==cycleGeneration){memcpy(state.valid,valid,sizeof valid);memcpy(state.c,c,sizeof c);}portEXIT_CRITICAL(&mux);
        converting=false;lastCycle=now;return;
    }
    if(now-lastCycle<1200)return;
    if(!s.selected[0]&&!s.selected[1]){lastCycle=now;return;}
    if(!bus.reset()){portENTER_CRITICAL(&mux);state.valid[0]=state.valid[1]=false;portEXIT_CRITICAL(&mux);lastCycle=now;return;}
    bus.skip();bus.write(0x44,0);convertedAt=now;cycleGeneration=s.generation;converting=true;
}
void TemperatureSensors::writeStatus(JsonDocument &doc){
    Snapshot s;portENTER_CRITICAL(&mux);s=state;portEXIT_CRITICAL(&mux);
    const char *names[]={"flow_temperature_c","return_temperature_c"};
    for(int i=0;i<2;++i){doc[names[i]]=nullptr;if(s.valid[i])doc[names[i]]=std::round(static_cast<double>(s.c[i])*10.0)/10.0;}
}
void TemperatureSensors::writeDetected(JsonDocument &doc){
    Snapshot s;
    portENTER_CRITICAL(&mux);
    s=state;
    const bool pending = scanRequested || scanRunning;
    const bool present = busPresent;
    portEXIT_CRITICAL(&mux);
    doc["gpio"] = busPin;
    doc["scanning"] = enabled && pending;
    doc["bus_present"] = present;
    JsonArray list=doc["sensors"].to<JsonArray>();
    for(int n=0;n<s.count;++n){char rom[17];for(int i=0;i<8;++i)snprintf(rom+i*2,3,"%02X",s.rom[n][i]);list.add(String(rom));}
}
