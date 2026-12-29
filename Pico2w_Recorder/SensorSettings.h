#pragma once
// MIDI-safe sensor record, independent of the legacy settings and motion files.
namespace Sensors {
constexpr size_t N=17;
// ELE0..11 trims biased by 20, auto noise correction, thumb hysteresis,
// minimum thumb release (ms), flattement electrode and depth (0 disables).
constexpr uint8_t defaults[N]={20,20,20,20,20,20,20,20,20,20,20,20,1,2,3,5,0};
uint8_t cfg[N];
bool valid(const uint8_t *v){
  for(int i=0;i<12;i++) if(v[i]>40)return false;
  return v[12]<=1 && v[13]>=1 && v[13]<=10 && v[14]<=50 &&
         v[15]>=2 && v[15]<=10 && v[16]<=100;
}
// The original 128 bytes remain reserved for recorder, radio, joystick and motion.
constexpr int slot=128;
constexpr int storageSize=160;
static_assert(slot+N+2<=storageSize,"Sensor record exceeds EEPROM allocation");
uint8_t check(const uint8_t *v){
  uint8_t sum=0x69;
  for(size_t i=0;i<N;i++) sum=uint8_t(sum*31+v[i]);
  return sum;
}
void load(){
  EEPROM.get(slot,cfg);
  if(EEPROM.read(slot+N)!=0x53 || EEPROM.read(slot+N+1)!=check(cfg) || !valid(cfg))
    memcpy(cfg,defaults,N);
}
bool save(const uint8_t *v){
  if(!valid(v))return false;
  uint8_t old[N+2];
  EEPROM.get(slot,old);
  for(size_t i=0;i<N;i++)EEPROM.write(slot+i,v[i]);
  EEPROM.write(slot+N,0x53);
  EEPROM.write(slot+N+1,check(v));
  if(EEPROM.commit())return true;
  EEPROM.put(slot,old);
  return false;
}
}
