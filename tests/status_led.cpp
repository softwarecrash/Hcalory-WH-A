#include "display/StatusLed.h"
#include <assert.h>
int main(){
    using LocalTouch::statusLed;
    assert(statusLed(false,true,7,false,true,false,0)==0);
    assert(statusLed(true,true,7,false,true,false,0)==4);
    assert(statusLed(true,false,-1,true,true,true,0)==4);
    assert(statusLed(true,false,-1,true,true,true,500)==0);
    assert(statusLed(true,true,0xF0,false,true,false,0)==1);
    assert(statusLed(true,true,0xF0,true,true,false,0)==6);
    assert(statusLed(true,true,0xF0,true,false,false,0)==2);
    assert(statusLed(true,true,0xF0,true,true,true,0)==2);
    assert(statusLed(true,true,0xF2,true,true,true,0)==5);
    assert(statusLed(true,true,0xF4,true,true,true,0)==5);
    assert(statusLed(false,false,-1,false,true,false,0)==0);
}
