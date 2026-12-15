#include "core/MqttScalarTopics.h"
#include <cassert>
int main(){
    JsonDocument status,published,pending;
    deserializeJson(status,"{\"supply_voltage_v\":12.4,\"heater_connected\":true,\"mode\":\"P3\",\"fault\":{\"code\":\"E07\"},\"raw\":[1,2],\"missing\":null,\"text\":\"\"}");
    MqttScalarTopics::queue(status.as<JsonVariantConst>(),published,pending,false);
    assert(pending["supply_voltage_v"]=="12.4");assert(pending["heater_connected"]=="true");
    assert(pending["mode"]=="P3");assert(pending["fault/code"]=="E07");
    assert(pending["raw/1"]=="2");assert(pending["missing"]=="null");assert(pending["text"]=="\"\"");
    published.set(pending);
    published["@availability/power"]="online";
    MqttScalarTopics::queue(status.as<JsonVariantConst>(),published,pending,false);assert(pending.size()==0);
    status["fault"]=nullptr;status["supply_voltage_v"]=nullptr;
    MqttScalarTopics::queue(status.as<JsonVariantConst>(),published,pending,false);
    assert(pending["fault/code"]=="null");assert(pending["supply_voltage_v"]=="null");
    assert(pending["mode"].isNull());
    MqttScalarTopics::queue(status.as<JsonVariantConst>(),published,pending,true);assert(pending["mode"]=="P3");
}
