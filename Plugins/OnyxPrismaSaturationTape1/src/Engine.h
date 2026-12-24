// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>
#include <atomic>
#include <array>
#include <cstring>
#include <emmintrin.h>
#include <vector>
#include "Resample.h"
#include "AirEngine.h"
namespace ox{
enum {Type,In,Mix,Out,Air,Bands,Split,First=Split+5};
enum {Style,Drive,Dyn,Feed,Freq,Tilt,Blend,Level,Pan,On,Stride};
enum {Inst=First+6*Stride,Master=Inst+6,Match=Master+10,Soft,HighAir,Count};
constexpr int BaseCount=Match; // parametros da 1.1.1, gravados por posicao
enum {Speed,Push,Tape,Bias,Bass,Roll,Glue,Recovery,Kind,Harm};
constexpr const char*modes[]={"Voice","Instruments","Master"};
constexpr const char*speeds[]={"7.5 IPS","15 IPS","30 IPS"};
constexpr const char*kinds[]={"Even","Odd","Blend"};
constexpr const char*styles[]={"Subtle Tape","Clean Tape","Warm Tape","Old Tape","Subtle Tube","Clean Tube","Warm Tube","Broken Tube","Subtle Saturation","Gentle Saturation","Heavy Saturation"};
struct Spec{const char* name;float lo,hi,def,step;};
inline auto specs(){
 std::array<Spec,Count> a{};
 a[Type]={"Module",0,2,0,1};a[In]={"Input",-18,18,0,.1};a[Mix]={"Mix",0,100,100,1};a[Out]={"Output",-18,18,0,.1};a[Air]={"Air",0,100,0,1};a[Bands]={"Bands",1,6,1,1};
 float hz[]={190,5200,8500,12000,16000};
 for(int j=0;j<5;j++)a[Split+j]={"Split",30,19200,hz[j],1};
 // Instancia nova abre com uma banda so (2.2), com a cor que era a do meio da voz: Warm Tube, Drive 8. Projeto salvo traz as bandas dele.
 for(int j=0;j<6;j++){
 Spec s[]={{"Style",0,10,j<2?6.f:8.f,1},{"Drive",0,30,j<2?8.f:4.f,.1},{"Dynamics",-100,100,0,1},{"Feedback",0,65,0,1},{"Freq",40,3000,330,1},{"Tone",-6,6,0,.1},{"Band mix",0,100,100.f,1},{"Band volume",-18,12,0,.1},{"Pan",-100,100,0,1},{"Active",0,1,1,1}};
 std::copy(s,s+Stride,a.begin()+First+j*Stride);}
 for(int i:{Inst,Master}){
 Spec s[]={{"Speed",0,2,1,1},{"Drive",0,22,i==Inst?7.f:4.f,.1},{"Tape",0,100,i==Inst?51.f:23.f,1},{"Bias",-100,100,0,1},{"Low lift",-4,4,i==Inst?.6f:0.f,.1},{"HF trim",-6,3,0,.1},{"Glue",0,100,18,1},{"Recovery",35,500,180,1},{"Color",0,2,2,1},{"Harmonics",0,100,18,1}};
 std::copy(s,s+(i==Inst?6:10),a.begin()+i);}
 a[Match]={"Gain match",0,1,0,1};a[Soft]={"Soft drive",0,1,0,1};
 a[HighAir]={"High Air",0,1,1,1}; // 0: Air antigo, para projeto salvo antes da 1.5; 1: High Air do Prisma Air
 return a;}
inline const auto spec=specs();
// Projeto antigo nao traz o parametro: volta com o Air de antes.
inline float antigo(int i){return i==HighAir?0.f:spec[i].def;}
inline float dbgain(float d){return expf(.11512925465f*d);}
// Drive suave: o comeco do controle satura ate 8 dB menos; no maximo nada muda. Desligado, soma zero.
inline float ease(float d,float top,float soft){float u=1-d/top;return d-soft*8*u*u;}
using Params=std::array<float,Count>;
inline Params defaults(){Params a;for(int i=0;i<Count;i++)a[i]=spec[i].def;return a;}
struct Band{
 int prevStyle=-1,style=-1;float morph=1,active=1;unsigned filled=0;float env=0,drive=1,mix=0,level=1,dyn=1,tone=0,pan=0,feed=0,delay=0;
 float mem[2]={},dc[2]={},smooth[2]={};
 std::vector<Frame> echo;int pos=0,wide=0;
 // Sinal igual nos dois lados: um canal e calculado e copiado. "wide" conta os quadros do eco ainda diferentes.
 template<class F> void pairs(F f){f(mem);f(dc);f(smooth);f(q1);f(z1);f(z2);f(half);}
 void reset(int n){echo.assign(n,{});pos=wide=0;filled=0;env=0;clearLine();for(int c=0;c<2;c++)mem[c]=dc[c]=smooth[c]=0;}
 // Historico em 4x: a nao linearidade e avaliada tambem no ponto medio (8x) e suavizada por [1 2 1]/4.
 float q1[2]={},z1[2]={},z2[2]={},half[2]={};
 void clearLine(){for(int c=0;c<2;c++)q1[c]=z1[c]=z2[c]=half[c]=0;}
 float bend(int s,float z)const{
 float t=z*drive,u=t*t;
 float y=0;
 switch(s){
 case 0:y=.55f*t+.45f*tanhf(t*.7f)/.7f;break;
 case 1:y=t/sqrtf(1+.55f*u);break;
 case 2:y=tanhf(t*1.3f)/1.3f;break;
 case 3:y=atanf(2.4f*t)/2.4f;break;
 case 4:y=.7f*t+.3f*tanhf(t)+.055f*u/(1+u);break;
 case 5:y=tanhf(.8f*t)/.8f+.13f*u/(1+u);break;
 case 6:y=tanhf(1.18f*t)/1.18f+.27f*u/(1+u);break;
 case 7:y=tanhf(t*(t<0?3.6f:1.45f))/(t<0?3.6f:1.45f);break;
 case 8:y=t/sqrtf(sqrtf(1+.25f*u*u));break;
 case 9:y=atanf(1.15f*t)/1.15f;break;
 default:y=tanhf(3.4f*t)/3.4f;break;
 }
 return y/drive-z;
 }
 // O mesmo que bend() para {meio L, meio R, anterior L, anterior R}: cada faixa SSE da os mesmos bits da conta escalar.
 __m128 bend4(int s,__m128 z,bool one)const{
 auto k=[](float v){return _mm_set1_ps(v);};auto each=[&](__m128 v,float(*f)(float)){alignas(16) float a[4];_mm_store_ps(a,v);a[0]=f(a[0]);a[2]=f(a[2]);if(one){a[1]=a[0];a[3]=a[2];}else{a[1]=f(a[1]);a[3]=f(a[3]);}return _mm_load_ps(a);};
 auto th=[](float v){return tanhf(v);};auto at=[](float v){return atanf(v);};
 const __m128 d=k(drive),t=_mm_mul_ps(z,d),u=_mm_mul_ps(t,t),n=k(1);__m128 y;auto even=[&](float g){return _mm_div_ps(_mm_mul_ps(k(g),u),_mm_add_ps(n,u));};auto soft=[&](float g){return _mm_div_ps(each(_mm_mul_ps(k(g),t),th),k(g));};
 switch(s){
 case 0:y=_mm_add_ps(_mm_mul_ps(k(.55f),t),_mm_div_ps(_mm_mul_ps(k(.45f),each(_mm_mul_ps(t,k(.7f)),th)),k(.7f)));break;
 case 1:y=_mm_div_ps(t,_mm_sqrt_ps(_mm_add_ps(n,_mm_mul_ps(k(.55f),u))));break;
 case 2:y=soft(1.3f);break;
 case 3:y=_mm_div_ps(each(_mm_mul_ps(k(2.4f),t),at),k(2.4f));break;
 case 4:y=_mm_add_ps(_mm_add_ps(_mm_mul_ps(k(.7f),t),_mm_mul_ps(k(.3f),each(t,th))),even(.055f));break;
 case 5:y=_mm_add_ps(soft(.8f),even(.13f));break;
 case 6:y=_mm_add_ps(soft(1.18f),even(.27f));break;
 case 7:{const __m128 neg=_mm_cmplt_ps(t,_mm_setzero_ps()),g=_mm_or_ps(_mm_and_ps(neg,k(3.6f)),_mm_andnot_ps(neg,k(1.45f)));y=_mm_div_ps(each(_mm_mul_ps(t,g),th),g);break;}
 case 8:y=_mm_div_ps(t,_mm_sqrt_ps(_mm_sqrt_ps(_mm_add_ps(n,_mm_mul_ps(_mm_mul_ps(k(.25f),u),u)))));break;
 case 9:y=_mm_div_ps(each(_mm_mul_ps(k(1.15f),t),at),k(1.15f));break;
 default:y=soft(3.4f);break;
 }
 return _mm_sub_ps(_mm_div_ps(y,d),z);}
 // Residuo no instante anterior (um quarto de amostra de atraso, compensado no decimador).
 float average(int s,float z,int c,bool cached){
 float before=cached?half[c]:bend(s,.5f*(z2[c]+z1[c])),now=bend(s,.5f*(z1[c]+z));
 if(cached)half[c]=now;
 return .25f*(before+now)+.5f*bend(s,z1[c]);}
 float filter(int s,float d,int c,float low){smooth[c]+=low*(d-smooth[c]);return s==3?smooth[c]:s==2?.5f*(d+smooth[c]):d;}
};
struct Engine{
 air::Engine ar;
  std::atomic<float> scope[2048]{};std::atomic<int> cursor{0};std::atomic<float> sampleRate{48000};Bank bank;History input,down[4],align;Band lane[6];float sr=48000,airEnv=0;
 Params p{};float split[5][2]={},pre[2]={},post[2]={},dc[2]={},bass[2]={},treble[2]={},air[2]={},det=0,gr=1;
 float x1[2]={},y1[2]={},t1[2]={},half[2]={},matchGain=1;double dryPower=0,wetPower=0;
 void clearLine(){for(int c=0;c<2;c++)x1[c]=y1[c]=t1[c]=half[c]=0;}
 int sameFor=64;static bool alike(const float*a){return std::memcmp(a,a+1,4)==0;}
 template<class F> void pairs(F f){f(x1);f(y1);f(t1);f(half);f(pre);f(post);f(bass);f(treble);f(dc);}
 bool twinned(const float*l,const float*r,int n,int num,int mode){
 if(r&&r!=l&&std::memcmp(l,r,sizeof(float)*size_t(n))){sameFor=0;return false;}
 const bool ready=sameFor>=64;sameFor=std::min(64,sameFor+n);if(!ready)return false;
 bool ok=true;auto see=[&](const float*a){ok=ok&&alike(a);};pairs(see);
 if(!mode)for(int j=0;j<num;j++){if(j<num-1)see(split[j]);ok=ok&&!lane[j].wide;lane[j].pairs(see);}
 return ok;}
 int prevBands=0,prev=-1;std::atomic<int> solo{-1};std::atomic<float> peak{0},reduction{0},meters[6]{};
 void init(float fs){
 ar.init(fs);
 sr=fs;outGain=-1;airEnv=0;sameFor=64;sampleRate=fs;matchGain=1;dryPower=wetPower=0;clearLine();for(auto&v:scope)v=0;cursor=0;bank.init();input=align={};for(auto&h:down)h={};for(auto& b:lane)b.reset(int(fs*.11f)+8);
 for(auto& a:split)a[0]=a[1]=0;for(int c=0;c<2;c++)pre[c]=post[c]=dc[c]=bass[c]=treble[c]=air[c]=0;
 prev=-1;det=0;gr=1;solo=-1;peak=0;reduction=0;for(auto&m:meters)m=0;}
 void process(float*l,float*r,int n,const float*v,float=0){
 int mode=int(v[Type]),num=int(v[Bands]),o=mode==1?Inst:Master,only=solo.load();if(only>=num)only=-1;
 auto pole=[&](float f){return 1-expf(-6.2831853f*f/(sr*4));};
 float airAttack=1-expf(-1250/sr),airRelease=1-expf(-14/sr);float airPole=1-expf(-52778/sr),gi=1,go=1,goStep=0,tapeDrive=1,lf=0,hf=0;float onStep=1.f/(.004f*4*sr),styleStep=1.f/(.008f*4*sr);float sm=pole(75),pk=0,red=0,mx[6]={},cut[5]={},hp=pole(9),top=pole(8000),slow=pole(180),tone=pole(1800);
 bool fresh=prev!=mode;if(fresh||num!=prevBands){for(auto& b:lane)b.filled=0;prevBands=num;}
 if(fresh){clearLine();for(auto& b:lane){b.clearLine();b.style=b.prevStyle=-1;b.env=0;for(int i=0;i<2;i++)b.mem[i]=b.dc[i]=b.smooth[i]=0;}
 for(auto& s:split)s[0]=s[1]=0;
 for(int i=0;i<2;i++)pre[i]=post[i]=bass[i]=treble[i]=dc[i]=0;
 std::copy(v,v+Count,p.begin());prev=mode;gr=1;det=0;}
 float attack=pole(8),rel=pole(160/v[Master+Recovery]);
 const bool equal=v[Match]>.5f;const float powerRate=1-expf(-2.5f/sr),matchRate=1-expf(-6.f/sr);
 const int color=int(v[Master+Kind]);const float arv[air::Count]={0,v[Air]*.12f,0,0}; // Air 100% = 12 dB de High Air
 float speed[]={.74f,1,1.5f};float ips=speed[int(v[o+Speed])],safe=pole(1900*ips),round=pole(4200*ips);
 const bool twin=twinned(l,r,n,num,mode);const int sides=twin?1:2;auto mirror=[](float*a){a[1]=a[0];};
 for(int i=0;i<n;i++){
 if(i%16==0){
 float s=1-expf(-125.f*std::min(16,n-i)/sr);
 auto smoothRange=[&](int start,int end){for(int j=start;j<end;j++)p[j]+=s*(v[j]-p[j]);};
 smoothRange(1,mode?Air:First+num*Stride);
 if(mode)smoothRange(o,mode==1?Master:Soft);
 p[Soft]+=s*(v[Soft]-p[Soft]);
 gi=dbgain(p[In]);{const float next=dbgain(p[Out]);go=outGain<0?next:outGain;goStep=(next-go)/std::min(16,n-i);outGain=next;} // Output anda a cada amostra
 if(mode){tapeDrive=dbgain(ease(p[o+Push],spec[o+Push].hi,p[Soft]))/ips;lf=dbgain(p[o+Bass])-1;hf=dbgain(p[o+Roll])-1;}
 if(!mode){
 float f=20;
 for(int j=0;j<num-1;j++){f=std::max(f,p[Split+j]);cut[j]=pole(f);}
 for(int j=0;j<num;j++){
 auto& b=lane[j];int a=First+j*Stride;
 if(b.style<0){b.prevStyle=b.style=int(v[a+Style]);b.active=v[a+On];b.morph=1;}
 if(b.morph>=1&&b.style!=int(v[a+Style])){b.prevStyle=b.style;b.style=int(v[a+Style]);b.morph=0;}
 b.drive=dbgain(ease(p[a+Drive],spec[a+Drive].hi,p[Soft]));b.mix=p[a+Blend]*.01f;b.level=dbgain(p[a+Level]);b.pan=.01f*p[a+Pan];b.tone=.085f*p[a+Tilt];
 b.feed=p[a+Feed]*.01f;b.delay=sr*4/p[a+Freq]-1;
 }}}
 Frame raw={l[i]*gi,(r?r[i]:l[i])*gi};int idx0=cursor.load(std::memory_order_relaxed);scope[idx0].store(.5f*(raw.l+raw.r),std::memory_order_relaxed);cursor.store((idx0+1)&2047,std::memory_order_relaxed);input.push(raw);align.push(raw);Frame dry=align.get(24),res;
 for(int k=0;k<4;k++){
 Frame a=bank.read(input,k);float x[]={a.l,a.r},out[2]={};
 if(mode==0){
 const __m128 vx=_mm_setr_ps(x[0],x[1],0,0);__m128 vrest=vx,vout=_mm_setzero_ps();auto two=[](const float*v){return _mm_castsi128_ps(_mm_loadl_epi64((const __m128i*)v));};auto keep=[](float*v,__m128 a){_mm_storel_epi64((__m128i*)v,_mm_castps_si128(a));};auto k1=[](float v){return _mm_set1_ps(v);};
 for(int j=0;j<num;j++){
 auto& b=lane[j];int id=First+j*Stride;
 float q[2];__m128 next=_mm_setzero_ps();if(j<num-1){auto*z=split[j];const __m128 was=two(z),now=_mm_add_ps(was,_mm_mul_ps(k1(cut[j]),_mm_sub_ps(vx,was)));keep(z,now);next=_mm_sub_ps(vx,now);}const __m128 vq=_mm_sub_ps(vrest,next);vrest=next;keep(q,vq);
 float m=std::max(fabsf(q[0]),fabsf(q[1]));mx[j]=std::max(mx[j],m);
 b.env+=(m-b.env)*(m>b.env?sm:poleSlow());
 float dyn=.01f*p[id+Dyn],gain=dyn>0?1/(1+dyn*3*std::max(0.f,b.env-.12f)):1+dyn*std::max(0.f,1-12*b.env);
 if(b.morph<1)b.morph=std::min(1.f,b.morph+styleStep);
 if(b.active!=v[id+On])b.active+=std::clamp(v[id+On]-b.active,-onStep,onStep);
 float frac=b.delay-int(b.delay);int idx=b.pos-int(b.delay);if(idx<0)idx+=int(b.echo.size());Frame old=b.feed>0&&b.filled>=unsigned(b.delay)?b.echo[idx]:Frame{},send;if(b.feed>0&&b.filled>unsigned(b.delay)){auto last=b.echo[idx?idx-1:int(b.echo.size())-1];old=old*(1-frac)+last*frac;}if(b.filled<b.echo.size())++b.filled;
 if(b.morph==1){
 const __m128 z=_mm_add_ps(_mm_mul_ps(vq,k1(gain)),_mm_mul_ps(k1(b.feed),_mm_setr_ps(old.l,old.r,0,0))),was=two(b.z1),half=two(b.half);
 const __m128 c4=b.bend4(b.style,_mm_movelh_ps(_mm_mul_ps(k1(.5f),_mm_add_ps(was,z)),was),twin);keep(b.half,c4);
 __m128 delta=_mm_add_ps(_mm_mul_ps(k1(.25f),_mm_add_ps(half,c4)),_mm_mul_ps(k1(.5f),_mm_movehl_ps(c4,c4)));
 __m128 sm2=two(b.smooth);sm2=_mm_add_ps(sm2,_mm_mul_ps(k1(round),_mm_sub_ps(delta,sm2)));keep(b.smooth,sm2);if(b.style==3)delta=sm2;else if(b.style==2)delta=_mm_mul_ps(k1(.5f),_mm_add_ps(delta,sm2));
 const __m128 clean=two(b.q1);keep(b.z2,was);keep(b.z1,z);keep(b.q1,vq);
 __m128 dcv=two(b.dc);dcv=_mm_add_ps(dcv,_mm_mul_ps(k1(hp),_mm_sub_ps(delta,dcv)));keep(b.dc,dcv);__m128 wet=_mm_sub_ps(_mm_add_ps(was,delta),dcv);
 float sent[2];keep(sent,_mm_min_ps(_mm_max_ps(wet,k1(-1)),k1(1)));send={sent[0],sent[1]};
 __m128 mm=two(b.mem);mm=_mm_add_ps(mm,_mm_mul_ps(k1(tone),_mm_sub_ps(wet,mm)));keep(b.mem,mm);wet=_mm_add_ps(wet,_mm_mul_ps(k1(b.tone),_mm_sub_ps(wet,_mm_mul_ps(k1(2),mm))));
 if(only<0||only==j){__m128 y=_mm_mul_ps(_mm_mul_ps(_mm_add_ps(clean,_mm_mul_ps(k1(b.mix),_mm_sub_ps(wet,clean))),k1(b.level)),_mm_setr_ps(1-std::max(0.f,b.pan),1-std::max(0.f,-b.pan),0,0));if(b.active!=1)y=_mm_add_ps(clean,_mm_mul_ps(k1(b.active),_mm_sub_ps(y,clean)));vout=_mm_add_ps(vout,y);}
 }else{
 Frame add;auto place=[&](int c,float clean,float wet){float y=(clean+b.mix*(wet-clean))*b.level*(1-std::max(0.f,c?-b.pan:b.pan));
 if(only<0||only==j)(c?add.r:add.l)+=b.active==1?y:clean+b.active*(y-clean);}; for(int c=0;c<sides;c++){
 float z=q[c]*gain+b.feed*(c?old.r:old.l);
 float delta;
 {float hold=b.smooth[c],from=b.filter(b.prevStyle,b.average(b.prevStyle,z,c,false),c,round);b.smooth[c]=hold;
 float to=b.filter(b.style,b.average(b.style,z,c,false),c,round);float f=b.morph*b.morph*(3-2*b.morph);delta=from+f*(to-from);
 b.half[c]=b.bend(b.style,.5f*(b.z1[c]+z));}
 const float was=b.z1[c],clean=b.q1[c];b.z2[c]=was;b.z1[c]=z;b.q1[c]=q[c];
 b.dc[c]+=hp*(delta-b.dc[c]);float wet=was+delta-b.dc[c];
 (c?send.r:send.l)=std::clamp(wet,-1.f,1.f);
 b.mem[c]+=tone*(wet-b.mem[c]);wet+=b.tone*(wet-2*b.mem[c]);
 place(c,clean,wet);if(twin)place(1,clean,wet);
 }
 if(twin){send.r=send.l;b.pairs(mirror);}vout=_mm_add_ps(vout,_mm_setr_ps(add.l,add.r,0,0));
 }
 if(std::memcmp(&send.l,&send.r,4))b.wide=int(b.echo.size());
 if(b.wide)--b.wide;
 b.echo[b.pos]=send;if(++b.pos==int(b.echo.size()))b.pos=0;
 }
 keep(out,vout);
 }else{
 float level=a.peak();det+=(level-det)*(level>det?attack:rel);
 float target=mode==2?1/(1+std::max(0.f,det-.125f)*p[Master+Glue]*.006f):1;
 gr+=(target-gr)*(target<gr?attack:rel);red=std::max(red,1-gr);
 float g=tapeDrive,protect=mode==1?.42f:.84f,bias=p[o+Bias]*.003f;
 float oddAmount=p[o+Tape]*.01f,evenAmount=oddAmount*4*bias;
 if(mode==2){float h=.0062f*p[Master+Harm];oddAmount+=h*(color==0?0.f:color==1?1.f:.5f);evenAmount+=h*(color==0?1.f:color==1?0.f:.65f);}
 auto bend=[&](float z){float t=z*g,u=t*t;return oddAmount*(tanhf(t)/g-z)+evenAmount*.25f*u/(1+u)/g;};
 for(int c=0;c<sides;c++){
 bass[c]+=slow*(x[c]-bass[c]);float y=(x[c]+lf*bass[c])*(mode==2?gr:1);
 pre[c]+=safe*(y-pre[c]);float z=y+protect*(pre[c]-y);
 float now=bend(.5f*(t1[c]+z)),delta=.25f*(half[c]+now)+.5f*bend(t1[c]);half[c]=now;t1[c]=z;std::swap(y,y1[c]);
 post[c]+=round*(delta-post[c]);delta+=protect*(post[c]-delta);dc[c]+=hp*(delta-dc[c]);y+=delta-dc[c];
 treble[c]+=top*(y-treble[c]);out[c]=y+hf*(y-treble[c]);
 }
 if(twin){out[1]=out[0];pairs(mirror);}}
 down[k].push({out[0]-x1[0],out[1]-x1[1]});x1[0]=x[0];x1[1]=x[1];res=res+bank.write(down[k],k-1)*.25f;
 }
 // Reduce extra brightness on strong high-frequency peaks, with stereo linking.
 Frame coloured=dry+res;
 float lift=0;
 if(!mode&&v[HighAir]>.5f){float x=coloured.l,y=coloured.r;ar.process(&x,&y,1,arv);coloured={x,y};}
 else if(!mode){
 air[0]+=airPole*(coloured.l-air[0]);air[1]+=airPole*(coloured.r-air[1]);
 float hfPeak=std::max(std::abs(coloured.l-air[0]),std::abs(coloured.r-air[1]));
 airEnv+=(hfPeak-airEnv)*(hfPeak>airEnv?airAttack:airRelease);
 lift=.011f*p[Air]/(1+10*std::max(0.f,airEnv-.02f));}
 float wetOut[]={coloured.l+lift*(coloured.l-air[0]),coloured.r+lift*(coloured.r-air[1])};
 // Volume igual: compara a energia de entrada e saida em ~0,4 s e corrige devagar, sem seguir a dinamica.
 if(only<0){dryPower+=powerRate*(double(dry.l)*dry.l+double(dry.r)*dry.r-dryPower);wetPower+=powerRate*(double(wetOut[0])*wetOut[0]+double(wetOut[1])*wetOut[1]-wetPower);}
 if(equal){if(dryPower>2e-8&&wetPower>2e-9)matchGain+=matchRate*(std::clamp(float(std::sqrt(dryPower/wetPower)),.1f,10.f)-matchGain);}
 else if(matchGain!=1){matchGain+=4*matchRate*(1-matchGain);if(std::abs(matchGain-1)<1e-5f)matchGain=1;}
 for(int c=0;c<2;c++){
 float d=c?dry.r:dry.l,y=wetOut[c]*matchGain;
 float z=go*(d+((!mode&&only>=0)?1.f:p[Mix]*.01f)*(y-d));pk=std::max(pk,fabsf(z));if(!c||r)(c?r:l)[i]=z;if(c)go+=goStep;
 }
 }
 float fall=expf(-7*n/sr);peak=std::max(pk,peak.load()*fall);reduction=std::max(red,reduction.load()*fall);for(int j=0;j<6;j++)meters[j]=std::max(mx[j],meters[j].load()*fall);
 }
 float poleSlow()const{return 2.5f/sr;}
 float outGain=-1;
};
}
