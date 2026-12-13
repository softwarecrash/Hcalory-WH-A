#include "core/HaDiscovery.h"
#include <cassert>
#include <set>
#include <iostream>
int main(){std::set<std::string> ids;JsonDocument doc;
 for(int i=0;i<WhAHA::entityCount;i++){
  const auto &e=WhAHA::entities[i];WhAHA::build(i,"wha_1234","Test heater","heater/test","heater/test/availability","test",doc);
  assert(ids.insert(doc["unique_id"].as<std::string>()).second);
  assert(doc["availability"].size()==2);assert(doc["availability_mode"]=="all");
  assert(doc["device"]["identifiers"][0]=="wha_1234");
  if(e.command){assert(doc["retain"]==false);assert(doc["qos"]==0);assert(doc["command_topic"].as<std::string>()==std::string("heater/test/control/")+e.command);}
  if(std::string(e.component)=="number"){assert(doc["optimistic"]==false);assert(doc["step"]==e.step);}
  if(std::string(e.component)=="number"&&std::string(e.key)!="time"){assert(doc["min"]==30);assert(doc["max"]==85);}
  if(std::string(e.component)=="select")assert(doc["options"].size()==3);
  if(std::string(e.key).find("raw_byte_")==0){assert(doc["entity_category"]=="diagnostic");assert(doc["device_class"].isNull());assert(e.command==nullptr);}
  std::cout<<e.component<<" "<<e.key<<" ";serializeJson(doc,std::cout);std::cout<<"\n";
 }
 assert(ids.size()==22);
}
