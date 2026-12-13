#include "display/PrimingView.h"
#include <cassert>
#include <cstring>
int main(){
    LocalTouch::PrimingView view;assert(!view.locked);
    view.start(5);assert(view.locked);
    view.update(false,false,false,true,4);assert(view.locked); // stale idle snapshot before queue accepted
    view.update(false,true,false,true,5);assert(view.locked); // queued start
    view.update(true,true,true,false,5);assert(view.locked);
    view.update(false,false,true,false,6);assert(view.locked); // stop unconfirmed
    view.update(false,false,false,false,6);assert(view.locked); // connection lost is not OFF
    view.update(false,false,false,true,6);assert(!view.locked); // newer OFF acknowledged
    view.update(true,false,false,false,6);assert(view.locked); // externally started priming
    view.update(false,false,false,false,6);assert(view.locked);
    view.update(false,false,false,true,6);assert(!view.locked);
    char text[12];LocalTouch::primingCountdown(text,sizeof(text),120);assert(!strcmp(text,"2:00"));
    LocalTouch::primingCountdown(text,sizeof(text),119);assert(!strcmp(text,"1:59"));
    LocalTouch::primingCountdown(text,sizeof(text),60);assert(!strcmp(text,"1:00"));
    LocalTouch::primingCountdown(text,sizeof(text),9);assert(!strcmp(text,"0:09"));
    LocalTouch::primingCountdown(text,sizeof(text),0);assert(!strcmp(text,"0:00"));
}
