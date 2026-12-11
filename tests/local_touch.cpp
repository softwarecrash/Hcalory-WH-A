#include "display/TouchModel.h"
#include <cassert>
using namespace LocalTouch;
int main(){Point raw[3]={{200,300},{3800,300},{200,3700}},screen[3]={{24,60},{456,60},{24,280}};Transform t;
 assert(t.fit(raw,screen));for(int i=0;i<3;i++){auto p=t.map(raw[i]);assert(std::abs(p.x-screen[i].x)<0.1&&std::abs(p.y-screen[i].y)<0.1);}
 auto middle=t.map({2000,2000});assert(std::abs(middle.x-240)<0.1&&std::abs(middle.y-170)<0.1);
 Point swapped[3]={{300,3800},{300,200},{3700,3800}};assert(t.fit(swapped,screen));
 for(int i=0;i<3;i++){auto p=t.map(swapped[i]);assert(std::abs(p.x-screen[i].x)<0.1&&std::abs(p.y-screen[i].y)<0.1);}
 Point invalid[3]={{100,100},{100,100},{100,100}};assert(!t.fit(invalid,screen));
 assert((Rect{10,20,30,40}.contains(10,20)));assert(!(Rect{10,20,30,40}.contains(40,20)));
}
