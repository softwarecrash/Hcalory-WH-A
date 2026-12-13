#include "display/ButtonRepeat.h"
#include <cassert>
int main(){
    LocalTouch::ButtonRepeat r;r.begin(1,1000);
    assert(!r.update(1,1059));assert(r.update(1,1060)==1);
    assert(!r.update(1,1399));assert(r.update(1,1400)==1);
    assert(!r.update(1,1499));assert(r.update(1,1500)==1);
    assert(r.captured&&r.stepped);r.reset();assert(!r.update(1,1600));
    r.begin(-1,2000);assert(r.update(-1,2060)==-1);
    assert(!r.update(0,2400));assert(!r.update(-1,2500));assert(r.captured);
    r.begin(0,3000);assert(!r.captured&&!r.update(1,4000));
    r.begin(1,0xfffffff0u);assert(r.update(1,0x2cu)==1);
    assert(LocalTouch::adjustEditorValue(85,1,false)==85);
    assert(LocalTouch::adjustEditorValue(30,-1,false)==30);
    assert(LocalTouch::adjustEditorValue(84,1,false)==85);
    assert(LocalTouch::adjustEditorValue(31,-1,false)==30);
    assert(LocalTouch::adjustEditorValue(40,1,true)==50);
    assert(LocalTouch::adjustEditorValue(10,-1,true)==10);
    assert(LocalTouch::adjustEditorValue(90,1,true)==90);
}
