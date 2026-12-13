#include "heater/HeaterCommands.h"
#include <cassert>
struct Heater {
    int calls=0,mode=-1,first=-1,second=-1;bool on=false,connected=true;const char *active="P2";const char *error=nullptr;
    void writeStatus(JsonDocument &s){s["heater_connected"]=connected;s["mode"]=active;s["heating_time_minutes"]=40;s["p1_max_temperature_c"]=80;s["min_temperature_c"]=50;s["max_temperature_c"]=70;}
    const char*requestPower(bool value,uint32_t&id){++calls;on=value;id=9;return error;}
    const char*requestPriming(bool value,uint32_t&id){++calls;on=value;id=11;return error;}
    const char*requestSettings(int p,int a,int b,uint32_t&id){++calls;mode=p;first=a;second=b;id=10;return error;}
};
int main(){Heater h;JsonDocument q,r;
 auto run=[&](const char*s){q.clear();r.clear();assert(!deserializeJson(q,s));return executeHeaterCommand(h,q.as<JsonVariantConst>(),r);};
 assert(run(R"({"action":"set_mode","mode":"P1"})")==202);assert(h.mode==0&&h.first==40&&h.second==80);
 assert(run(R"({"action":"set_mode","mode":"P3"})")==202);assert(h.mode==2&&h.first==70&&h.second==50);
 assert(run(R"({"action":"set_min_temperature","min_temperature_c":60})")==202);assert(h.mode==1&&h.first==70&&h.second==60);
 int n=h.calls;assert(run(R"({"action":"set_min_temperature","min_temperature_c":80})")==400);assert(h.calls==n);
 assert(run(R"({"action":"set_settings","mode":"P1","heating_time_minutes":30,"max_temperature_c":75})")==202);assert(h.first==30&&h.second==75);
 n=h.calls;assert(run(R"({"action":"set_settings","mode":"P1","heating_time_minutes":30.5,"max_temperature_c":75})")==400);assert(h.calls==n);
 assert(run(R"({"action":"set_power","power":"on"})")==400);assert(h.calls==n);
 assert(run(R"({"action":"set_power","power":"on","confirmed":true})")==202);assert(h.on);
 assert(run(R"({"action":"set_power","power":"off"})")==202);assert(!h.on);
 h.connected=false;n=h.calls;assert(run(R"({"action":"set_mode","mode":"P1"})")==409);assert(h.calls==n);
 h.connected=true;h.active="P1";assert(run(R"({"action":"set_heating_time","heating_time_minutes":20})")==202);assert(h.first==20&&h.second==80);
 assert(run(R"({"action":"set_p1_max","max_temperature_c":70})")==202);assert(h.first==40&&h.second==70);
 h.error="Display active";assert(run(R"({"action":"set_mode","mode":"P2"})")==409);assert(r["accepted"]==false);
 h.error=nullptr;
 for(const char *request:{R"({"action":"set_p1_max","max_temperature_c":29})",R"({"action":"set_p1_max","max_temperature_c":86})",R"({"action":"set_settings","mode":"P2","max_temperature_c":85,"min_temperature_c":29})",R"({"action":"set_settings","mode":"P3","max_temperature_c":86,"min_temperature_c":30})"}){
  n=h.calls;assert(run(request)==400);assert(h.calls==n);
 }
 assert(run(R"({"action":"set_settings","mode":"P1","heating_time_minutes":90,"max_temperature_c":30})")==202);
 assert(run(R"({"action":"set_settings","mode":"P3","max_temperature_c":85,"min_temperature_c":30})")==202);
 assert(run(R"({"action":"set_priming","power":"on"})")==202);assert(h.on&&r["kind"]=="priming"&&r["id"]==11);
 assert(run(R"({"action":"set_priming","power":"off"})")==202);assert(!h.on);
 n=h.calls;assert(run(R"({"action":"set_priming","power":"toggle"})")==400);assert(h.calls==n);
 assert(run(R"({"action":"set_priming"})")==400);assert(h.calls==n);
 h.error="Original display active";assert(run(R"({"action":"set_priming","power":"on"})")==409);assert(r["accepted"]==false);
}
