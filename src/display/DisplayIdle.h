#pragma once
#include <stdint.h>

namespace LocalTouch {
struct DisplayIdle {
    uint32_t lastActivity=0;
    bool lit=true, wakingTouch=false;
    void begin(uint32_t now){lastActivity=now;lit=true;wakingTouch=false;}
    // Unknown connected operating states stay visible, including startup/afterrun.
    static bool heaterActive(bool connected,int state){
        return connected && state>=0 && state!=0xF0 && !(state>=1&&state<=9);
    }
    bool update(uint32_t now,bool down,bool active){
        const bool waking=down&&!lit;
        if(waking)wakingTouch=true;
        if(down||active)lastActivity=now;
        lit=down||active||uint32_t(now-lastActivity)<60000U;
        const bool consume=wakingTouch;
        if(!down)wakingTouch=false;
        return consume;
    }
};
}
