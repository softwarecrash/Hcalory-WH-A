#include "core/TankModel.h"
#include <cassert>
#include <limits>
#include <cmath>
int main(){using namespace Tank;
 assert(calibrationValid(40,5,20));assert(!calibrationValid(5,40,20));assert(!calibrationValid(5,5,20));
 assert(!calibrationValid(5.2,5,20));assert(!calibrationValid(40,1,20));assert(!calibrationValid(401,5,20));
 assert(!calibrationValid(40,5,-1));assert(!calibrationValid(std::numeric_limits<double>::quiet_NaN(),5,20));
 assert(levelPercent(40,40,5)==0);assert(levelPercent(5,40,5)==100);assert(levelPercent(22.5,40,5)==50);
 assert(levelPercent(60,40,5)==0);assert(levelPercent(2,40,5)==100);
 assert(distanceValid(2)&&distanceValid(400));assert(!distanceValid(0)&&!distanceValid(401));
 Reading r;assert(!r.available(0));r.add(20,100);assert(r.available(100)&&r.distance==20);
 r.add(20,1100);r.add(200,2100);r.add(20,3100);r.add(20,4100);assert(r.distance==20);
 r.fail();r.fail();assert(r.available(4200));r.fail();assert(!r.available(4300));
 r.add(30,5000);assert(r.distance==30);assert(!r.available(10000));
 r.add(30,0xFFFFFF00u);assert(r.available(0x00000100u));
}
