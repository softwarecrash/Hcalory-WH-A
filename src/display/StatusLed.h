#pragma once
#include <stdint.h>
namespace LocalTouch {
// RGB bit mask; the board's common-anode outputs are active-low.
inline uint8_t statusLed(bool lit,bool connected,int state,bool wifi,bool mqttConfigured,bool mqttConnected,uint32_t now){
    if(!lit)return 0;
    if(connected&&state>=1&&state<=9)return 4; // red: heater fault
    if(!connected)return now%1000<500?4:0; // blinking red: unreachable
    if(!wifi)return 1; // blue: Wi-Fi disconnected or disabled
    if(mqttConfigured&&!mqttConnected)return 6; // yellow: MQTT disconnected
    if(state!=0xF0)return 5; // magenta: active/startup/priming/afterrun
    return 2; // green: idle, configured connections ready
}
}
