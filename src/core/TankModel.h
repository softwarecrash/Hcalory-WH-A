#pragma once
#include <cmath>
#include <stdint.h>
#include <stddef.h>
namespace Tank {
inline bool calibrationValid(double empty, double full, double capacity) {
    return std::isfinite(empty) && std::isfinite(full) && std::isfinite(capacity) &&
        empty <= 400 && full >= 2 && empty - full >= 0.5 && capacity >= 0 && capacity <= 10000;
}
inline double levelPercent(double distance, double empty, double full) {
    const double value = 100.0 * (empty - distance) / (empty - full);
    return value < 0 ? 0 : value > 100 ? 100 : value;
}
inline bool distanceValid(double cm) { return std::isfinite(cm) && cm >= 2 && cm <= 400; }
struct Reading {
    double samples[5] = {}, distance = 0;
    size_t count = 0, cursor = 0;
    uint32_t lastValid = 0;
    unsigned failures = 0;
    bool haveReading = false;
    void add(double cm, uint32_t now) {
        samples[cursor] = cm; cursor = (cursor+1)%5; if(count<5)++count;
        double sorted[5];for(size_t i=0;i<count;++i)sorted[i]=samples[i];
        for(size_t i=1;i<count;++i)for(size_t j=i;j>0 && sorted[j]<sorted[j-1];--j){const double t=sorted[j];sorted[j]=sorted[j-1];sorted[j-1]=t;}
        distance = count%2 ? sorted[count/2] : (sorted[count/2-1]+sorted[count/2])/2;
        lastValid=now;failures=0;haveReading=true;
    }
    void fail() { if(++failures>=3){haveReading=false;count=cursor=0;} }
    bool available(uint32_t now) const {return haveReading && now-lastValid<5000;}
};
}
