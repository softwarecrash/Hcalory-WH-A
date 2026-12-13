#pragma once
#include <cstdint>
#include <cstdio>

namespace LocalTouch {
struct PrimingView {
    bool locked=false;
    uint32_t awaitingId=0;
    void start(uint32_t id){locked=true;awaitingId=id;}
    void update(bool active,bool owns,bool possible,bool knownOff,uint32_t id){
        if(active||owns||possible)locked=true;
        else if(knownOff&&(!awaitingId||static_cast<int32_t>(id-awaitingId)>=0)){
            locked=false;awaitingId=0;
        }
    }
};
inline void primingCountdown(char *text,size_t size,uint32_t seconds){
    snprintf(text,size,"%lu:%02lu",static_cast<unsigned long>(seconds/60),static_cast<unsigned long>(seconds%60));
}
}
