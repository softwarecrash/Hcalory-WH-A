#include "core/TankPins.h"
#include <cassert>
int main(){
#if defined(CONFIG_IDF_TARGET_ESP32C3)
 assert(Tank::pinsValid(6,7,4,5,-1,3,8));assert(!Tank::pinsValid(6,6,4,5,-1,3,8));
 assert(!Tank::pinsValid(4,7,4,5,-1,3,8));assert(!Tank::pinsValid(6,18,4,5,-1,3,8));
 assert(!Tank::pinsValid(9,7,4,5,-1,3,8));assert(!Tank::pinsValid(6,3,4,5,-1,3,8));
#else
 assert(Tank::pinsValid(25,26,16,17,22,21,2));assert(Tank::pinsValid(25,34,16,17,22,21,2));
 assert(!Tank::pinsValid(34,25,16,17,22,21,2));assert(!Tank::pinsValid(25,17,16,17,22,21,2));
 assert(!Tank::pinsValid(25,21,16,17,22,21,2));assert(!Tank::pinsValid(6,26,16,17,22,21,2));
#endif
}
