#pragma once
#include "WhAProtocol.h"

namespace WhA {
inline void primingRequest(uint8_t *frame,bool on){
    statusRequest(frame);frame[1]=on?0xD1:0xD0;frame[18]=checksum(frame);
}

// Volatile session; never restored from NVS or restarted after a failure.
struct PrimingCommand {
    enum Stage {None,QueuedOn,WaitingOn,Active,QueuedOff,WaitingOff,Stopped,Failed};
    static constexpr uint32_t LimitMs=120000,RepeatMs=1000,ReplyMs=700,StopMs=5000;
    Stage stage=None;
    uint32_t id=0,startedAt=0,changedAt=0,lastSentAt=0,stopAt=0;
    bool sentAny=false,lastWasOn=false,possibleActive=false;
    const char *reason="";
    bool wantsOn()const{return stage==QueuedOn||stage==WaitingOn||stage==Active;}
    bool stopping()const{return stage==QueuedOff||stage==WaitingOff;}
    bool busy()const{return wantsOn()||stopping();}
    void stop(uint32_t now,const char *why=""){
        if(stopping())return;
        stage=QueuedOff;possibleActive=true;stopAt=changedAt=now;reason=why;
    }
    bool queue(bool on,uint32_t now){
        if(on&&(busy()||possibleActive))return false;
        if(!on&&stopping())return true; // Repeated OFF must not extend its deadline.
        ++id;reason="";
        if(on){stage=QueuedOn;startedAt=changedAt=now;sentAny=false;}
        else{possibleActive=true;stop(now);}
        return true;
    }
    void tick(uint32_t now,bool mayOwnBus){
        if(!busy())return;
        if(!mayOwnBus){stage=Failed;reason="bus_control_lost";return;}
        if(wantsOn()&&now-startedAt>=LimitMs)stop(now,"time_limit");
        if(stage==WaitingOn&&now-changedAt>=ReplyMs)stop(now,"priming_reply_missing");
        if(stage==Active&&now-lastSentAt>=2500)stop(now,"priming_refresh_delayed");
        if(stopping()&&now-stopAt>=StopMs){stage=Failed;reason="stop_unconfirmed";return;}
        if(stage==WaitingOff&&now-changedAt>=ReplyMs)stage=QueuedOff;
    }
    int due(uint32_t now)const{
        if(stage==QueuedOn)return 0xD1;
        if(stage==Active&&now-lastSentAt>=RepeatMs)return 0xD1;
        if(stage==QueuedOff&&(!sentAny||lastWasOn||now-lastSentAt>=RepeatMs))return 0xD0;
        return -1;
    }
    void sent(uint32_t now,bool on,bool complete){
        sentAny=true;lastWasOn=on;lastSentAt=changedAt=now;
        if(on){
            possibleActive=true;
            if(complete)stage=WaitingOn;else stop(now,"priming_write_failed");
        }else if(complete)stage=WaitingOff;
    }
    void observe(const uint8_t *frame,uint32_t now){
        if(frame[0]!=0xEA)return;
        if(!wantsOn()&&frame[3]==0xF0)possibleActive=false;
        if(stage==WaitingOn&&frame[1]==0xD1&&frame[3]==0xF4){stage=Active;changedAt=now;}
        else if(stopping()&&frame[1]==0xD0&&frame[3]==0xF0){stage=Stopped;possibleActive=false;changedAt=now;}
    }
    const char *result()const{
        switch(stage){
        case QueuedOn:return "queued";case WaitingOn:return "awaiting_reply";
        case Active:return "active";case QueuedOff:case WaitingOff:return "stopping";
        case Stopped:return "stopped";case Failed:return "failed";default:return "none";
        }
    }
    uint32_t remainingSeconds(uint32_t now)const{
        const uint32_t elapsed=now-startedAt;
        return wantsOn()&&elapsed<LimitMs?(LimitMs-elapsed+999)/1000:0;
    }
};
}
