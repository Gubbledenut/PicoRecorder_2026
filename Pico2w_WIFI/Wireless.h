#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include "LocalPage.h"

// EEPROM 0..31 belongs to the normal recorder. Mode 0 USB, 1 BLE, 2 AP.
static constexpr int radioSlot=32;
static constexpr int keyLength=12;
static uint8_t radioMode=2, nextRadio=2;
static char networkKey[keyLength+1]={};
static bool apReady=false;
static WebServer web(80);

static void loadRadio() {
  if (EEPROM.read(radioSlot)==0x57 && EEPROM.read(radioSlot+1)<=2)
    radioMode=nextRadio=EEPROM.read(radioSlot+1);
  constexpr char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  bool valid=EEPROM.read(radioSlot+2)==0xA7;
  for(int i=0;i<keyLength;i++){
    char c=EEPROM.read(radioSlot+3+i);
    if(!c || !strchr(alphabet,c)) valid=false;
    networkKey[i]=c;
  }
  if (valid) return;
  for(int i=0;i<keyLength;i++){
    networkKey[i]=alphabet[rp2040.hwrand32() & 31];
    EEPROM.write(radioSlot+3+i,networkKey[i]);
  }
  EEPROM.write(radioSlot+2,0xA7);
  EEPROM.commit();
}

static bool saveRadio(uint8_t mode) {
  if(mode>2) return false;
  EEPROM.write(radioSlot,0x57);
  EEPROM.write(radioSlot+1,mode);
  if(!EEPROM.commit()) return false;
  nextRadio=mode;
  return true;
}

static void radioReply(uint8_t seq,uint8_t mode) {
  uint8_t status=0;
  if(mode!=127) {
    if(isBlowing || droneActive) status=2;
    else if(!saveRadio(mode)) status=1;
  }
  uint8_t frame[28]={0xf0,0x7d,0x4f,0x50,0x26,1,101,seq,'P','C',14,
    radioMode,nextRadio,uint8_t(apReady),status};
  memcpy(frame+15,networkKey,keyLength);
  frame[27]=0xf7;
  midi_usb.sendSysEx(frame);
}

static void webState(){
  char buf[384];
  snprintf(buf,sizeof(buf),
    "{\"note\":%d,\"pads\":%u,\"pressure\":%d,\"buttons\":%u,\"ready\":%d,\"next\":%d,"
    "\"settings\":[%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]}",
    currentNote,unsigned(activePads),lastPressure,unsigned(visibleButtons()),int(padsOK),nextRadio,
    profile,touchLevel,BREATH_THRESHOLD,BREATH_MAX,responseIndex,graceMs,int(touchOnly),
    auxExtra[0],auxExtra[1],AUX1_MODE,AUX2_MODE,auxExtra[4],auxExtra[5],auxExtra[2],auxExtra[3],volumePct);
  web.sendHeader("Cache-Control","no-store");
  web.send(200,"application/json",buf);
}

static int webNumber(const String &key,int upper) {
  String value=web.arg(key);
  if(!value.length() || value.length()>4) return -1;
  for(size_t i=0;i<value.length();i++) if(value[i]<'0'||value[i]>'9')return -1;
  int n=value.toInt();
  return n<=upper ? n : -1;
}

static void webWrite() {
  if(web.header("X-Pico-Local")!="1" || web.hostHeader()!="192.168.4.1"){
    web.send(403,"text/plain","Use the local recorder page."); return;
  }
  if(web.hasArg("radio")){
    int mode=webNumber("radio",2);
    if(mode<0 || isBlowing || droneActive || !saveRadio(mode))
      web.send(409,"text/plain","Stop playing and try again.");
    else web.send(200,"text/plain","Wireless mode saved. Power cycle to switch.");
    return;
  }
  const int limits[]={2,40,4095,4095,4,120,1,10,10,10,10,119,119,119,119};
  int v[15];
  for(int i=0;i<15;i++){
    v[i]=webNumber(String(i),limits[i]);
    if(v[i]<0){web.send(400,"text/plain","Check all settings.");return;}
  }
  uint8_t data[17]={uint8_t(v[0]),uint8_t(v[1]),uint8_t(v[2]&127),uint8_t(v[2]>>7),
    uint8_t(v[3]&127),uint8_t(v[3]>>7),uint8_t(64+v[4]),uint8_t(v[5]),uint8_t(v[9]),
    uint8_t(v[10]),uint8_t(v[6]),uint8_t(v[7]),uint8_t(v[8]),uint8_t(v[13]),
    uint8_t(v[14]),uint8_t(v[11]),uint8_t(v[12])};
  bool save=web.arg("save")=="1";
  uint8_t result=writeSettings(save?33:32,12,data);
  web.send(result?409:200,"text/plain",result==1?"Check onset, full breath and hold.":result==2?
    "Stop playing and release switches, drone and glide.":result?"Storage error.":save?"Saved for startup.":"Applied until restart.");
}

static void startAccessPoint(){
  IPAddress ip(192,168,4,1);
  WiFi.mode(WIFI_AP);
  if(!WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0)) ||
     !WiFi.softAP("Pico2w WIFI",networkKey)) return;
  web.collectHeaders("X-Pico-Local");
  web.on("/",HTTP_GET,[]{web.send_P(200,"text/html; charset=utf-8",localPage);});
  web.on("/state",HTTP_GET,webState);
  web.on("/settings",HTTP_POST,webWrite);
  web.begin();
  apReady=true;
}
