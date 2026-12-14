#include "heater/HeaterPins.h"
#include "core/TankPins.h"
#include <cassert>
#include <initializer_list>
int main(){
 assert(WhA::validPins(32,25,-1));assert(!WhA::validPins(25,35,-1));
 assert(!WhA::validPins(32,25,32));assert(!WhA::validPins(32,25,23));
 for(int reserved:{0,1,2,3,4,5,12,13,14,15,16,17,22,26,27,33,34,36}) {
  assert(!WhA::usablePin(reserved));assert(!WhA::inputPin(reserved));
  assert(!Tank::outputPin(reserved));assert(!Tank::inputPin(reserved));
 }
 assert(Tank::pinsValid(18,19,32,25,-1,23,22));
 assert(!Tank::pinsValid(18,32,32,25,-1,23,22));
 assert(!Tank::pinsValid(18,36,32,25,-1,23,22));
 assert(!Tank::pinsValid(39,19,32,25,-1,23,22));
}
