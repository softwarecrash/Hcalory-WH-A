#include "HeaterMqtt.h"
#include "TemperatureSensors.h"
#include "WiFiManager.h"
#include "heater/HeaterCommands.h"
#include "core/LogSerial.h"
#include <WiFi.h>
#include "core/HaDiscovery.h"
#include "core/MqttCommand.h"
#include "core/MqttScalarTopics.h"
#include "core/MqttPublicStatus.h"

using namespace WhAHA;
void HeaterMqtt::begin(Settings &config, WhAHeater &adapter, TankSensor &tankSensor, const WiFiManager &wifi, TemperatureSensors *external) {
    network = &wifi;
    temperatures=external;
    heater = &adapter; tank = &tankSensor;
    host = config.get.mqttHost(); username = config.get.mqttUser(); password = config.get.mqttPassword();
    base = config.get.mqttTopic(); base.trim();
    discovery = config.get.mqttHAEnabled(); deviceName = config.get.deviceName();
    jsonMode=config.get.mqttJson();
    heartbeatMs = max(1UL, static_cast<unsigned long>(config.get.mqttRefresh())) * 1000UL;
    deviceId = WiFi.macAddress(); deviceId.replace(":", ""); deviceId.toLowerCase(); deviceId = "wha_" + deviceId;
    willTopic = base + "/availability";
    enabled = host.length() && base.length() && base.length()<=64 &&
        base.indexOf('+')<0 && base.indexOf('#')<0 && !base.startsWith("/") && !base.endsWith("/") && !config.get.mqttSSL();
    if (!enabled) {
        if (host.length()) LogSerial.println("[MQTT] Disabled: use a topic prefix and plain TCP broker (TLS is not configured).");
        return;
    }
    incoming = xQueueCreate(8, sizeof(Message));
    if (!incoming) {enabled=false; LogSerial.println("[MQTT] Receive queue allocation failed");return;}
    adapter.setReplyObserver([](void *context,const uint8_t *frame){static_cast<HeaterMqtt *>(context)->queueRaw(frame);},this);
    client.setServer(host.c_str(), config.get.mqttPort()).setClientId(deviceId.c_str())
        .setCleanSession(true).setKeepAlive(15).setTimeout(5)
        .setWill(willTopic.c_str(), 1, true, "offline");
    if (username.length()) client.setCredentials(username.c_str(), password.c_str());
    client.onConnect([this](bool) { ++generation; connectedEvent=true; });
    client.onDisconnect([this](espMqttClientTypes::DisconnectReason) { ++generation; });
    client.onMessage([this](const auto &props, const char *topic, const uint8_t *payload, size_t len, size_t index, size_t total) {
        message(props,topic,payload,len,index,total);
    });
    LogSerial.printf("[MQTT] Configured prefix=%s discovery=%s\n",base.c_str(),discovery?"on":"off");
}
bool HeaterMqtt::publish(const String &topic, const String &payload, bool retain) {
    if (!client.connected() || client.queueSize() >= 24) return false;
    return client.publish(topic.c_str(), 1, retain, reinterpret_cast<const uint8_t *>(payload.c_str()), payload.length()) != 0;
}
void HeaterMqtt::message(const espMqttClientTypes::MessageProperties &props, const char *topic,
                         const uint8_t *payload, size_t len, size_t index, size_t total) {
    if(String(topic)==base+"/status"||String(topic).startsWith(base+"/status/")){
        const String path=String(topic).substring(base.length()+8);
        const bool remove=String(topic)==base+"/status"?!jsonMode:jsonMode||!MqttPublicStatus::fieldAllowed(path.c_str());
        if(remove&&props.retain&&index==0&&total>0)client.publish(topic,1,true,reinterpret_cast<const uint8_t *>(""),0);
        return;
    }
    if(String(topic).startsWith(base+"/availability/")){
        const String key=String(topic).substring(base.length()+14);
        bool keep=false;for(const auto &entity:entities)if(key==entity.key){keep=discovery;break;}
        if(!keep&&props.retain&&index==0&&total>0)client.publish(topic,1,true,reinterpret_cast<const uint8_t *>(""),0);
        return;
    }
    if (!strcmp(topic,"homeassistant/status")) {
        if (index==0 && total==6 && len==6 && !memcmp(payload,"online",6)) discoveryRequested=true;
        return;
    }
    if (total>512 || strlen(topic)>=sizeof(assembly.topic)) {++dropped;return;}
    if (index==0) {
        assembly=Message{};strcpy(assembly.topic,topic);assembly.retained=props.retain;
        assembly.duplicate=props.dup;assembly.at=millis();assembly.generation=generation.load();assembled=0;
    }
    if (index!=assembled || index+len>total) {assembled=0;++dropped;return;}
    memcpy(assembly.payload+index,payload,len);assembled+=len;
    if (assembled==total) {
        assembly.payload[total]=0;
        if (xQueueSend(incoming,&assembly,0)!=pdTRUE) ++dropped;
        assembled=0;
    }
}
void HeaterMqtt::handle(const Message &msg) {
    JsonDocument request,result;
    if(millis()-msg.at>=5000||msg.generation!=generation.load()){LogSerial.println("[MQTT] Expired command ignored");return;}
    if(const char *error=decodeMqttCommand(base.c_str(),msg.topic,msg.payload,msg.retained,msg.duplicate,request)){
        LogSerial.printf("[MQTT] %s\n",error);return;
    }
    if(request["action"]=="set_max_temperature"){
        JsonDocument current;heater->writeStatus(current);
        if(current["mode"]=="P1")request["action"]="set_p1_max";
    }
    executeHeaterCommand(*heater,request.as<JsonVariantConst>(),result);
    LogSerial.printf("[MQTT] Command %s: %s\n",result["accepted"]==true?"accepted":"rejected",result["message"]|(result["result"]|"processed"));
}
void HeaterMqtt::discoverOne() {
    if(discoveryIndex<0||millis()-discoveryAt<30)return;
    static const char *oldComponents[]={"sensor","sensor","sensor","sensor","sensor","sensor","button","button","number"};
    static const char *oldKeys[]={"raw_byte_2","raw_byte_3","raw_byte_11","raw_byte_13","raw_byte_15","raw_byte_17","start","stop","p1_max"};
    if(discoveryCleanup<9){
        discoveryAt=millis();const String topic="homeassistant/"+String(oldComponents[discoveryCleanup])+"/"+deviceId+"/"+oldKeys[discoveryCleanup]+"/config";
        if(publish(topic,""))++discoveryCleanup;return;
    }
    if(discoveryIndex>=entityCount)return;
    discoveryAt=millis();const Entity &e=entities[discoveryIndex];
    const String topic="homeassistant/"+String(e.component)+"/"+deviceId+"/"+e.key+"/config";
    if (!discovery) {if(publish(topic,""))++discoveryIndex;return;}
    JsonDocument doc;
    WhAHA::build(discoveryIndex,deviceId.c_str(),deviceName.c_str(),base.c_str(),willTopic.c_str(),FIRMWARE_VERSION,doc,jsonMode);
    String json;serializeJson(doc,json);if(publish(topic,json))++discoveryIndex;
}
void HeaterMqtt::loop(bool networkReady) {
    if(!enabled)return;
    const uint32_t now=millis();
    if(!networkReady) {
        rawFrames.clear();
        if(hadNetwork && client.connected()) {publish(willTopic,"offline");client.disconnect();}
        hadNetwork=false;return;
    }
    if(!hadNetwork){hadNetwork=true;lastConnect=now-5000;}
    if(!client.connected()) {
        rawFrames.clear();
        if(client.disconnected() && now-lastConnect>=5000) {lastConnect=now;client.clearQueue();client.connect();}
        return;
    }
    if(connectedEvent.exchange(false)) {
        scalarPublished.clear();scalarPending.clear();
        lastPublishedIp = "";
        LogSerial.println("[MQTT] Connected");
        client.subscribe((base+"/set").c_str(),0);client.subscribe((base+"/control/+").c_str(),0);client.subscribe("homeassistant/status",0);
        client.subscribe((base+"/status/#").c_str(),0);
        client.subscribe((base+"/availability/+").c_str(),0);
        publish(base+"/command_result","",true);
        if(!jsonMode)publish(base+"/status", "",true);
        publish(willTopic,"online");discoveryCleanup=0;discoveryIndex=0;lastState="";lastSample=now-1000;
    }
    if(discoveryRequested.exchange(false))discoveryIndex=0;
    publishScalars();
    publishRaw();
    discoverOne();
    Message msg;if(xQueueReceive(incoming,&msg,0)==pdTRUE) handle(msg);
    const auto lost=dropped.exchange(0);if(lost)LogSerial.printf("[MQTT] Dropped %lu oversized/invalid/overflow messages\n",static_cast<unsigned long>(lost));
    if(now-lastSample<1000)return;lastSample=now;
    const String ip = network->ipAddress();
    if (ip.length() && ip != "0.0.0.0" && ip != lastPublishedIp && publish(base+"/ip", ip)) {
        lastPublishedIp = ip;
    }
    JsonDocument status;heater->writeStatus(status);tank->writeStatus(status);
    if(temperatures)temperatures->writeStatus(status);
    JsonDocument publicStatus;MqttPublicStatus::build(status.as<JsonVariantConst>(),publicStatus);
    JsonDocument stable;stable.set(publicStatus);
    for(int i=0;i<entityCount;++i)stable["availability"][entities[i].key]=WhAHA::available(i,status.as<JsonVariantConst>());
    String state;serializeJson(stable,state);
    if(scalarPending.size()==0&&(state!=lastState||now-lastPublish>=heartbeatMs)){
        if(jsonMode){String payload;serializeJson(publicStatus,payload);if(!publish(base+"/status",payload))return;}
        else MqttScalarTopics::queue(publicStatus.as<JsonVariantConst>(),scalarPublished,scalarPending,now-lastPublish>=heartbeatMs);
        if(discovery)for(int i=0;i<entityCount;++i){
            const String key=String("@availability/")+entities[i].key;
            const String payload=WhAHA::available(i,status.as<JsonVariantConst>())?"online":"offline";
            if(now-lastPublish>=heartbeatMs||scalarPublished[key].isNull()||scalarPublished[key].as<String>()!=payload)scalarPending[key]=payload;
        }
        lastState=state;lastPublish=now;
    }
}

