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
bool readFile(const char *path,uint8_t *v){
  if(!storageReady)return false;
  File f(InternalFS);
  if(!f.open(path,FILE_O_READ))return false;
  bool ok=f.size()==N && f.read(v,N)==N && valid(v);
  f.close();
  return ok;
}
void load(){
  if(!readFile("/pads1.bin",cfg))memcpy(cfg,defaults,N);
}
bool save(const uint8_t *v){
  if(!storageReady || !valid(v))return false;
  File f(InternalFS);
  if(!f.open("/pads.tmp",FILE_O_WRITE))return false;
  bool ok=f.truncate(0) && f.seek(0) && f.write(v,N)==N;
  f.flush();
  f.close();
  uint8_t check[N];
  return ok && readFile("/pads.tmp",check) && !memcmp(check,v,N) &&
         InternalFS.rename("/pads.tmp","/pads1.bin");
}
}
