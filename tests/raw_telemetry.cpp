#include "heater/WhARawTelemetry.h"
#include <cassert>
#include <string>
int main(){
    const uint8_t frame[]={0xea,0xc0,0,0xf0,2,0x26,0x0c,0x4b,0x28,0x46,0x32,0,0x4b,0,7,5,0x50,0,0x16,0xeb};
    JsonDocument doc;WhA::writeRawTelemetry(doc,frame,true);
    assert(doc["raw_telemetry"]["bytes"].size()==20);
    assert(doc["raw_telemetry"]["bytes"][0]==0xea&&doc["raw_telemetry"]["bytes"][19]==0xeb);
    assert(doc["raw_byte_15"]==5&&doc["raw_byte_3"]==240);
    assert(!doc["raw_byte_2"].isNull()&&doc["raw_byte_2"]==0);
    assert(doc["raw_telemetry"]["observed_fields"]["byte_15"]["bits"]=="00000101");
    assert(doc["raw_telemetry"]["observed_fields"]["byte_3"]["bits"]=="11110000");
    assert(doc["raw_telemetry"]["words"]["byte_14_15_be"]==1797);
    assert(doc["raw_telemetry"]["words"]["byte_14_15_le"]==1287);
    assert(doc["raw_telemetry"]["words"]["byte_13_14_be"]==7);
    assert(doc["raw_telemetry"]["words"]["byte_13_14_le"]==1792);
    for(const char *name:{"blower","dosing_pump","circulation_pump"}){
        assert(doc["actuators"][name]["mapping"]=="unassigned");assert(doc["actuators"][name]["running"].isNull());
    }
    assert(doc["actuators"]["blower"]["percent"].isNull());
    assert(doc["actuators"]["dosing_pump"]["hz"].isNull());
    WhA::writeRawTelemetry(doc,frame,false);
    assert(doc["raw_telemetry"].isNull());for(auto pos:WhA::observedBytes){char key[16];snprintf(key,sizeof key,"raw_byte_%u",pos);assert(doc[key].isNull());}
    WhA::writeRawTelemetry(doc,nullptr,true);assert(doc["raw_telemetry"].isNull());
}
