// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <atomic>
#include <complex>
#include "Filters.h"
namespace prism {
constexpr int N=IS_EQ?24:3;
enum {On,Shape,Freq,Gain,Q,Chan,Thresh,Ratio,Atk,Rel,Knee,Range,Hold,Source,Free,Low,High,Trim,Pick,Link,Mode,Grid,Colour,Parallel,AutoR,Slope,Action,Makeup,Count};
enum {Wet=N*Count,Output,Clock,Manual,Order,Delta,Ahead,RouteSC,SC0,SC1=SC0+Count,Ext=SC1+Count,Total=Ext+(IS_EQ?N:7),Voicing=Total-1};
// Ext: parametros criados depois, sempre no fim, com padrao neutro. Aumentar um controle antigo mudaria a escala da automacao gravada.
// Comp: Ext = Output acima de +12 dB; Ext+1..3 (modelos) e Ext+4..5 (bandas SC) = 1/64 vira 1/128. EQ: corte Brickwall de cada banda.
constexpr int fineOf(int base){return Ext+1+(base<Wet?base/Count:3+(base-SC0)/Count);}
using Values=std::array<float,Total>;
inline double release(int grid,double ms,double bpm){
 if(!grid)return ms;
 return 240000./bpm/(1<<((grid+1)/2))*(grid%2?1.:2./3.);
}
// Lei 2.2 (Voicing = 1, instancia nova). Clean como um compressor de dois tempos: a pancada curta solta em 4 ms e o
// trecho longo em 180 ms. FET: a volta dobra conforme a compressao dura. Opto: solta metade em 125 ms,
// o resto em ate 0,9 s, e o detector pesa os agudos.
constexpr double optoRapido(bool nova){return nova?.7:.55;}
struct Env {
 bool nova=false; double peak=0,rms=0,gr=0,tail=0,programme=0;int held=0;
 double step(double v,double attack,double fall,double rmsA,double mem,double slow,double fast,const float*p,int id){
  peak=std::max(v,peak*mem);rms+=rmsA*(v*v-rms);
  double in=p[Mode]?sqrt(std::max(0.,rms)):peak;
  if(IS_EQ&&(p[Range]==0||p[Shape]>=3)){gr=0;held=0;return 0;}
  double over=db(in)-p[Thresh];
  double ratio=p[Ratio];
  if(!IS_EQ&&id==1)ratio=p[Shape]?15:3;
  if(!IS_EQ&&id==0){constexpr double ratios[]={4,8,12,20,30};ratio=ratios[int(p[Shape])];}
  int mode=int(p[Action]);
  if(mode==1||mode==2)over=-over;
  double want=std::min(std::abs(double(p[Range])),knee(over,p[Knee])*(1-1/ratio));
  if(mode==3)want=std::abs(double(p[Range]))-std::clamp(.5+over/std::max(1.,double(p[Knee])),0.,1.)*std::abs(double(p[Range]));
  if(mode==2)want*=std::clamp((db(in)+82.)/18.,0.,1.);
  // Short peaks relax quickly, sustained passages recover more slowly.
  if(!IS_EQ&&nova&&!p[Grid]){ // o OPTO so mantem a memoria, para a troca de modelo nao soltar de uma vez
   if(want>.3&&want>.9*gr)programme+=fast*(1-programme);else if(gr<.3)programme-=fast*programme; // quanto tempo a compressao dura
   if(id==0)fall/=1.4+2.8*programme;
   else if(id==2&&p[AutoR]){const double c=programme*programme;fall=std::min(1.,fall*p[Rel]/(5+2.1*p[Rel]*c*c));}
  }else if(!IS_EQ&&id==2&&p[AutoR]&&!p[Grid]){
   programme+=fast*(want-programme);
   fall=std::min(1.,fall*(1.35-.87*std::clamp(programme/8.,0.,1.)));
  }
  if(mode==1||mode==3)std::swap(attack,fall);
  if((mode==1||mode==3)&&want<=gr){gr+=fall*(want-gr);held=int(p[Hold]);}
  else if((mode==1||mode==3)&&held>0)--held;
  else if(want>=gr){gr+=attack*(want-gr);held=(mode==1||mode==3)?0:int(p[Hold]);}
  else if(held>0)--held;
  else gr+=fall/(p[AutoR]&&!p[Grid]&&(IS_EQ||id!=2)?1+.13*gr:1)*(want-gr);
  if(!IS_EQ&&id==1&&!p[Grid]){
   tail+=(gr>tail?(nova?std::min(1.,3.8*fast):fast):slow)*(gr-tail);
   return optoRapido(nova)*gr+(1-optoRapido(nova))*tail;
  }
  return gr;
 }
};
// Reducao que o envelope entrega: o OPTO sem grade mistura gr e tail, como em step(). Usado ao trocar de modelo.
inline double delivered(const Env& x,const float* p,int id){return !IS_EQ&&id==1&&!p[Grid]?optoRapido(x.nova)*x.gr+(1-optoRapido(x.nova))*x.tail:x.gr;}
// Coeficiente de descida da memoria lenta do OPTO (tail em step()), com os ajustes do OPTO.
inline double tailFall(const float* p,double fs,double bpm,bool nova=false){return 1-std::exp(-1000/(fs*release(int(p[Grid]),p[Rel],bpm)*(nova?12:24)));}
// Local dynamic bell and cascaded band-pass detector, independent of shelf gain.
inline double focusedQ(double q){return std::max(1.5,q);}
struct Stage {
 Filter detection[2][2],bell[2];Coef band,local[2];
 double qdyn=1;bool focused=false,detectBand=false;
 Filter hp[2],lp[2],eq[2][4];Coef lo,hi,filter[4];
 Env e[2];float p[Count]{};double target,a,r,rm,mem,slow,fast,g,trim,make,drive,blend,wet,enabled=0,sm,cur[2]{},stat=0;
 bool nova=false,usada=false;double agudo[2]{},corte=0; // Opto 2.2: prateleira de +12 dB no detector
 int depth=1;bool ready=false,hpon,lpon,wall=false;
 // Coefficients are only redone when something they depend on has changed.
 float seen[Count]{};double seenFs=0,seenBpm=0,usedStat=0,usedCur[2]{};bool dirty=true,twin=true; // twin: both envelopes have had the same input so far
 Pair audition;double level=0,change=0;
 void setup(const float* src,int id,double fs,double bpm,bool steep=false){
  steep=steep&&(src[Shape]==3||src[Shape]==4)&&src[Slope]>=3;
  for(auto& x:e)x.nova=nova;
  if(ready&&nova==usada&&steep==wall&&fs==seenFs&&bpm==seenBpm&&std::equal(src,src+Count,seen)){level=change=0;return;}
  std::copy_n(src,Count,seen);seenFs=fs;seenBpm=bpm;dirty=true;wall=steep;usada=nova;corte=1-std::exp(-6.283185307*3000/fs);
  std::copy_n(src,Count,p);p[Hold]*=fs*.001;
  auto coeff=[&](double t){return 1-std::exp(-1000/(fs*t));};
  auto pre=[&](double f){return std::tan(3.14159265359*std::min(.475,f/fs));};
  double rel=release(p[Grid],p[Rel],bpm);
  const bool opto22=!IS_EQ&&nova&&id==1;a=coeff(p[Atk]*(opto22?.6:1));r=coeff((!IS_EQ&&id==1&&!p[Grid])?(nova?1.75*rel:rel/0.693147):rel);
  slow=coeff(rel*(nova?12:24));fast=coeff(95);mem=1-coeff(3);rm=coeff(opto22?2:8);sm=coeff(IS_EQ?.45:3);
  double compensation=p[Makeup]?std::clamp((-p[Thresh]-12.)*.45,0.,std::min(10.,double(p[Range])*.75)):0;
  target=amp(p[Gain]+(p[Action]?0:compensation));trim=amp(p[Trim]);drive=p[Colour]*.01;wet=p[Parallel]*.01;
  if(!ready){make=target;stat=p[Gain];enabled=p[On];ready=true;}
  double low=p[Low],high=p[High];g=pre(p[Freq]);
  const bool next=IS_EQ&&p[Range]!=0&&p[Shape]<3;
  if(next!=focused){for(int j=0;j<2;j++){bell[j]={};detection[j][0]={};detection[j][1]={};e[j]={};e[j].nova=nova;}twin=true;}
  focused=next;
  detectBand=focused&&!p[Free];qdyn=focusedQ(p[Q]);
  if(detectBand)band.set(g,qdyn,6,0);
  if(!p[Free]){
   low=20;high=20000;
   if(IS_EQ){
    double scale=sqrt(1+.25/(p[Q]*p[Q]))+.5/p[Q];
    if(p[Shape]!=1&&p[Shape]!=4)low=p[Freq]/scale;
    if(p[Shape]!=2&&p[Shape]!=3)high=p[Freq]*scale;
   }
  }
  if(low>high)std::swap(low,high);
  hpon=low>20;lpon=high<20000;
  lo.set(pre(low),.7071,3,0);hi.set(pre(high),.7071,4,0);
  level=change=0;
  depth=(p[Shape]==3||p[Shape]==4)?1+int(p[Slope]):1;
 }
 Pair tick(Pair x,Pair ext,int id,int phase,Pair ahead,bool advance,bool sense=false){ // sense: detector only, for Linear Phase
  enabled+=sm*(p[On]-enabled);
  Pair key=p[Source]?ext:advance?ahead:x;
  if(p[Pick]==1||p[Pick]==2){auto t=key.ms();key.l=key.r=t[int(p[Pick])-1];}
  if(p[Pick]>=3)key.l=key.r=key[int(p[Pick])-3];
  if(p[Chan]==1||p[Chan]==2){x=x.ms();if(!p[Pick])key=key.ms();}
  for(int j=0;j<2;j++){
   if(detectBand){
    key[j]=detection[j][1].run(detection[j][0].run(key[j],band),band);
   }else{
    if(hpon)key[j]=hp[j].run(key[j],lo);
    if(lpon)key[j]=lp[j].run(key[j],hi);
   }
   if(!IS_EQ&&nova&&id==1){agudo[j]+=corte*(key[j]-agudo[j]);key[j]+=3*(key[j]-agudo[j]);}
   key[j]*=trim;
  }
  if(!p[Pick]&&p[Chan]){int sel=(int(p[Chan])-1)%2;key.l=key.r=key[sel];}
  double peak=key.peak(),link=p[Link]*.01;
  level=std::max(level,peak);
  int strong=std::abs(key.l)>=std::abs(key.r)?0:1;
  make+=sm*(target-make);stat+=sm*(p[Gain]-stat);
  if(IS_EQ&&!sense&&!phase&&(dirty||stat!=usedStat)){usedStat=stat;if(wall)for(int n=0;n<4;n++)filter[n]=wallCoef(g,p[Shape]==3,walls[n]);else for(int n=0;n<depth;n++)filter[n].set(g,depth==1?p[Q]:.5/std::cos((2*n+1)*3.14159265/(4*depth)),int(p[Shape]),stat);}
  double shared=-1,first=0;
  for(int j=0;j<2;j++){
   double magnitude=std::abs(key[j])*(1-link)+link*peak;
   audition[j]=key[j]*(1-link)+key[strong]*link;
   if((p[Chan]==1||p[Chan]==3)?j==1:(p[Chan]==2||p[Chan]==4)?j==0:false){twin=false;continue;}
   double red;
   if(j&&twin&&magnitude==shared){e[1]=e[0];red=first;}
   else{if(j)twin=false;red=first=e[j].step(magnitude,a,r,rm,mem,slow,fast,p,id);shared=magnitude;}
   if(IS_EQ&&(p[Range]==0||p[Shape]>=3))red=0;
   double direction=IS_EQ?(p[Range]>0?1:-1):-1;
   cur[j]=red*direction;
   change=std::max(change,red);
   if(sense)continue;
   double y=x[j];
   if(IS_EQ){
    for(int n=0;n<depth;n++)y=eq[j][n].run(y,filter[n]);
    if(focused){
     if(!phase&&(dirty||cur[j]!=usedCur[j])){usedCur[j]=cur[j];local[j].set(g,qdyn,0,cur[j]);}
     y=bell[j].run(y,local[j]);
    }
   }else{
    y*=amp(p[Action]==2?red:-red);
    if(drive>0){
     double factor=(id==0?1.55:id==1?.85:.65)*drive;
     double asym=id==1?.12:0;
     double sat=(std::tanh(y*factor+asym)-std::tanh(asym))/(factor*(1-asym*asym));
     y+=(sat-y)*drive;
    }
    y*=make;
   }
   x[j]+=enabled*wet*(y-x[j]);
  }
  if(!phase&&!sense)dirty=false;
  return p[Chan]==1||p[Chan]==2?x.lr():x;
 }
};
}
namespace prism {
// Two complementary shelves form a dynamic band with unity gain outside it.
struct Duck {
 Stage key;Filter bottom[2],top[2]; Coef a[2],b[2];
 int channel=0;double gl=0,gh=0,fade=0,slew=0;
 bool hp=false,lp=false;
 void setup(const float*v,double sr,double bpm){
  float t[Count];std::copy_n(v,Count,t);
  channel=int(v[Chan]); t[Chan]=0;
  double low=std::min(v[Freq],v[Q]),high=std::max(v[Freq],v[Q]);
  if(!v[Free]){t[Low]=low;t[High]=high;}
  t[Free]=1;t[Source]=1;t[Parallel]=0;t[Freq]=1000;t[Q]=1;
  key.setup(t,2,sr,bpm);
  auto pre=[&](double x){return tan(3.14159265359*std::min(.475,x/sr));};
  gl=pre(low);gh=pre(high);hp=low>20;lp=high<20000;
  slew=1-exp(-300/sr);
 }
 Pair tick(Pair x,Pair signal,int phase){
  key.tick({},signal,2,phase,{},false);
  fade+=slew*(key.p[On]-fade);
  if(channel)x=x.ms();
  for(int j=0;j<2;j++){
   if((channel==1&&j==1)||(channel==2&&j==0))continue;
   double red=key.e[j].gr*fade;
   if(!phase){
    a[j].set(gl,.70710678,1,red);
    b[j].set(gh,.70710678,1,-red);
   }
   double y=x[j];
   if(hp)y=bottom[j].run(y,a[j]);
   if(lp)y=top[j].run(y,b[j]);else y*=amp(-red);
   x[j]=y;
  }
  return channel?x.lr():x;
 }
};
}
