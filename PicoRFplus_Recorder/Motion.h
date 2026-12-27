#pragma once
// MPU6050, ICM-20689 or BNO055. Separate from the normal settings, joystick and breath calibration.
// Settings and signed tenths are encoded as 7-bit bytes for USB and BLE.
namespace Motion {
uint8_t addr=0x68,calStatus=0;
bool bno=false,icm=false,slow=false;
uint8_t storageTag(){return bno?0xC2:icm?0xC3:0xC1;}
// Reserve 0x38/39 in the MIDI model byte for ICM at 0x68/69.
// Retain the 32-byte six-axis response used by earlier configurators.
uint8_t modelCode(){return icm?addr-0x30:addr;}
uint8_t seen=0,identified=0,ids[4]={};
// Status 4 uses otherwise unused settings bytes. All payload bytes are 7-bit.
void diagnostics(uint8_t *p){
  p[0]='D';p[1]=seen;p[2]=identified;
  for(int i=0;i<4;i++){p[3+i*2]=ids[i]&127;p[4+i*2]=ids[i]>>7;}
}
bool identify(int index,uint8_t reg,uint8_t expected){
  Wire.beginTransmission(addr);Wire.write(reg);
  if(Wire.endTransmission(slow)!=0)return false;
  seen|=1<<index;
  if(Wire.requestFrom(addr,size_t(1))!=1)return false;
  ids[index]=Wire.read();identified|=1<<index;
  return ids[index]==expected || (index>=2 && ids[index]==0x98);
}
constexpr uint8_t N=20;
enum Route {Off,Expression,Bend,Vibrato,Volume}; // 5+n sends CC n
// Flags: enabled, invert pitch/roll/turn, calibrated, gestures, magnetic heading.
// Routes, sensitivity, dead zone, smoothing, span, toggle, centre,
// flick up/down, shake, gesture threshold, 3 signed reference values.
uint8_t cfg[N]={0,Expression,Bend,Vibrato,50,5,1,2,1,2,1,2,4,120,0,64,0,64,0,64};
bool found=false,ready=false,paused=false,watching=false;
uint32_t last=0,watch=0,gestureTime=0,ornamentStart=0;
uint8_t errors=0,gesture=0,ornament=0;
float raw[3]={},filtered[3]={};
int output[3]={};
bool active(){return found && (cfg[0]&17)==17 && !paused;}
bool writeReg(uint8_t reg,uint8_t val){
  Wire.beginTransmission(addr);Wire.write(reg);Wire.write(val);
  return Wire.endTransmission()==0;
}
bool readRegs(uint8_t reg,uint8_t *p,uint8_t n){
  Wire.beginTransmission(addr);Wire.write(reg);
  if(Wire.endTransmission(slow)!=0 || Wire.requestFrom(addr,n)!=n)return false;
  for(int i=0;i<n;i++)p[i]=Wire.read();
  return true;
}
int signed14(const uint8_t *p){return p[0]+128*p[1]-8192;}
void pack(uint8_t *p,int x){
  int v=constrain(x,-8192,8191)+8192;p[0]=v&127;p[1]=v>>7;
}
uint8_t checksum(const uint8_t *p){
  uint8_t x=0xA6;for(int i=0;i<N;i++)x=uint8_t(31*x+p[i]);return x;
}
int cc(int a){return a==Expression?11:a==Vibrato?1:a==Volume?7:a>=5?a-5:-1;}
bool valid(const uint8_t *p){
  if((!bno && (p[0]&64)) || !p[4] || p[4]>100 || p[5]>30 || p[6]>3 ||
    !(p[7]==1||p[7]==2||p[7]==3||p[7]==5||p[7]==12) ||
    p[8]>4 || p[9]>4 || (p[8] && p[8]==p[9]) || p[13]<40 || p[13]>125)return false;
  for(int i=0;i<N;i++)if(p[i]>127)return false;
  for(int i=1;i<=3;i++){
    int a=p[i];
    if(p[i+9]>6 || a>124 || (a>=5 && (cc(a)==2||cc(a)==1||cc(a)==7||cc(a)==11)))return false;
    for(int j=1;j<i;j++)if(a && a==p[j])return false;
  }
  return true;
}
bool heading(){return bno && (cfg[0]&64);}
bool compassReady(){return !heading() || ((calStatus>>6)>0 && (calStatus&3)>=2);}
bool setFusion(bool compass){
  // Bosch page 0, CONFIGMODE before any unit or fusion-mode change.
  if(!writeReg(0x3D,0))return false;
  delay(25);
  if(!writeReg(0x07,0) || !writeReg(0x3E,0) || !writeReg(0x3B,0)
      || !writeReg(0x3D,compass?0x0C:0x08))return false;
  delay(25);
  ready=false;calStatus=0;errors=0;
  uint8_t mode=0;
  return readRegs(0x3D,&mode,1) && mode==(compass?12:8);
}
// Verify the complete temporary record before replacing a saved calibration.
bool readMotion(const char *path,uint8_t *record){
  if(!storageReady)return false;
  File f(InternalFS);
  if(!f.open(path,FILE_O_READ))return false;
  bool ok=f.size()==N+2 && f.read(record,N+2)==N+2;
  f.close();
  return ok && (record[N]==0xC1 || record[N]==0xC2 || record[N]==0xC3) && record[N+1]==checksum(record);
}
bool saveMotion(const uint8_t *p){
  if(!storageReady)return false;
  uint8_t record[N+2],verify[N+2];
  memcpy(record,p,N);record[N]=storageTag();record[N+1]=checksum(p);
  File f(InternalFS);
  if(!f.open("/motion.tmp",FILE_O_WRITE))return false;
  bool ok=f.truncate(0) && f.seek(0) && f.write(record,N+2)==N+2;
  f.flush();f.close();
  return ok && readMotion("/motion.tmp",verify) && !memcmp(record,verify,N+2)
    && InternalFS.rename("/motion.tmp","/motion.bin");
}
void probe(){
  found=bno=icm=false;
  for(uint8_t candidate=0x28;candidate<=0x29;++candidate){
    addr=candidate;
    if(identify(candidate-0x28,0,0xA0)){bno=true;break;}
  }
  if(!bno){
    for(uint8_t candidate=0x68;candidate<=0x69;++candidate){
      addr=candidate;
      if(identify(2+candidate-0x68,0x75,0x68)){
        icm=ids[2+candidate-0x68]==0x98;
        found=true;break;
      }
    }
    if(!found)return;
    if(!writeReg(0x6B,1)){found=false;return;}
    delay(icm?100:30); // Allow the gyro to settle after wake.
    // ICM-20689 DS-000143: enable all axes and the accelerometer DLPF.
    if(icm && (!writeReg(0x6C,0)||!writeReg(0x1D,3))){found=false;return;}
    found=writeReg(0x1A,3)&&writeReg(0x19,9)&&
          writeReg(0x1B,0)&&writeReg(0x1C,0);
    if(!found)return;
  }
  uint8_t p[N+2];
  if(readMotion("/motion.bin",p)){
    const uint8_t tag=p[N];
    // Keep mappings when swapping sensor families, discard the old reference.
    if(tag!=storageTag()){
      p[0]&=~(1|16|64);
      for(int i=0;i<3;i++)pack(p+14+2*i,0);
    }
    if(valid(p))memcpy(cfg,p,N);
  }
  if(bno)found=setFusion(heading());
}
void begin(){
  ready=paused=watching=false;errors=seen=identified=0;
  cfg[0]=0;
  slow=false;
  probe();
  if(!found){
    // Try a STOP between register selection and read on the second pass.
    delay(5);
    slow=true;
    Wire.setClock(100000);
    probe();
    Wire.setClock(touchClock);
  }
}
void route(int i,int v){
  int a=cfg[i+1];
  if(!a || output[i]==v)return;
  output[i]=v;
  if(a==Bend){motionBend=v;sendRecorderPitchBend(manualBend);}
  else {
    int k=cc(a);
    motionCC[k]=v;
    sendRecorderCC(k,manualCC[k]);
  }
}
void clear(){
  for(int i=0;i<3;i++)route(i,0);
  ornament=gesture=0;
}
void calibrate(){
  clear();
  for(int i=0;i<3;i++)pack(cfg+14+i*2,lroundf(raw[i]*10));
  cfg[0]|=16;
  gestureTime=millis();
}
uint8_t edit(int cmd,const uint8_t *data){
  if(!found)return 4;
  if(isBlowing||panicHeld||droneActive||(scanButtons()&0xF0))return 2;
  if(cmd==45){
    if(!bno || data[0]>1)return 1;
    if(bool(data[0])==heading())return 0;
    clear();
    if(!setFusion(data[0])){found=false;return 4;}
    cfg[0]=(cfg[0]&~(1|16|64))|(data[0]<<6);
    for(int i=0;i<3;i++)pack(cfg+14+2*i,0);
    paused=false;return 0;
  }
  if(cmd==43){
    if(!ready || errors || millis()-last>150)return 5;
    calibrate();return 0;
  }
  uint8_t p[N];memcpy(p,data,14);
  p[0]=(p[0]&~80)|(cfg[0]&80);memcpy(p+14,cfg+14,6);
  if(!valid(p))return 1;
  if((p[0]&1) && !(p[0]&16))return 5;
  if(cmd==42 && !saveMotion(p))return 3;
  clear();memcpy(cfg,p,N);paused=false;gestureTime=millis();return 0;
}
// Optional overrides leave the original programmable switch settings intact.
bool button(int n,bool down){
  static uint8_t captured=0;
  uint8_t mask=1u<<(n-1);
  if(!down){
    bool wasCaptured=captured&mask;captured&=~mask;return wasCaptured;
  }
  if(!found || !(cfg[0]&1) || (cfg[8]!=n && cfg[9]!=n))return false;
  captured|=mask;
  if(down && !panicHeld){
    if(cfg[8]==n){clear();paused=!paused;gestureTime=millis();}
    else if(ready && !errors)calibrate();
  }
  return true;
}
int noteOffset(){
  if(!ornament)return 0;
  uint32_t ms=millis()-ornamentStart;
  if(!isBlowing || ms>=(ornament==3?65u:320u)){ornament=0;return 0;}
  return ornament==3?1:((ms/65)%2?0:2);
}
void fire(int which,uint32_t now){
  int a=cfg[10+which];if(!a)return;
  gesture=which+1;gestureTime=now;
  if(a==3||a==4){if(isBlowing){ornament=a;ornamentStart=now;}}
  else transpose=constrain(transpose+(a==1?12:a==2?-12:a==5?1:-1),-60,67);
}
float angle(float x){return x>180?x-360:x< -180?x+360:x;}
void tick(){
  uint32_t now=millis();
  if(watching && now-watch>800)watching=false;
  if(!found || (!(cfg[0]&1) && !watching) || now-last<10)return;
  bool fresh=!ready || now-last>150; last=now;
  // One burst per frame. BNO page 0 0x16..0x35 includes gyro, heading,
  // linear acceleration, fused gravity and calibration status.
  uint8_t b[32];
  if(slow)Wire.setClock(100000);
  bool ok=bno?readRegs(0x16,b,32):readRegs(0x3B,b,14);
  if(slow)Wire.setClock(touchClock);
  if(!ok){
    if(!slow){slow=true;return;}
    if(++errors>=3){clear();found=false;ready=false;}
    return;
  }
  errors=0;
  float x,y,z,g,turn,gyroY;
  if(bno){
    auto le=[&](int j){return int16_t(b[j]|(uint16_t(b[j+1])<<8));};
    calStatus=b[31];
    if(!compassReady()){clear();ready=false;return;}
    x=le(24)/981.f;y=le(26)/981.f;z=le(28)/981.f;
    float ax=x+le(18)/981.f,ay=y+le(20)/981.f,az=z+le(22)/981.f;
    g=sqrtf(ax*ax+ay*ay+az*az);
    gyroY=le(2)/16.f;
    turn=heading()?angle(le(6)/16.f):le(4)/16.f;
  }else{
    auto be=[&](int j){return int16_t((uint16_t(b[j])<<8)|b[j+1]);};
    x=be(0)/16384.f;y=be(2)/16384.f;z=be(4)/16384.f;
    g=sqrtf(x*x+y*y+z*z);
    gyroY=be(10)/131.f;turn=be(12)/131.f;
  }
  if(x*x+y*y+z*z<.01f){clear();ready=false;return;}
  float a[]={atan2f(x,sqrtf(y*y+z*z))*57.29578f,atan2f(y,z)*57.29578f,turn};
  const float alpha[]={1,.45f,.23f,.11f};
  for(int i=0;i<3;i++){
    bool circular=i==1 || (i==2 && heading());
    float diff=a[i]-raw[i];
    raw[i]=fresh?a[i]:raw[i]+alpha[cfg[6]]*(circular?angle(diff):diff);
    if(circular)raw[i]=angle(raw[i]);
    float v=raw[i]-signed14(cfg+14+2*i)/10.f;
    if(circular)v=angle(v);
    filtered[i]=(cfg[0]&(2<<i))?-v:v;
  }
  ready=true;
  if(!active() || panicHeld || panicMuted)return;
  for(int i=0;i<3;i++){
    int a=cfg[i+1];if(!a)continue;
    float v=filtered[i]/(i==2&&!heading()?4.f:1.f);
    float amount=constrain((fabsf(v)-cfg[5])*cfg[4]/1500.f,0.f,1.f);
    // At rest use 96/127 for amplitude, leaving headroom to raise the bell.
    int target=int(roundf(amount*127));
    if(a==Bend)target=int(copysignf(roundf(amount*8191),v));
    if(a==Expression||a==Volume)target=int(roundf(amount*(v<0?-96:31)))-31;
    if(a!=Bend || !target || abs(target-output[i])>=32)route(i,target);
  }
  // Require a quiet interval before another flick. Shake uses a sudden change in acceleration magnitude.
  static bool armed=false;
  float flick=-gyroY*((cfg[0]&2)?-1:1);
  if(fabsf(flick)<35 && fabsf(g-1)<.15f && now-gestureTime>550)armed=true;
  if((cfg[0]&32) && armed && now-gestureTime>550){
    if(fabsf(g-1)>.55f){armed=false;fire(2,now);}
    else if(fabsf(flick)>cfg[13]){armed=false;fire(flick>0?0:1,now);}
  }
}
}
