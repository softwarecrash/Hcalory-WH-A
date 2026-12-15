#pragma once
#include <ArduinoJson.h>
#include <string>
#include <cstdio>
namespace MqttScalarTopics {
inline void flatten(JsonVariantConst value,const std::string &path,JsonObject out){
    if(value.is<JsonObjectConst>()){
        for(JsonPairConst item:value.as<JsonObjectConst>())
            flatten(item.value(),!path.empty()?path+"/"+item.key().c_str():std::string(item.key().c_str()),out);
    }else if(value.is<JsonArrayConst>()){
        unsigned index=0;
        for(JsonVariantConst item:value.as<JsonArrayConst>()){char number[12];snprintf(number,sizeof(number),"%u",index++);flatten(item,path+"/"+number,out);}
    }else{
        std::string payload;
        if(value.is<const char *>())payload=value.as<std::string>();
        else serializeJson(value,payload);
        if(payload.empty())payload="\"\""; // empty retained payload would delete the topic
        out[path]=payload;
    }
}
inline void queue(JsonVariantConst status,JsonDocument &published,JsonDocument &pending,bool heartbeat){
    JsonDocument current;flatten(status,"",current.to<JsonObject>());
    pending.clear();JsonObject out=pending.to<JsonObject>();
    for(JsonPairConst item:current.as<JsonObjectConst>()){
        const std::string key=item.key().c_str(),payload=item.value().as<std::string>();
        if(heartbeat||published[key].isNull()||published[key].as<std::string>()!=payload)out[key]=payload;
    }
    // Clear old leaf values when an object becomes null or fields disappear.
    for(JsonPairConst item:published.as<JsonObjectConst>())
        if(std::string(item.key().c_str()).find("@availability/")!=0&&current[item.key().c_str()].isNull()&&item.value().as<std::string>()!="null")out[item.key().c_str()]="null";
}
}