void HeaterMqtt::publishScalars(){
    // Drain in small batches to leave queue space/time for commands and discovery.
    for(unsigned n=0;n<4&&scalarPending.size();++n){
        auto item=*scalarPending.as<JsonObjectConst>().begin();
        const String key=item.key().c_str(),payload=item.value().as<String>();
        const String topic=key.startsWith("@availability/")?base+"/"+key.substring(1):base+"/status/"+key;
        if(!publish(topic,payload))return;
        scalarPublished[key]=payload;scalarPending.remove(key);
    }
}

void HeaterMqtt::queueRaw(const uint8_t *frame){
    if(!enabled||!client.connected())return;
    const uint32_t current=generation.load();
    if(rawGeneration!=current){rawFrames.clear();rawGeneration=current;}
    rawFrames.push(frame);
}
void HeaterMqtt::publishRaw(){
    // Called in the same main loop as the receiver; no UART/ISR work is blocked.
    for(unsigned n=0;n<4&&rawFrames.peek();++n){
        char payload[60];MqttRaw::hex(rawFrames.peek(),payload);
        if(!publish(base+"/raw",payload,true))break;
        rawFrames.pop();
    }
    if(rawFrames.dropped){LogSerial.printf("[MQTT] Raw frame backlog dropped %lu frames\n",static_cast<unsigned long>(rawFrames.dropped));rawFrames.dropped=0;}
}
