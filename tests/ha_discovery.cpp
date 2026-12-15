#include "core/HaDiscovery.h"
#include <cassert>
#include <set>
int main(){
 JsonDocument doc,raw;std::set<std::string> ids;
 assert(WhAHA::entityCount==14);
 for(int i=0;i<WhAHA::entityCount;++i){
  const auto &e=WhAHA::entities[i];
  for(bool json:{false,true}){
   WhAHA::build(i,"wha_1234","Test","heater/test","heater/test/availability","test",doc,json);
   assert(doc["availability"].size()==2);
   assert(doc["availability"][1]["topic"].as<std::string>()==std::string("heater/test/availability/")+e.key);
   assert(doc["state_topic"].as<std::string>()==std::string("heater/test/status")+(json?"":std::string("/")+e.field));
   if(e.command){assert(doc["retain"]==false);assert(doc["command_topic"].as<std::string>()==std::string("heater/test/control/")+e.command);}
   if(std::string(e.component)=="number"){assert(doc["min"]==(std::string(e.key)=="time"?10:30));assert(doc["max"]==(std::string(e.key)=="time"?90:85));}
   if(std::string(e.key)=="power"){assert(doc["payload_on"]=="true");assert(doc["payload_off"]=="false");assert(doc["optimistic"]==false);}
  }
  assert(ids.insert(doc["unique_id"].as<std::string>()).second);
  raw.clear();raw["heater_connected"]=true;raw["state_raw"]=0xF0;raw["can_stop"]=true;raw["can_settings"]=true;raw["mode"]="P1";
  if(std::string(e.key)=="power"){assert(WhAHA::available(i,raw));raw["heater_connected"]=false;assert(!WhAHA::available(i,raw));}
  if(std::string(e.key)=="maximum")assert(WhAHA::available(i,raw));
  if(std::string(e.key)=="minimum")assert(!WhAHA::available(i,raw));
  if(std::string(e.key)=="time"){assert(WhAHA::available(i,raw));raw["mode"]="P3";assert(!WhAHA::available(i,raw));}
  if(std::string(e.key)=="tank_level"){raw["heater_connected"]=false;raw["tank_available"]=true;raw["tank_level_percent"]=50;assert(WhAHA::available(i,raw));}
 }
}
