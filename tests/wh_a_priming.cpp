#include "heater/WhAPriming.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
int main(){
    uint8_t frame[20];
    for(bool on:{false,true}){
        WhA::primingRequest(frame,on);assert(WhA::valid(frame));
        assert(frame[0]==0xFA&&frame[19]==0xFB&&frame[1]==(on?0xD1:0xD0));
        assert(frame[18]==frame[1]);for(int i=2;i<18;++i)assert(frame[i]==0);
    }
    uint8_t onReply[20]={0xEA,0xD1,0,0xF4},offReply[20]={0xEA,0xD0,0,0xF0};
    WhA::PrimingCommand p;assert(!p.busy()&&p.due(5000)==-1);
    assert(p.queue(true,1000));assert(p.remainingSeconds(1000)==120);assert(p.due(1000)==0xD1);
    assert(!p.queue(true,1001));p.sent(1000,true,true);
    p.observe(offReply,1100);assert(p.stage==WhA::PrimingCommand::WaitingOn);
    p.observe(onReply,1233);assert(p.stage==WhA::PrimingCommand::Active);
    assert(p.due(1999)==-1&&p.due(2000)==0xD1);
    p.sent(2000,true,true);p.observe(onReply,2233);assert(p.remainingSeconds(3000)==118);
    assert(p.queue(false,2300));const auto id=p.id;
    assert(p.due(2300)==0xD0);p.sent(2300,false,true);
    assert(p.queue(false,2500)&&p.id==id&&p.stopAt==2300);
    p.tick(3000,true);assert(p.due(3000)==-1&&p.due(3300)==0xD0);
    p.sent(3300,false,true);p.observe(onReply,3400);assert(p.stopping());
    p.observe(offReply,3533);assert(!p.busy()&&p.stage==WhA::PrimingCommand::Stopped);
    assert(p.due(9000)==-1); // No D1 resumed after OFF.

    WhA::PrimingCommand missing;missing.queue(true,0);missing.sent(0,true,true);
    missing.tick(700,true);assert(missing.stopping()&&missing.due(700)==0xD0);
    missing.sent(700,false,true);missing.tick(5700,true);
    assert(missing.stage==WhA::PrimingCommand::Failed&&missing.due(6000)==-1);
    assert(!strcmp(missing.reason,"stop_unconfirmed"));
    assert(missing.possibleActive&&!missing.queue(true,6000));
    assert(missing.queue(false,6000));missing.sent(6000,false,true);missing.observe(offReply,6233);
    assert(!missing.possibleActive&&missing.queue(true,6300));

    WhA::PrimingCommand limit;limit.queue(true,100);limit.sent(100,true,true);limit.observe(onReply,333);
    limit.tick(120100,true);assert(limit.stopping()&&limit.due(120100)==0xD0);
    assert(!strcmp(limit.reason,"time_limit"));
    WhA::PrimingCommand lost;lost.queue(true,100);lost.tick(101,false);
    assert(!lost.busy()&&lost.due(5000)==-1&&!strcmp(lost.reason,"bus_control_lost"));
    lost.tick(9000,true);assert(lost.due(9000)==-1);
    WhA::PrimingCommand write;write.queue(true,0);write.sent(10,true,false);
    assert(write.stopping()&&write.due(10)==0xD0);
    WhA::PrimingCommand late;late.queue(true,100);late.sent(100,true,true);late.observe(onReply,333);late.tick(2600,true);
    assert(late.stopping()&&!strcmp(late.reason,"priming_refresh_delayed"));
    WhA::PrimingCommand wrap;wrap.queue(true,0xffffff00u);wrap.sent(0xffffff00u,true,true);wrap.observe(onReply,0xffffff10u);
    assert(wrap.due(0x2e8u)==0xD1); // millis rollover, exactly 1000 ms.
    WhA::PrimingCommand reboot;assert(!reboot.busy()&&reboot.due(123456)==-1);
}
