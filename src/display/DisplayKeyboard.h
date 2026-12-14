#pragma once
#include <stddef.h>
namespace LocalTouch {
inline const char *wifiKeys(bool upper,bool symbols){
    return symbols?"1234567890!\"#$%&'()*+,/:;<=>?[\\]^{|}~`  ":
        upper?"1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM._@":
              "1234567890qwertyuiopasdfghjkl-zxcvbnm._@";
}
inline char wifiKey(int x,int y,bool upper,bool symbols){
    if(x<12||x>=468||y<104||y>=232)return 0;
    const int col=(x-12)/46,row=(y-104)/32;
    if(col>9||(x-12)%46>=42||(y-104)%32>=28)return 0;
    const char *keys=wifiKeys(upper,symbols);
    const size_t index=row*10+col;
    for(size_t i=0;i<=index;++i)if(!keys[i])return 0;
    return keys[index];
}
}
