#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>
namespace MqttRaw {
struct Frames {
    static constexpr size_t Capacity=16,Size=20;
    uint8_t frames[Capacity][Size]={};
    size_t head=0,count=0;
    uint32_t dropped=0;
    void clear(){head=count=0;}
    void push(const uint8_t *frame){
        if(count==Capacity){head=(head+1)%Capacity;--count;++dropped;}
        memcpy(frames[(head+count)%Capacity],frame,Size);++count;
    }
    const uint8_t *peek()const{return count?frames[head]:nullptr;}
    void pop(){if(count){head=(head+1)%Capacity;--count;}}
};
inline void hex(const uint8_t *frame,char out[60]){
    static const char digits[]="0123456789ABCDEF";
    for(size_t i=0;i<20;++i){out[i*3]=digits[frame[i]>>4];out[i*3+1]=digits[frame[i]&15];out[i*3+2]=i==19?'\0':' ';}
}
}
