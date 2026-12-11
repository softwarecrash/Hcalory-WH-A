#include "heater/HeaterPins.h"
#include "core/TankPins.h"
#include <cassert>
int main(){
 assert(WhA::validPins(35,21,-1));assert(!WhA::validPins(21,35,-1));
 assert(!WhA::validPins(35,21,35));assert(!WhA::validPins(35,21,32));
 for(int reserved:{0,1,2,3,4,5,12,13,14,15,16,17,22,26,27,33,34,36}) {
  assert(!WhA::usablePin(reserved));assert(!WhA::inputPin(reserved));
  assert(!Tank::outputPin(reserved));assert(!Tank::inputPin(reserved));
 }
 assert(Tank::pinsValid(25,39,35,21,-1,32,22));
 assert(!Tank::pinsValid(25,35,35,21,-1,32,22));
 assert(!Tank::pinsValid(25,36,35,21,-1,32,22));
 assert(!Tank::pinsValid(39,25,35,21,-1,32,22));
}
