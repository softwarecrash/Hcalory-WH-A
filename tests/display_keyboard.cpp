#include "display/DisplayKeyboard.h"
#include <cassert>
#include <cstring>
int main(){
    for(int mode=0;mode<3;++mode){
        bool upper=mode==1,symbols=mode==2;
        const char *keys=LocalTouch::wifiKeys(upper,symbols);assert(strlen(keys)==40);
        for(int i=0;i<40;++i)assert(LocalTouch::wifiKey(20+i%10*46,110+i/10*32,upper,symbols)==keys[i]);
    }
    assert(!LocalTouch::wifiKey(0,110,false,false));
    assert(!LocalTouch::wifiKey(55,110,false,false)); // gap between keys
    assert(!LocalTouch::wifiKey(20,232,false,false));
    bool seen[127]={};
    for(int mode=0;mode<3;++mode)for(const char *p=LocalTouch::wifiKeys(mode==1,mode==2);*p;++p)seen[int(*p)]=true;
    for(int c=32;c<=126;++c)assert(seen[c]);
}
