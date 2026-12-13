#pragma once
#include <cstdint>
#include "heater/HeaterLimits.h"
namespace LocalTouch {
struct ButtonRepeat {
    bool captured=false,active=false,stepped=false;
    int direction=0;
    uint32_t started=0,last=0;
    void reset(){captured=active=stepped=false;direction=0;}
    void begin(int dir,uint32_t now){reset();direction=dir;captured=active=dir!=0;started=last=now;}
    int update(int dir,uint32_t now){
        if(!active)return 0;
        if(dir!=direction){active=false;return 0;}
        const uint32_t elapsed=now-started;
        if(!stepped){if(elapsed<60)return 0;stepped=true;last=now;return direction;}
        if(elapsed<400||now-last<100)return 0;
        last=now;return direction;
    }
};
inline int adjustEditorValue(int value,int direction,bool time){
    const int next=value+direction*(time?10:1),low=time?10:WhA::MinTemperatureC,high=time?90:WhA::MaxTemperatureC;
    return next<low?low:next>high?high:next;
}
}
