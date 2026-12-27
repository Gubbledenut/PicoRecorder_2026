#pragma once
// XIAO Plus. Independent LittleFS record for the optional stick.
namespace Thumb {
constexpr int X=A2,Y=A3,N=19;
enum Action : uint8_t {Off,Down,Up,Mod,Expr,Volume,Sustain,Glide,Drone,OctUp,OctDown,SemiUp,SemiDown,Custom,Panic};
// Flags (enabled, flip X, flip Y, dominant), dead zone, X/Y sensitivity,
// curve, smoothing, bend range, four actions, four CCs and two 12-bit centres.
uint8_t cfg[N]={0,10,100,100,0,1,2,Down,Up,Mod,Expr,16,17,18,19,0,16,0,16};
int value[4]={},smooth[2]={2048,2048},axis[2]={},bend=0;
bool blocked=true;
uint32_t last=0;
int centre(const uint8_t *p,int i){return p[15+2*i]+128*p[16+2*i];}
bool valid(const uint8_t *p){
  if(p[0]>15 || p[1]>30 || p[2]>100 || p[3]>100 || p[4]>2 || p[5]>3)return false;
  if(!(p[6]==1||p[6]==2||p[6]==3||p[6]==5||p[6]==12))return false;
  for(int i=0;i<2;i++)if(centre(p,i)<512 || centre(p,i)>3583)return false;
  for(int i=0;i<4;i++)
    if(p[7+i]>Panic || p[11+i]>119 || (p[7+i]==Custom && p[11+i]==2))return false;
  return true;
}
uint8_t check(const uint8_t *p){
  uint8_t crc=0x75;
  for(int i=0;i<N;i++)crc=uint8_t((crc*31)^p[i]);
  return crc;
}
bool loadStick(const char *path,uint8_t *p){
  if(!storageReady)return false;
  File f(InternalFS);
  if(!f.open(path,FILE_O_READ))return false;
  bool ok=f.size()==N+1 && f.read(p,N)==N && f.read()==check(p) && valid(p);
  f.close();
  return ok;
}
bool saveStick(const uint8_t *p){
  if(!storageReady)return false;
  File f(InternalFS);
  if(!f.open("/joy.tmp",FILE_O_WRITE))return false;
  bool ok=f.truncate(0) && f.seek(0) && f.write(p,N)==N && f.write(check(p))==1;
  f.flush();f.close();
  uint8_t verify[N];
  return ok && loadStick("/joy.tmp",verify) && !memcmp(verify,p,N)
    && InternalFS.rename("/joy.tmp","/joy.bin");
}
void begin(){
  uint8_t p[N];
  if(loadStick("/joy.bin",p))memcpy(cfg,p,N);
  for(int i=0;i<2;i++)smooth[i]=centre(cfg,i);
}
int readPin(int pin){analogRead(pin);return min(4095,int(analogRead(pin))*12/11); // 3.3 V stick on 3.6 V ADC range
}
int shape(int delta,int span,int sensitivity){
  int v=constrain(abs(delta)*1024/span,0,1024);
  int dead=cfg[1]*1024/100;
  if(v<=dead)return 0;
  v=(v-dead)*1024/(1024-dead);
  if(cfg[4]==1)v=v*v/1024;
  else if(cfg[4]==2)v=1024-(1024-v)*(1024-v)/1024;
  v=v*sensitivity/100;
  return delta<0?-v:v;
}
int controller(int i){
  switch(cfg[7+i]){
    case Mod:return 1;case Expr:return 11;case Volume:return 7;
    case Sustain:return 64;case Glide:return 65;case Custom:return cfg[11+i];
    default:return -1;
  }
}
void setControl(int i,int v){
  int cc=controller(i);
  if(cc>=0)sendRecorderCC(cc,(cc==7 || cc==11)?127-v:v);
}
void release(){
  for(int i=0;i<4;i++){
    if(value[i])setControl(i,0);
    value[i]=0;
  }
  if(bend)sendRecorderPitchBend(0);
  bend=0;blocked=true;
}
void tick(){
  uint32_t now=millis();
  if(uint32_t(now-last)<5)return;
  last=now;
  for(int i=0;i<2;i++){
    int raw=readPin(i?Y:X),c=centre(cfg,i);
    smooth[i]+=(raw-smooth[i])/(1<<cfg[5]);
    int delta=smooth[i]-c;
    axis[i]=shape(delta,delta<0?c:4095-c,cfg[2+i]);
    if(cfg[0]&(2<<i))axis[i]=-axis[i];
  }
  analogRead(PRESSURE_PIN);
  if(!(cfg[0]&1)||panicHeld||panicMuted)return;
  if(blocked){
    if(!axis[0]&&!axis[1])blocked=false;
    return;
  }
  int x=axis[0], y=axis[1];
  if(cfg[0]&8){if(abs(x)>=abs(y))y=0;else x=0;}
  int amount[]={-x,x,y,-y};
  int nextBend=0;
  // Release old directions before starting new ones when crossing centre.
  for(int i=0;i<4;i++)if(amount[i]<=0 && value[i]){
    setControl(i,0);value[i]=0;
  }
  for(int i=0;i<4;i++){
    if(amount[i]<=0)continue;
    int a=cfg[7+i];
    if(a==Up||a==Down){nextBend+=(a==Up?1:-1)*amount[i]*8;continue;}
    int v=(amount[i]*127+512)/1024;
    if(a==Mod||a==Volume||a==Expr||a==Custom){
      if(value[i]!=v){setControl(i,v);value[i]=v;}
    }else if(!value[i] && v>=70){
      value[i]=127;
      if(a==Sustain||a==Glide)setControl(i,127);
      else if(a==Drone)triggerAuxAction(AUX_DRONE_HOLD,true);
      else if(a==Panic){midiPanic();return;}
      else if(a>=OctUp&&a<=SemiDown){
        const int shift[]={12,-12,1,-1};
        transpose=constrain(transpose+shift[a-OctUp],-60,67);
      }
    }else if(value[i] && v<40){setControl(i,0);value[i]=0;}
  }
  nextBend=constrain(nextBend,-8192,8191);
  if(nextBend!=bend && (!nextBend || abs(nextBend-bend)>=24 || abs(nextBend)>=8191)){
    bend=nextBend;sendRecorderPitchBend(bend);
  }
}
uint8_t edit(uint8_t action,const uint8_t *data){
  uint8_t next[N];memcpy(next,cfg,N);
  if(action==38){
    for(int i=0;i<2;i++){
      int sum=0;
      for(int j=0;j<16;j++)sum+=readPin(i?Y:X);
      int c=sum/16;next[15+i*2]=c&127;next[16+i*2]=c>>7;
    }
    analogRead(PRESSURE_PIN);
  }else memcpy(next,data,N);
  if(!valid(next))return 1;
  if(isBlowing||droneActive||panicHeld)return 2;
  if(action==37 && !saveStick(next))return 3;
  release();memcpy(cfg,next,N);
  for(int i=0;i<2;i++)smooth[i]=centre(cfg,i);
  return 0;
}
}
