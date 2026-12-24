// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include "Read.h"
namespace ox {
enum {Type,Size,Pre,Decay,Time,Amount,Low,Mid,High,Comp,Rate,Phaser,Drive,In,Out,Mix,Manual,Width,Diffuse,Release,Offset,ColourMix,Trim,Sync,Life,Link,Voicing,Count};
constexpr int BaseCount=Voicing; // gravados por posicao; parametros novos entram depois
struct Spec{const char* name;float lo,hi,def,step;};
constexpr Spec spec[]={{"Voice",0,5,0,1},{"Routing",0,2,2,1},{"Left",1,12,6,1},{"Right",1,12,8,1},{"Free L",5,2000,320,1},{"Free R",5,2000,430,1},{"Low cut",20,900,20,1},{"Feedback",0,92,35,1},{"High cut",900,20000,20000,10},{"Duck",0,100,0,1},{"Rate",.05,6,.34,.01},{"Depth",0,100,0,1},{"Drive",0,100,0,1},{"Input",-18,18,0,.1},{"Output",-18,18,0,.1},{"Dry/Wet",0,100,20,1},{"BPM fallback",30,300,120,.1},{"Width",0,160,100,1},{"Diffusion",0,100,8,1},{"Recovery",30,900,240,1},{"Offset R",-50,50,0,.1},{"Tone mix",0,100,65,1},{"Echo trim",-24,6,0,.1},{"Time mode",0,1,1,1},{"Decay",0,16,14,1},{"Filter link",0,1,0,1},{"Voicing",0,1,1,1}};
// Instancia nova (2.2) abre limpa e aberta: o eco repete sem perder agudo. Estes eram os padroes ate a 2.1; os presets partem deles.
inline float legacy(int i){return i==Type?1.f:i==Low?140.f:i==High?7800.f:i==Comp?32.f:i==Phaser?10.f:i==Drive?15.f:i==Voicing?0.f:spec[i].def;}
constexpr float beats[]={0,1.f/12,.125f,1.f/6,.25f,1.f/3,.5f,2.f/3,1,4.f/3,2,8.f/3,4,16.f/3,8,32.f/3,16};
constexpr const char* divisions[]={"Manual","1/32T","1/32","1/16T","1/16","1/8T","1/8","1/4T","1/4","1/2T","1/2","1/1T","1/1","2/1T","2/1","4/1T","4/1"};
constexpr const char* modes[]={"Clean","Tape","Even","Odd","Radio","Cloud"};
constexpr const char* scales[]={"Stereo","Ping Pong","Center"};
inline float secs(float bpm,int d,float ms){return d?std::min(8.f,60.f*beats[d]/std::max(1.f,bpm)):.001f*ms;}
inline float lifeTime(float bpm,int i){return 60*beats[i]/std::max(1.f,bpm);}
inline float feedback(float interval,float decay,float manual){return decay>0?std::min(.92f,expf(-6.907755f*interval/decay)):.01f*manual;}
using shared::interp4;
struct Ring{std::vector<float>a;int w=0;
 void init(int n){a.assign(n+5,0);}
 float tap(float d,bool cubic=false){int i=int(d),j=w-i;if(j<0)j+=a.size();float f=d-i;if(!f)return a[j];
 int n=int(a.size()),k=j?j-1:n-1;
 if(!cubic||i<2)return a[j]+f*(a[k]-a[j]);
 return interp4(a[j+1==n?0:j+1],a[j],a[k],a[k?k-1:n-1],f);}
 void push(float v){a[w]=v;if(++w==int(a.size()))w=0;}
};
struct Engine{
 bool identical=true;int tick=0;bool started=false;float lfo[2]={},slope[2]={};
 Ring buf[2],ap[2][3];float sr=48000,p[Count]={},cur[2]={},old[2]={},fade=1,lp[2]={},hp[2]={},env=0,phase=0,dc[2]={};bool first=true,ready=false;int now=-1,from=0;float morph=1;float feedbackGain[2]={};float gi=1,go=1,trim=1,lowPole=0,highPole=0;
 void init(float rate){*this=Engine{};sr=rate;for(auto& a:buf)a.init(int(sr*8.1));for(auto& ch:ap)for(auto& b:ch)b.init(int(.022f*sr));}
 void process(float*l,float*r,int n,const float*v,float bpm){
 int voice=int(v[Type]),route=r?int(v[Size]):2;
 // In a center-only session both delay buffers receive identical samples.
 // Keep writing both histories for seamless switching to stereo.
 if(route!=2)identical=false;
 float dl=secs(bpm,v[Sync]>.5f?int(v[Pre]):0,v[Time]),dr=route==2?dl:secs(bpm,v[Sync]>.5f?int(v[Decay]):0,v[Amount]);
 if(route!=2)dr=std::clamp(dr+.001f*v[Offset],.005f,8.f);
 // Tempo em amostra inteira: entre duas amostras, o Clean perdia 5 dB em 15 kHz a cada repeticao, conforme o BPM.
 float next[]={std::round(sr*dl),std::round(sr*dr)},life=lifeTime(bpm,int(v[Life]));
 float fb[]={feedback(dl,life,v[Mid]),feedback(dr,life,v[Mid])};
 float modulation[]={0,8,2,4,16,40},spread[]={0,4,2,8,0,88};
 if(first){std::copy(v,v+Count,p);for(int c=0;c<2;c++)old[c]=cur[c]=next[c];first=false;}
 // Trocar de voz cruza modulacao, curva e difusao em 30 ms; uma troca nova espera a anterior terminar.
 if(now<0)now=voice;if(voice!=now&&morph>=1){from=now;now=voice;morph=0;}voice=now;
 if(fade>=1&&(std::abs(cur[0]-next[0])>.01f||std::abs(cur[1]-next[1])>.01f)){for(int c=0;c<2;c++){old[c]=cur[c];cur[c]=next[c];}fade=0;}
 float smooth=1-expf(-125/sr),atk=1-expf(-500/sr),rel=1-expf(-1000/(v[Release]*sr)),hi=v[Voicing]>.5f&&v[High]>=20000&&voice!=1&&voice!=4?1.f:1-expf(-6.283185f*std::min(v[High],voice==4?3100.f:voice==1?6500.f:20000.f)/sr),lo=1-expf(-6.283185f*std::max(v[Low],voice==4?430.f:0.f)/sr);
 float gl=expf(.11512925f*v[In]),gr=expf(.11512925f*v[Out]),wt=expf(.11512925f*v[Trim]);
 if(!ready){feedbackGain[0]=fb[0];feedbackGain[1]=fb[1];gi=gl;go=gr;trim=wt;lowPole=lo;highPole=hi;ready=true;}
 int taps[2][3];for(int c=0;c<2;c++)for(int i=0;i<3;i++)taps[c][i]=int((.0037f+i*.0063f+(route==2?0:c)*.0014f)*sr);
 const float ramp=20000.f/sr;
 for(int j=0;j<n;j++){
 p[Mix]+=std::clamp(v[Mix]-p[Mix],-ramp,ramp);
 for(int k:{Comp,Drive,Width,Phaser,Rate,Diffuse,ColourMix})p[k]+=smooth*(v[k]-p[k]);
 gi+=smooth*(gl-gi);go+=smooth*(gr-go);trim+=smooth*(wt-trim);lowPole+=smooth*(lo-lowPole);highPole+=smooth*(hi-highPole);if(hi==1&&highPole>.99999f)highPole=1;
 fade=std::min(1.f,fade+40/sr);float blend=1;if(morph<1){morph=std::min(1.f,morph+1/(.03f*sr));blend=.5f-.5f*cosf(3.1415927f*morph);}phase+=6.283185f*p[Rate]/sr;if(phase>6.283185f)phase-=6.283185f;
 float x[]={l[j]*gi,(r?r[j]:l[j])*gi},y[2];
 float peak=std::max(fabsf(x[0]),fabsf(x[1]));env+=(peak-env)*(peak>env?atk:rel);
 for(int c=0;c<2;c++){
 if(!tick){
 auto at=[c](float u){return sinf(u+1.6f*c)+.14f*sinf(3*u+c);};
 if(!started)lfo[c]=at(phase);
 slope[c]=(at(phase+16*6.283185f*p[Rate]/sr)-lfo[c])*.0625f;}
 if(c==1&&identical){y[1]=y[0];break;}
 const float depth=blend<1?modulation[from]+blend*(modulation[voice]-modulation[from]):modulation[voice];const bool fine=voice!=0||(blend<1&&from!=0);
 float mod=sr*.0000035f*depth*p[Phaser]*lfo[route==2?0:c];
 float t=buf[c].tap(std::max(1.f,cur[c]+mod),fine);if(fade<1)t=fade*t+(1-fade)*buf[c].tap(std::max(1.f,old[c]+mod),fine);
 lp[c]+=highPole*(t-lp[c]);hp[c]+=lowPole*(lp[c]-hp[c]);t=lp[c]-hp[c];
 float d=p[Drive]*.01f,g=1+3*d;
 auto shape=[&](int k){float h=t;
 if(k==0||k==5)h=t+d*(tanhf(t*g)/g-t);
 if(k==2)h=t+.45f*d*t*t/(1+t*t);
 if(k==3||k==1||k==4)h=t+std::min(1.f,d*5)*(tanhf(t*g)/g-t);
 if(k==1)h+=.1f*d*t*t/(1+t*t);return h;};
 float h=shape(voice);if(blend<1)h=shape(from)+blend*(h-shape(from));
 t+=.01f*p[ColourMix]*(h-t);
 dc[c]+=(55/sr)*(t-dc[c]);t-=dc[c];
 float a=t;
 for(int i=0;i<3;i++){auto& b=ap[c][i];float z=b.tap(taps[c][i])-.62f*a;float store=a+.62f*z;b.push(store);if(identical)ap[1][i].push(store);a=z;}
 const float wide=blend<1?spread[from]+blend*(spread[voice]-spread[from]):spread[voice];
 y[c]=t+std::clamp((wide+(p[Diffuse]-8)*.7f)*.01f,0.f,1.f)*(a-t);
 }
 if(identical){lp[1]=lp[0];hp[1]=hp[0];dc[1]=dc[0];}tick=(tick+1)&15;started=true;for(int c=0;c<2;c++)lfo[c]+=slope[c];
 float center=.5f*(x[0]+x[1]),mid=.5f*(y[0]+y[1]),side=.005f*p[Width]*(y[0]-y[1]);
 float wet=trim/(1+.15f*p[Comp]*env);
 for(int c=0;c<2;c++){
 float in=route==1?(c?0.f:center):route==2?center:x[c];
 float feed=route==1?y[1-c]:route==2?mid:y[c];
 feedbackGain[c]+=smooth*(fb[c]-feedbackGain[c]);float z=in+feedbackGain[c]*feed;
 buf[c].push(fabsf(z)<=1?z:copysignf(1+tanhf(fabsf(z)-1),z));
 float echo=route==2?mid:mid+(c?-side:side);
 if(c==0||r)(c?r:l)[j]=go*(p[Mix]>=100.f ? echo*wet : p[Mix]<=0.f ? x[c] : (100.f-p[Mix])*.01f*x[c]+p[Mix]*.01f*(echo*wet));
 }
 }
 }
};
}
