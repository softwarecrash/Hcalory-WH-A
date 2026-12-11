#pragma once
#include <cstdint>
namespace ExternalTemperature {
inline uint8_t crc8(const uint8_t *bytes,int count){
    uint8_t crc=0;
    while(count--){uint8_t b=*bytes++;for(int i=0;i<8;++i){const bool mix=(crc^b)&1;crc>>=1;if(mix)crc^=0x8c;b>>=1;}}
    return crc;
}
inline bool decode(const uint8_t bytes[9],float &c){
    if(crc8(bytes,8)!=bytes[8]||(bytes[4]&0x9f)!=0x1f)return false;
    int16_t raw=static_cast<int16_t>((uint16_t(bytes[1])<<8)|bytes[0]);
    const int resolution=(bytes[4]>>5)&3;raw&=~((1<<(3-resolution))-1);
    c=raw/16.0f;return c>=-55&&c<=125;
}
}
