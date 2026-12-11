#include "core/TemperatureDecode.h"
#include <cassert>
#include <cmath>
#include <cstring>
int main(){
    uint8_t measured[]={0x91,0x01,0x4b,0x46,0x7f,0xff,0x0c,0x10,0x70};float c=0;
    assert(ExternalTemperature::decode(measured,c));assert(std::abs(c-25.0625f)<0.0001f);
    measured[0]^=1;assert(!ExternalTemperature::decode(measured,c));measured[0]^=1;
    uint8_t absent[9];memset(absent,255,9);assert(!ExternalTemperature::decode(absent,c));
    memset(absent,0,9);assert(!ExternalTemperature::decode(absent,c));
    measured[4]=0x1f;measured[8]=ExternalTemperature::crc8(measured,8);
    assert(ExternalTemperature::decode(measured,c));assert(c==25.0f);
    measured[0]=0x5e;measured[1]=0xff;measured[4]=0x7f;measured[8]=ExternalTemperature::crc8(measured,8);
    assert(ExternalTemperature::decode(measured,c));assert(c==-10.125f);
    measured[0]=0x20;measured[1]=0x08;measured[8]=ExternalTemperature::crc8(measured,8);
    assert(!ExternalTemperature::decode(measured,c));
}
