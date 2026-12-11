#include "HeaterMqtt.h"
#include "TemperatureSensors.h"
#include "heater/HeaterCommands.h"
#include "core/LogSerial.h"
#include <WiFi.h>
#include "core/HaDiscovery.h"
#include "core/MqttCommand.h"

using namespace WhAHA;
void HeaterMqtt::begin(Settings &config, WhAHeater &adapter, TankSensor &tankSensor,TemperatureSensors *external) {
    temperatures=external;
    heater = &adapter; tank = &tankSensor;
    host = config.get.mqttHost(); username = config.get.mqttUser(); password = config.get.mqttPassword();
    base = config.get.mqttTopic(); base.trim();
    discovery = config.get.mqttHAEnabled(); deviceName = config.get.deviceName();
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
void HeaterMqtt::publishResult(JsonDocument &result) {
    String json; serializeJson(result,json);publish(base+"/command_result",json,false);
}
void HeaterMqtt::handle(const Message &msg) {
    JsonDocument request,result;
    auto reject=[&](const char *why) {result["accepted"]=false;result["result"]="rejected";result["message"]=why;publishResult(result);};
    if (millis()-msg.at>=5000 || msg.generation!=generation.load()) {reject("Expired connection/command ignored.");return;}
    if (const char *error=decodeMqttCommand(base.c_str(),msg.topic,msg.payload,msg.retained,msg.duplicate,request)) {reject(error);return;}
    if (request["request_id"].is<const char *>()) {
        const char *id=request["request_id"];
        if (strlen(id)>64) {reject("request_id too long.");return;}
        result["request_id"]=id;
    }
    // Capture a completed previous command before a new one can replace its ID.
    JsonDocument before;heater->writeStatus(before);
    observe(power,before["power_command"],"power");observe(settingsCommand,before["settings_command"],"settings");
    executeHeaterCommand(*heater, request.as<JsonVariantConst>(), result);
    if (result["accepted"]==true) {
        Pending &pending = !strcmp(result["kind"]|"","power") ? power : settingsCommand;
        // A stop can supersede an earlier pending power command.
        if (pending.active) {
            JsonDocument replaced;replaced["id"]=pending.id;replaced["kind"]=result["kind"];
            replaced["request_id"]=pending.requestId;replaced["result"]="superseded";publishResult(replaced);
        }
        pending.id=result["id"];pending.active=true;pending.requestId=request["request_id"]|"";pending.result="queued";
    }
    publishResult(result);
}
void HeaterMqtt::observe(Pending &pending, JsonVariantConst actual, const char *kind) {
    if (!pending.active) return;
    const uint32_t id=actual["id"]|0UL;
    const String state=id==pending.id ? String(actual["result"]|"") : String("superseded");
    if (state!=pending.result) {
        JsonDocument result;result["id"]=pending.id;result["kind"]=kind;
        if (pending.requestId.length()) result["request_id"]=pending.requestId;
        result["result"]=state;publishResult(result);pending.result=state;
    }
    if (state!="queued" && state!="awaiting_reply") pending.active=false;
}
void HeaterMqtt::discoverOne() {
    if (discoveryIndex<0 || discoveryIndex>=entityCount || millis()-discoveryAt<30) return;
    discoveryAt=millis();const Entity &e=entities[discoveryIndex];
    const String topic="homeassistant/"+String(e.component)+"/"+deviceId+"/"+e.key+"/config";
    if (!discovery) {if(publish(topic,""))++discoveryIndex;return;}
    JsonDocument doc;
    WhAHA::build(discoveryIndex,deviceId.c_str(),deviceName.c_str(),base.c_str(),willTopic.c_str(),FIRMWARE_VERSION,doc);
    String json;serializeJson(doc,json);if(publish(topic,json))++discoveryIndex;
}
void HeaterMqtt::loop(bool networkReady) {
    if(!enabled)return;
    const uint32_t now=millis();
    if(!networkReady) {
        if(hadNetwork && client.connected()) {publish(willTopic,"offline");client.disconnect();}
        hadNetwork=false;return;
    }
    if(!hadNetwork){hadNetwork=true;lastConnect=now-5000;}
    if(!client.connected()) {
        if(client.disconnected() && now-lastConnect>=5000) {lastConnect=now;client.clearQueue();client.connect();}
        return;
    }
    if(connectedEvent.exchange(false)) {
        LogSerial.println("[MQTT] Connected");
        client.subscribe((base+"/set").c_str(),0);client.subscribe((base+"/control/+").c_str(),0);client.subscribe("homeassistant/status",0);
        publish(willTopic,"online");discoveryIndex=0;lastState="";lastSample=now-1000;
    }
    if(discoveryRequested.exchange(false))discoveryIndex=0;
    discoverOne();
    Message msg;if(xQueueReceive(incoming,&msg,0)==pdTRUE) handle(msg);
    const auto lost=dropped.exchange(0);if(lost)LogSerial.printf("[MQTT] Dropped %lu oversized/invalid/overflow messages\n",static_cast<unsigned long>(lost));
    if(now-lastSample<1000)return;lastSample=now;
    JsonDocument status;heater->writeStatus(status);tank->writeStatus(status);
    if(temperatures)temperatures->writeStatus(status);
    observe(power,status["power_command"],"power");observe(settingsCommand,status["settings_command"],"settings");
    JsonDocument stable;stable.set(status);stable.remove("heater_link");
    String state;serializeJson(stable,state);
    if(state!=lastState || now-lastPublish>=heartbeatMs) {
        String payload;serializeJson(status,payload);
        if(publish(base+"/status",payload)){lastState=state;lastPublish=now;}
    }
}
