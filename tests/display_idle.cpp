#include "display/DisplayIdle.h"
#include <assert.h>
int main(){
    LocalTouch::DisplayIdle d;d.begin(100);
    d.update(60099,false,false);assert(d.lit);
    d.update(60100,false,false);assert(!d.lit);
    assert(d.update(60120,true,false)&&d.lit);
    assert(d.update(60140,true,false));
    assert(d.update(60160,false,false)); // release must not activate a control
    assert(!d.update(60180,true,false));
    d.update(200000,false,true);assert(d.lit);
    d.update(259999,false,false);assert(d.lit);
    d.update(260000,false,false);assert(!d.lit);
    d.update(260020,false,true);assert(d.lit); // heater starts remotely
    d.begin(0xfffffff0U);d.update(0x20U,false,false);assert(d.lit);
    d.update(uint32_t(0xfffffff0U+60000U),false,false);assert(!d.lit);
    assert(!d.heaterActive(false,0xF2));assert(!d.heaterActive(true,0xF0));
    assert(!d.heaterActive(true,7));assert(!d.heaterActive(true,-1));
    assert(d.heaterActive(true,0xF2));assert(d.heaterActive(true,0xF4));
}
