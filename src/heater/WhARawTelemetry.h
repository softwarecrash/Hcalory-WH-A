#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstdio>
namespace WhA {
constexpr uint8_t observedBytes[]={2,3,11,13,15,17};
inline void bits8(uint8_t value,char (&out)[9]){
    for(int bit=7;bit>=0;--bit)out[7-bit]=(value&(1u<<bit))?'1':'0';out[8]=0;
}
inline void writeRawTelemetry(JsonDocument &doc,const uint8_t *frame,bool fresh){
    JsonObject actuators=doc["actuators"].to<JsonObject>();
    for(const char *name:{"blower","dosing_pump","circulation_pump"}){
        JsonObject a=actuators[name].to<JsonObject>();a["mapping"]="unassigned";a["running"]=nullptr;
        if(name[0]=='b'){a["rpm"]=nullptr;a["percent"]=nullptr;}
        if(name[0]=='d'){a["hz"]=nullptr;a["percent"]=nullptr;}
    }
    JsonObject blower=actuators["blower"];
    JsonObject dosing=actuators["dosing_pump"];
    JsonObject circulation=actuators["circulation_pump"];
    circulation["mapping"]="mapped";
    circulation["source"]="inferred_heater_state";
    blower["mapping"]="mapped";
    dosing["mapping"]="mapped";
    blower["raw"]=nullptr;
    dosing["raw"]=nullptr;
    for(uint8_t position:observedBytes){char key[16];snprintf(key,sizeof key,"raw_byte_%u",position);doc[key]=nullptr;}
    doc["raw_telemetry"]=nullptr;
    if(!fresh||!frame)return;
    blower["raw"]=frame[13];
    dosing["raw"]=frame[11];

    // The circulation pump is assumed to follow the observed startup states.
    switch (frame[3]) {
        case 0xF0: circulation["running"]=false; break;
        case 0xF2:
        case 0xF3: circulation["running"]=true; break;
        default: break;
    }
    JsonObject raw=doc["raw_telemetry"].to<JsonObject>();
    JsonArray bytes=raw["bytes"].to<JsonArray>();for(int i=0;i<20;++i)bytes.add(frame[i]);
    JsonObject fields=raw["observed_fields"].to<JsonObject>();
    for(uint8_t position:observedBytes){
        char key[16],bits[9];snprintf(key,sizeof key,"raw_byte_%u",position);doc[key]=frame[position];
        snprintf(key,sizeof key,"byte_%u",position);JsonObject entry=fields[key].to<JsonObject>();
        bits8(frame[position],bits);entry["value"]=frame[position];entry["bits"]=bits;
    }
    JsonObject words=raw["words"].to<JsonObject>();
    words["byte_13_14_be"]=(uint16_t(frame[13])<<8)|frame[14];
    words["byte_13_14_le"]=(uint16_t(frame[14])<<8)|frame[13];
    words["byte_14_15_be"]=(uint16_t(frame[14])<<8)|frame[15];
    words["byte_14_15_le"]=(uint16_t(frame[15])<<8)|frame[14];
}
}
