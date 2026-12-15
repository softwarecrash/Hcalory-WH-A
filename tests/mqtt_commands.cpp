#include "core/MqttCommand.h"
#include <cassert>
int main(){JsonDocument q;
 auto decode=[&](const char *topic,const char *payload,bool retain=false,bool duplicate=false){q.clear();return decodeMqttCommand("heater/test",topic,payload,retain,duplicate,q);};
 assert(!decode("heater/test/control/start","PRESS"));assert(q["action"]=="set_power");assert(q["confirmed"]==true);assert(q["power"]=="on");
 assert(decode("heater/test/control/start","PRESS",true));assert(q.isNull());
 assert(decode("heater/test/control/start","PRESS",false,true));assert(q.isNull());
 assert(decode("heater/test/control/start","on"));
 assert(!decode("heater/test/control/stop","PRESS"));assert(q["power"]=="off");
 assert(!decode("heater/test/control/mode","P3"));assert(q["mode"]=="P3");
 assert(!decode("heater/test/control/power","true"));assert(q["action"]=="set_power");assert(q["power"]=="on");assert(q["confirmed"]==true);
 assert(!decode("heater/test/control/power","false"));assert(q["power"]=="off");
 assert(decode("heater/test/control/power","1"));assert(decode("heater/test/control/power","\"true\""));
 assert(decode("heater/test/control/power","true",true));assert(q.isNull());
 assert(!decode("heater/test/control/time","30"));assert(q["heating_time_minutes"]==30);
 assert(decode("heater/test/control/time","30.5"));assert(decode("heater/test/control/max","hello"));
 assert(!decode("heater/test/control/min","50"));assert(q["min_temperature_c"]==50);
 assert(!decode("heater/test/control/max","70"));assert(q["max_temperature_c"]==70);
 assert(!decode("heater/test/control/p1_max","80"));assert(q["action"]=="set_p1_max");
 assert(decode("other/control/start","PRESS"));assert(decode("heater/test/set","{"));
 assert(!decode("heater/test/set",R"({"action":"set_mode","mode":"P1","request_id":"abc"})"));assert(q["request_id"]=="abc");
 assert(decode("heater/test/set",R"({"action":"set_power","power":"on","confirmed":true})",true));assert(q.isNull());
}
