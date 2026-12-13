#include "heater/WhAProtocol.h"
#include <cassert>
#include <cstring>
int main() {
    const uint8_t expected[][20] = {
        {0xFA,0xB0,0,0,0x14,0x46,5,0,0,0,0,0,0,0,0,0,0,0,0xE7,0xFB},
        {0xFA,0xB0,0,1,0x46,0x32,5,0,0,0,0,0,0,0,0,0,0,0,0xC0,0xFB},
        {0xFA,0xB0,0,2,0x46,0x32,5,0,0,0,0,0,0,0,0,0,0,0,0xC3,0xFB}};
    for(int mode=0;mode<3;++mode) {
        uint8_t f[20];WhA::settingsRequest(f,mode,mode?70:20,mode?50:70);
        assert(!memcmp(f,expected[mode],20));assert(WhA::valid(f));
        WhA::SettingsCommand c;assert(c.queueSettings(mode,mode?70:20,mode?50:70,100));
        assert(!c.queueSettings(mode,20,20,101));c.sent(110,true);
        uint8_t reply[20]={0xEA,0xB0,0,0xF0};reply[4]=mode;
        reply[8]=20;reply[16]=70;reply[9]=70;reply[10]=49;
        if(mode) {c.observe(reply,200);assert(c.stage==WhA::PowerCommand::Sent);reply[10]=50;}
        reply[4]=(mode+1)%3;c.observe(reply,210);assert(c.stage==WhA::PowerCommand::Sent);
        reply[4]=mode;c.observe(reply,220);assert(c.stage==WhA::PowerCommand::Confirmed);
    }
    assert(!WhA::validSettings(-1,20,70));assert(!WhA::validSettings(3,70,50));
    assert(!WhA::validSettings(0,15,70));assert(!WhA::validSettings(0,100,70));
    assert(!WhA::validSettings(1,70,80));assert(!WhA::validSettings(2,101,50));
    assert(!WhA::validSettings(2,70,-1));
    assert(WhA::validSettings(0,10,30));assert(WhA::validSettings(0,90,85));
    assert(!WhA::validSettings(0,40,29));assert(!WhA::validSettings(0,40,86));
    for(int program=1;program<=2;++program){
        assert(WhA::validSettings(program,30,30));assert(WhA::validSettings(program,85,85));
        assert(WhA::validSettings(program,85,30));
        assert(!WhA::validSettings(program,85,29));assert(!WhA::validSettings(program,86,30));
        assert(!WhA::validSettings(program,29,30));assert(!WhA::validSettings(program,85,86));
    }
    WhA::SettingsCommand c;assert(c.queueSettings(2,70,50,100));c.expire(3100);
    assert(c.stage==WhA::PowerCommand::Expired);
    assert(c.queueSettings(2,70,50,3200));c.sent(3300,true);c.expire(4000);
    assert(c.stage==WhA::PowerCommand::Unconfirmed);
    uint8_t reply[20]={0xEA,0xB0,0,0xF0,2};reply[9]=70;reply[10]=50;
    c.observe(reply,4001);assert(c.stage==WhA::PowerCommand::Unconfirmed);
    assert(c.queueSettings(2,70,50,4100));c.sent(4200,true);reply[1]=0xC0;c.observe(reply,4300);
    assert(c.stage==WhA::PowerCommand::Confirmed);
}
