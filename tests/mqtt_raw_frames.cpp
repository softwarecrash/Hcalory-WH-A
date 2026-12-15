#include "core/MqttRawFrames.h"
#include <cassert>
#include <cstring>
int main(){
 MqttRaw::Frames q;uint8_t frame[20]={0xEA,0xC0};frame[19]=0xEB;
 q.push(frame);q.push(frame);assert(q.count==2);assert(q.peek()[0]==0xEA);
 char text[60];MqttRaw::hex(q.peek(),text);
 assert(strlen(text)==59);assert(!strncmp(text,"EA C0 ",6));assert(!strcmp(text+57,"EB"));
 q.pop();assert(q.count==1);q.pop();assert(!q.peek());
 for(unsigned i=0;i<18;++i){frame[1]=i;q.push(frame);}
 assert(q.count==16&&q.dropped==2&&q.peek()[1]==2);
 frame[1]=255;assert(q.peek()[1]==2); // queued bytes own their storage
 for(unsigned i=2;i<18;++i){assert(q.peek()[1]==i);q.pop();}
 assert(!q.peek());q.push(frame);q.clear();assert(!q.peek());
}
