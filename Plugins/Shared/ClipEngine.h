// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <atomic>
#include <array>
#include <cstdint>
#include "Resample.h"
namespace ox {
#ifdef CLIP_ONLY
constexpr bool solo=true;
#else
constexpr bool solo=false;
#endif
constexpr auto title=solo?"Onyx Prisma Clip 1":"Onyx Prisma Limit 1";
constexpr const char* curves[]={"Silk","Classic","Warm","Sine","Edge","Hard","Custom","Tape"};
constexpr float headroom[]={.64f,.43f,.32f,.22f,.11f,0.f,.8f,.64f};
inline float room(float threshold,int mode){return std::min(1.f-threshold,threshold*headroom[mode]);}
// Monotone cubic knee. Heights are percentages of available headroom.
struct Knots {
 float y[4],m[4];
 Knots(float a=25,float b=45,float c=60){
 y[0]=0;y[1]=std::clamp(a*.01f,0.f,.41666f);y[2]=std::clamp(b*.01f,y[1],.83333f);y[3]=std::clamp(c*.01f,y[2],1.f);
 m[0]=std::min(1.25f,9*y[1]);m[3]=0;
 for(int i=1;i<3;i++){float l=y[i]-y[i-1],r=y[i+1]-y[i];m[i]=6*l*r/(l+r+1.e-12f);}
 }
 float map(float u)const{
 if(u>=1)return y[3];
 int i=int(u*3);float t=u*3-i;
 return y[i]+(y[i+1]-y[i])*t*t*(3-2*t)+t*(1-t)*((1-t)*m[i]-t*m[i+1])/3;
 }
};
inline float dobra(float x,float threshold,float h,int mode,const Knots& knots){
 float a=std::abs(x);if(a<=threshold)return x;
 if(h<.00001f)return std::copysign(threshold,x);
 float u=(a-threshold)/h,t=1;
 switch(mode){
 case 7:{
 // Gentle onset: fifth-order departure from linear, asymptotic ceiling.
 float z=std::min(100.f,u);t=z/std::sqrt(std::sqrt(1+z*z*z*z));break;}
 case 6:t=knots.map(u*.8f);break;
 case 0:t=u/std::sqrt(1+u*u);break;
 case 1:t=std::tanh(u);break;
 case 2:t=1-std::exp(-u);break;
 case 3:t=std::sin(std::min(1.57079633f,u));break;
 case 4:t=u>=1.5f?1:u-(4.f/27)*u*u*u;break;
 }
 return std::copysign(threshold+h*t,x);
}
// Lei antiga: a curva sobe acima do threshold, ate threshold mais a folga, e com o threshold em 0 dB todas viram Hard.
inline float shape(float x,float threshold,int mode,const Knots& knots=Knots()){return dobra(x,threshold,room(threshold,mode),mode,knots);}
// Lei 2.2: o threshold e o teto. A curva comeca abaixo dele, no mesmo formato de antes, e Hardness leva o comeco ate o teto.
// Classic comeca do zero: o Hardness diz quanto da curva e reta antes do teto.
inline float comeco(int mode,float hard){const float s=mode==1?0.f:1/(1+headroom[mode]);return s+(1-s)*hard;}
inline float teto(float x,float threshold,int mode,const Knots& knots,float hard){const float a=threshold*comeco(mode,hard);return dobra(x,a,threshold-a,mode,knots);}

enum {Boost,Ceil,Look,Atk,Rel,Clip,Drive,Threshold,TP,OS,Style,Curve,Protect,Up,Dither,NodeA,NodeB,NodeC,Wet,Hardness,Route,LinkA,LinkR,Emphasis,TargetLU,More,Pure,Voicing,N};
struct Spec{const char* name;float min,max,init,step;};
constexpr Spec spec[]={{"Gain",-24,36,0,.1},{"Output",-18,0,0,.1},{"Lookahead",0,10,1,.1},{"Attack",0,10,1,.1},{"Release",5,600,120,1},{"Soft Clip",0,1,solo?1.f:0.f,1},{"Drive",0,24,0,.1},{"Threshold",-36,0,0,.1},{"True Peak",0,1,1,1},{"Oversampling",0,2,2,1},{"Style",0,7,0,1},{"Curve",0,7,1,1},{"Protect",0,100,0,1},{"Upward",0,12,0,.1},{"Dither",0,3,0,1},{"Node A",0,41,25,1},{"Node B",0,83,45,1},{"Node C",0,100,60,1},{"Mix",0,100,100,1},{"Hardness",0,100,50,1},{"Channels",0,3,0,1},{"Peak link",0,100,100,1},{"Release link",0,100,100,1},{"Transient",0,100,0,1},{"LUFS target",-24,-5,-12,.5},{"More Volume",0,1,solo?0.f:1.f,1},{"Pure",0,1,solo?0.f:1.f,1},{"Voicing",0,1,1,1}};
// Projeto de antes da 2.2 sem algum destes valores: o padrao daquela epoca.
inline float legacy(int i){return i==Threshold?-3.f:i==Curve?7.f:i==Protect?75.f:i==Hardness||i==Voicing||i==More||i==Pure?0.f:spec[i].init;}
constexpr const char* routing[]={"Stereo","M + S","Mid","Side"};
// More Volume, lei 2.2: cada estilo tem a volta do ganho rapido e a entrada do ganho lento, em ms. Com um tempo so (5 e 500, os do Clean e da
// lei antiga) os oito estilos soavam quase iguais nesse modo.
struct Tempos{float volta,entrada;};
constexpr Tempos tempos[]={{5,500},{12,900},{30,160},{2.5f,1200},{18,130},{8,350},{45,110},{3.5f,700}};
constexpr const char* styles[]={"Clean","Punch","Smooth","Fast","Dense","Adaptive","Bass","Open"};
constexpr const char* depths[]={"Off","16 bit","20 bit","24 bit"};
inline float amp(float d){return std::pow(10.f,.05f*d);}
inline float db(float x){return 20*std::log10(std::max(1.e-6f,x));}
struct Filter{
 double b0,b1,b2,a1,a2,z[2][2]={};
 void init(double fs,bool shelf){
 double f=shelf?1681.974450955533:38.13547087602444,q=shelf?.7071752369554196:.5003270373238773;
 double k=tan(3.14159265358979*f/fs),h=pow(10.,3.999843853973347/20),m=pow(h,.4996667741545416),d=1+k/q+k*k;
 a1=2*(k*k-1)/d;a2=(1-k/q+k*k)/d;
 if(shelf){b0=(h+m*k/q+k*k)/d;b1=2*(k*k-h)/d;b2=(h-m*k/q+k*k)/d;}else{b0=b2=1;b1=-2;}
 }
 double run(double x,int c){double y=b0*x+z[c][0];z[c][0]=b1*x-a1*y+z[c][1];z[c][1]=b2*x-a2*y;return y;}
};
struct Loud{
 Filter high,hp;double momentEnergy=0,acc=0,blocks[30]={},sum=0,hist[1000]={};uint64_t bins[1000]={},total=0;
 int len=4800,n=0,pos=0,used=0;float moment=-120,shortL=-120,integrated=-120;
 void init(float sr){*this=Loud{};len=std::max(1,int(sr*.1f+.5f));high.init(sr,true);hp.init(sr,false);}
 static float lu(double p){return float(-.691+10*log10(std::max(1.e-12,p)));}
 void tick(Frame x,bool stereo){
 double a=hp.run(high.run(x.l,0),0),b=stereo?hp.run(high.run(x.r,1),1):0;
 acc+=a*a+b*b;if(++n<len)return;
 blocks[pos]=acc/n;pos=(pos+1)%30;n=0;acc=0;used=std::min(30,used+1);double e=0;
 for(int i=1;i<=used;i++){e+=blocks[(pos+30-i)%30];if(i==4){momentEnergy=e*.25;moment=lu(momentEnergy);}}
 if(used==30)shortL=lu(e/30);
 if(used<4||moment< -70)return;
 int idx=std::clamp(int((moment+70)*10),0,999);double val=momentEnergy;
 sum+=val;total++;bins[idx]++;hist[idx]+=val;
 // Treat only the boundary bin specially, using its measured mean.
 double boundary=(lu(sum/total)+60)*10;
 int start=std::clamp(int(boundary),0,999);
 if(boundary>0&&bins[start]&&lu(hist[start]/bins[start])<lu(sum/total)-10)++start;double power=0;uint64_t count=0;
 for(int j=start;j<1000;j++){power+=hist[j];count+=bins[j];}
 if(count)integrated=lu(power/count);
 }
};
struct Queue {
 struct Entry{int64_t time;float value;};std::vector<Entry> q;int front=0,end=0;int64_t time=0;
 void clear(){front=end=0;time=0;}
 void init(int n){q.resize(n+4);clear();}
 float push(float x,int span){int n=int(q.size());while(front!=end&&q[front].time<time-span)front=(front+1)%n;
 while(front!=end){int k=end?end-1:n-1;if(q[k].value>x)break;end=k;}
 q[end]={time++,x};end=(end+1)%n;return q[front].value;}
};
struct Bar{std::atomic<float> in{0},out{0},gr{0};};
struct Meter{
 std::atomic<float> driven{0},bent{0};Bar bars[800];std::atomic<int> head{0};std::atomic<float> l{0},r{0},tp{0},gr{0},clip{0},m{-120},s{-120},i{-120};
 std::atomic<int> audition{0},learn{0};
 std::atomic<float> seconds{0},measured{-120},matchDb{0};
 std::atomic<bool> reset{false},delta{false};
};
struct Engine {
 Halfway halfBefore,halfAfter;int quietFor=0,loudFor=0;float young=1;float longG[3]={1,1,1},quickG[3]={1,1,1};
 Bank bank;History input,down[4],before,after;Queue maxima,guard,sideQ[2];Loud loud,source,probe;
 int elapsed=0,hushHold=0;
 float smoothWet=1,smoothDry=1,wet=1,hard=0,lei=1,emph=0,fast=0,slow=0,sideGain[2]={1,1},link=1,matchDb=0,matchWet=0,matchDry=0;
 void stopListening(){meter.delta=false;meter.audition=0;monitor=matchWet=matchDry=0;}Meter meter;
 std::vector<Frame> linear,delay;std::vector<float> aligned;int posIn=0;int w=0,D=0,latency=0,os=0;float sr=48000,gain=1,safe=1,inputGain=1,drive=1,clipMix=0,soft=.55f;
 int lastMode=-1;bool switching=false;float refPeak=0,pre=0,post=0,weights[8]={};float hush=1,ease[5]={1,1,1,1,1};int easeAt=0;int samples=0;float pkL=0,pkR=0,pkTP=0,pkIn=0,red=0,clipped=0;bool first=true,wasLocked=false;
 std::vector<Frame> reference;int refpos=0,hold=0;
 float tapeGain=1,colour[2]={},tone[2]={};
 // Tape-inspired colour. Only the nonlinear residual goes through the two filters.
 void tape(float x,int ch,float filter,float threshold){
 float z=x/threshold;
 float residual=.022f*threshold*(std::tanh(.88f*z)/.88f-z);
 colour[ch]+=filter*(residual-colour[ch]);tone[ch]+=filter*(colour[ch]-tone[ch]);
 }
 // A curva e avaliada em 4 pontos por trecho (16x em 4x, 8x em 2x, 4x em 1x) e suavizada por um triangulo.
 // O resultado sai um ponto atrasado; o decimador compensa, e a latencia informada nao muda.
 History curve[4];Frame held;float rising[2]={},past[2]={},roofGain=1;int roofHold=0;
 void clearLine(){for(auto& c:curve)c={};held=Frame{};rising[0]=rising[1]=past[0]=past[1]=0;roofGain=1;roofHold=0;}
 float envelope=0,upEnv=0,upGain=1,protection=0,monitor=0,sustain=0,bass=0;
 float nodes[3]={25,45,60};
 uint32_t seed=0x384916d1u;
 float random01(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return (seed>>8)*(1.f/16777216.f);}
 float quant(float x,int bits,float ceiling){
 float scale=float(1u<<(bits-1)),cap=std::min(scale-1,std::floor(ceiling*scale));
 double n1=random01(),n2=random01();
 return float(std::clamp(std::round(double(x)*scale+n1-n2),-double(cap),double(cap))/scale);
 }
 void init(float fs){
 sr=fs;clearLine();elapsed=hushHold=0;smoothWet=smoothDry=1;wasLocked=false;meter.l=meter.r=meter.gr=0;meter.head=0;for(auto& bar:meter.bars)bar.in=bar.out=bar.gr=0;meter.learn=0;meter.seconds=0;meter.measured=-120;
 sideGain[0]=sideGain[1]=1;link=1;emph=fast=slow=matchDb=0;stopListening();source.init(sr);probe.init(sr);D=int(std::ceil(fs*.010));latency=solo?24:D+24+28;
 tapeGain=1;colour[0]=colour[1]=tone[0]=tone[1]=0;reference.assign(latency,{});refpos=hold=0;envelope=upEnv=monitor=sustain=bass=0;upGain=1;
 delay.assign(4*(D+1),{});if(!solo)linear.assign(delay.size(),{});aligned.assign(D+40,0);posIn=0;const int room=4*D+int(4*fs*.011f);maxima.init(room);for(auto& q:sideQ)q.init(room);guard.init(40);loud.init(sr);bank.init();input=before=after={};halfBefore.clear();halfAfter.clear();quietFor=loudFor=0;young=1;for(auto& b:down)b={};
 refPeak=pre=post=0;meter.driven=meter.bent=meter.clip=0;gain=safe=hush=1;std::fill_n(ease,5,1.f);easeAt=0;first=true;std::fill_n(longG,3,1.f);std::fill_n(quickG,3,1.f);os=w=samples=0;pkL=pkR=pkTP=pkIn=red=clipped=0;meter.reset=true;
 }
 void process(float* l,float* r,int n,const float* v){
 int f=1<<int(v[OS]),style=int(v[Style]);bool tp=v[TP]>.5f;
 if(f!=os){os=f;clearLine();maxima.clear();for(auto& q:sideQ)q.clear();}
 float ceiling=amp(v[Ceil]),target=amp(v[Boost]),drv=amp(v[Drive]),amount=amp(v[Threshold]);
 const bool locked=v[LinkA]==100&&v[LinkR]==100&&link>.9999f;
 int length=D*f,ahead=std::min(length,int(.001f*sr*f*(v[More]>.5f?std::max(6.f,v[Look]):v[Look])+.5f));
 // "Mais volume": um ganho lento segura o trecho sustentado e um rapido segura so os picos, que assim nao abaixam o resto.
 // "Limpo": segura a reducao por 10 ms depois do pico, mais que meia onda de 50 Hz. Sem isso o ganho sobe e desce dentro de cada ciclo do grave e distorce.
 const bool pure=v[Pure]>.5f;const int span=ahead+(pure?int(.010f*sr*f):0),calmHold=int(.010f*sr);
 const bool more=v[More]>.5f;const Tempos passo=tempos[v[Voicing]>.5f?style:0];const float longAttack=1-std::exp(-1000/(sr*f*passo.entrada)),quickBack=1-std::exp(-1000/(sr*f*passo.volta));
 auto stages=[&](int c,float want,float att,float rec){longG[c]+=(want-longG[c])*std::min(1.f,want<longG[c]?longAttack:rec);const float rest=std::min(1.f,want/longG[c]);quickG[c]+=(rest-quickG[c])*std::min(1.f,rest<quickG[c]?att:quickBack);return longG[c]*quickG[c];};
 float attack=1-std::exp(-1000/(sr*f*std::max(.01f,v[Atk])*(style==1?1.6f:style==2?.65f:1.f)));
 float release=1-std::exp(-1000/(sr*f*v[Rel])*(style==1?1.6f:style==2?.62f:1.f));
 float speed=1-std::exp(-300/sr),returnSpeed=1-std::exp(-15/sr);
 int bits[]={0,16,20,24};int depth=bits[int(v[Dither])];
 const bool listen=meter.delta.load();const float roofRate=1-std::exp(-200.f/sr);
 int compare=listen?0:meter.audition.load();
 int route=r?int(v[Route]):0;
 float relLink=.01f*v[LinkR],attLink=.01f*v[LinkA];
 float blendRate=1-std::exp(-20.f/sr);
 if(!solo&&meter.learn.load()==1){probe.init(sr);elapsed=0;meter.seconds=0;meter.learn=2;}
 if(!solo&&source.shortL> -65&&loud.shortL> -65)matchDb=std::clamp(source.shortL-loud.shortL,-18.f,18.f);
 float wetTrim=amp(std::min(0.f,matchDb)),dryTrim=amp(std::min(0.f,-matchDb));meter.matchDb=matchDb;
 
 float relax=std::exp(-1.f/(sr*.115f)),envFast=1-std::exp(-500/sr),envSlow=1-std::exp(-12/sr);
 float inv=1.f/(sr*f),smoothSustain=1-std::exp(-25*inv),low=1-std::exp(-754*inv);
 float colourLP=1-std::exp(-28274.334f/(sr*f));float tapeAttack=1-std::exp(-18511.8f/sr);float tapeRelease=1-std::exp(-120.f/sr);int mode=int(v[Curve]);if(first){lastMode=mode;switching=false;wet=.01f*v[Wet];hard=.01f*v[Hardness];lei=v[Voicing];link=attLink;protection=v[Protect]*.01f;for(int k=0;k<3;k++)nodes[k]=v[NodeA+k];for(int c=0;c<8;c++)weights[c]=c==mode;inputGain=target;clipMix=v[Clip];drive=drv;soft=amount;first=false;}
 if(meter.reset.exchange(false)){source.init(sr);matchDb=0;loud.init(sr);pkTP=0;meter.tp=0;meter.m=meter.s=meter.i=-120;}
 for(int j=0;j<n;j++){
 inputGain+=speed*(target-inputGain);drive+=speed*(drv-drive);soft+=speed*(amount-soft);clipMix+=speed*(v[Clip]-clipMix);if(std::abs(v[Clip]-clipMix)<.00001f)clipMix=v[Clip];
 Frame raw={l[j],r?r[j]:l[j]};input.push(raw);Frame dry=reference[refpos];reference[refpos]=raw;refpos=(refpos+1)%latency;
 for(int k=0;k<3;k++)nodes[k]+=speed*(v[NodeA+k]-nodes[k]);
 Knots knots(nodes[0],nodes[1],nodes[2]);
 protection+=speed*(.01f*v[Protect]-protection);
 wet+=speed*(v[Wet]*.01f-wet);hard+=speed*(v[Hardness]*.01f-hard);lei+=speed*(v[Voicing]-lei);if(std::abs(lei-v[Voicing])<.00005f)lei=v[Voicing];
 if(std::abs(wet-.01f*v[Wet])<.00005f)wet=.01f*v[Wet];
 auto encode=[route](Frame z){return route?Frame{.5f*(z.l+z.r),.5f*(z.l-z.r)}:z;};
 auto selected=[route](Frame z){return route==2?std::abs(z.l):route==3?std::abs(z.r):z.peak();};
 float incomingPeak=selected(encode(raw))*drive;
 if(incomingPeak>=envelope){envelope=incomingPeak;hold=int(sr*.014f);}
 else if(hold>0)--hold;
 else envelope=std::max(incomingPeak,envelope*relax);
 // Linked peak control reduces sustained waveform flattening. The nonlinear stage still catches transients.
 float preGain=1-protection*std::max(0.f,1-soft/std::max(soft,envelope));
 
 if(weights[mode]!=1.f||lastMode!=mode||switching){switching=false;lastMode=mode;for(int c=0;c<8;c++){float targetWeight=c==mode;weights[c]+=speed*(targetWeight-weights[c]);if(std::abs(targetWeight-weights[c])<.00005f)weights[c]=targetWeight;else switching=true;}}
 // Compress excess level in dB, softening the gain movement ahead of the delayed audio.
 float tapeWanted=weights[7]>0&&clipMix>0&&envelope>soft?std::pow(soft/std::max(soft,envelope),protection):preGain;
 tapeGain+=(tapeWanted-tapeGain)*(tapeWanted<tapeGain?tapeAttack:tapeRelease);
 Frame mixed;float incoming=0;
 for(int k=0;k<f;k++){
 int p=k*4/f;Frame fresh=bank.read(input,p),x=fresh;const int lag=solo||f==4?4/f:0;if(lag){x=held;held=fresh;}Frame bend;
 int stride=4/f;Frame original=x;
 if(clipMix>0&&wet>0){
 Frame domain=encode(x);Frame boosted=domain*drive,shaped;
 if(weights[7]>0){tape(boosted.l*tapeGain,0,colourLP,soft);tape(boosted.r*tapeGain,1,colourLP,soft);}
 else{colour[0]=colour[1]=tone[0]=tone[1]=0;}
 float curved=0;if(switching)for(int c=0;c<7;c++)curved+=weights[c];else curved=mode==7?0.f:1.f;
 const float taped=switching?weights[7]:mode==7?1.f:0.f,duro=hard*(1-lei),linearGain=(1-duro)*(taped*tapeGain+curved*preGain)+duro*preGain;
 auto residue=[&](float z,int c){
 float g=z*preGain,y=0;
 auto curva=[&](float a,int i){return lei>=1?teto(a,soft,i,knots,hard):lei<=0?shape(a,soft,i,knots):lei*teto(a,soft,i,knots,hard)+(1-lei)*shape(a,soft,i,knots);};
 if(!switching)y=mode==7?curva(z*tapeGain+tone[c],7):curva(g,mode);
 else{if(weights[7]>0)y=weights[7]*curva(z*tapeGain+tone[c],7);for(int i=0;i<7;i++)if(weights[i]>0)y+=weights[i]*curva(g,i);}
 if(duro>0)y+=duro*(std::clamp(g,-soft,soft)-y);
 return y-z*linearGain;};
 if(lag){Frame next=encode(fresh)*drive;
 for(int c=0;c<2;c++){
 float a=c?boosted.r:boosted.l,b=c?next.r:next.l,d=.25f*(b-a),bow=f==4?0.f:.03125f*(b-2*a+past[c]);past[c]=a; // em 1x/2x o trecho e uma parabola, nao uma reta
 float r1=residue(a+d-3*bow,c),r2=residue(a+2*d-4*bow,c),r3=residue(a+3*d-3*bow,c);
 (c?shaped.r:shaped.l)=a*linearGain+.0625f*(rising[c]+4*residue(a,c)+3*r1+2*r2+r3);rising[c]=r1+2*r2+3*r3;}
 }else shaped=Frame{boosted.l*linearGain+residue(boosted.l,0),boosted.r*linearGain+residue(boosted.r,1)};
 if(solo&&f<4){bend=(shaped+boosted*-linearGain)*(wet*clipMix);if(route==2)bend.r=0;if(route==3)bend.l=0;if(route)bend={bend.l+bend.r,bend.l-bend.r};}
 float px=selected(boosted);
 pre=std::max(pre,px);
 // Effective reduction versus the same parallel blend with linear drive.
 float linearPeak=selected(domain)*(1+wet*clipMix*(drive-1));
 float mix=wet*clipMix;
 Frame processed=domain*(1-mix)+shaped*mix;
 if(route==2)processed.r=domain.r;
 if(route==3)processed.l=domain.l;
 refPeak=std::max(refPeak,linearPeak);
 post=std::max(post,selected(processed));
 x=route?Frame{processed.l+processed.r,processed.l-processed.r}:processed;
 }else{rising[0]=rising[1]=0;pre=std::max(pre,x.peak()*drive);post=std::max(post,x.peak());}
 if(solo){
   // Only reconstruct the nonlinear residual. The dry path remains sample exact.
   x=Frame{x.l-original.l,x.r-original.r};
   for(int u=0;u<stride;u++)down[p+u].push(x);
   mixed=mixed+bank.write(down[p],p-lag)*(1.f/f);if(f<4){curve[p].push(bend);mixed=mixed+bank.flatten(curve[p],f,p)*(1.f/f);}continue;
 }
 if(k==0){
 float e=x.peak();
 fast+=(e-fast)*(e>fast?envFast:envSlow*4);
 slow+=(e-slow)*(e>slow?envSlow*2:envSlow);
 float onset=std::clamp((fast-slow)/(fast+.0005f),0.f,1.f);
 emph+=envFast*(v[Emphasis]*.01f*onset-emph);
 upEnv+=(e-upEnv)*(e>upEnv?envFast:envSlow);
 if(v[Up]>0){float level=db(upEnv),quiet=std::clamp((-18-level)/24.f,0.f,1.f)*std::clamp((level+70)/15.f,0.f,1.f);
 float desired=amp(v[Up]*quiet);
 upGain+=(desired-upGain)*(desired<upGain?envFast:envSlow);}else upGain+=envSlow*(1-upGain);
 }
 x=x*(inputGain*upGain*(1+.41254f*emph));
 incoming=std::max(incoming,x.peak());
 for(int u=0;u<stride;u++){delay[w+u]=x;linear[w+u]=original;}
 int size=int(delay.size()),read=(w+size-4*D)%size;Frame now=delay[read];w=(w+stride)%size;
 Frame aheadFrame=delay[(read+ahead*stride)%size];
 float future=maxima.push(aheadFrame.peak(),span);
 float independent[2]={future,future};
 if(!locked){independent[0]=sideQ[0].push(std::abs(aheadFrame.l),span);independent[1]=sideQ[1].push(std::abs(aheadFrame.r),span);}
 else if(!wasLocked){for(auto& q:sideQ){q.front=q.end=0;}}
 wasLocked=locked;
 float wanted=ceiling/std::max(ceiling,future);
 float att=attack,rec=release;
 sustain+=smoothSustain*(1-wanted-sustain);
 bass+=low*(.5f*(now.l+now.r)-bass);
 switch(style){
 case 3:att*=1.9f;rec*=2.4f;break;
 case 4:att*=1.4f;rec*=.82f/(1+3*sustain);break;
 case 5:rec*=std::clamp(2.3f-5*sustain,.45f,2.3f);att*=1+.6f*sustain;break;
 case 6:rec/=1+5*std::min(1.f,std::abs(bass)/ceiling);att*=.85f;break;
 case 7:att*=.48f;rec*=1.15f+std::min(1.f,std::abs(wanted-gain)*5);break;
 }
 bool reducing=wanted<gain;
 if(more)gain=stages(0,wanted,att,rec);else gain+=(wanted-gain)*std::min(1.f,reducing?att:rec);
 gain=std::min(gain,ceiling/std::max(ceiling,now.peak()));if(!more){longG[0]=gain;quickG[0]=1;}
 link+=std::min(1.f,inv*900)*((reducing?attLink:relLink)-link);
 Frame limited=now;
 if(locked){sideGain[0]=sideGain[1]=longG[1]=longG[2]=gain;quickG[1]=quickG[2]=1;limited=now*gain;red=std::max(red,1-gain);}
 else for(int c=0;c<2;c++){
   float g=ceiling/std::max(ceiling,independent[c]);
   auto& eg=sideGain[c];if(more)eg=stages(c+1,g,att,rec);else{eg+=(g-eg)*std::min(1.f,g<eg?att:rec);longG[c+1]=eg;quickG[c+1]=1;}
   float& sample=c?limited.r:limited.l;
   eg=std::min(eg,ceiling/std::max(ceiling,std::abs(sample)));
   float actual=link*gain+(1-link)*eg;
   red=std::max(red,1-actual);sample*=actual;
 }
 // Process only the difference through the decimator to preserve unaltered treble.
 limited=Frame{limited.l-linear[read].l,limited.r-linear[read].r};
 for(int u=0;u<stride;u++)down[p+u].push(limited);mixed=mixed+bank.write(down[p],p-lag)*(1.f/f);
 }
 if(!solo)mixed=reference[(refpos+27)%latency]+mixed;Frame out=solo?dry+mixed:mixed; if(solo&&clipMix==1&&wet==1&&route==0){float cap=soft;for(int c=0;c<8;c++)cap+=(1-lei)*room(soft,c)*(1-hard)*weights[c]*(c==6?knots.y[3]:1.f);if(lei>0)cap-=lei*soft*(1-comeco(6,hard))*(1-knots.y[3])*weights[6];
 // Reconstruction overshoot: hold the ceiling with gain instead of clipping at the base rate, which would alias.
 const float need=cap/std::max(cap,out.peak());if(need<=roofGain){roofGain=need;roofHold=int(sr*.0003f);}else if(roofHold>0)--roofHold;else roofGain+=roofRate*(std::min(1.f,need)-roofGain);
 roofGain=std::min(roofGain,need);if(roofGain>.99999f)roofGain=1;out=out*roofGain;out.l=std::clamp(out.l,-cap,cap);out.r=std::clamp(out.r,-cap,cap);}else roofGain=1; if(!solo){
 pkIn=std::max(pkIn,aligned[posIn]);aligned[posIn]=incoming;posIn=(posIn+1)%int(aligned.size());before.push(mixed);
 float mx=guard.push(tp?std::max(bank.truePeak(before),halfBefore.push(before,5.f)):before.get(12).peak(),32);
 float cap=tp?ceiling*.94406088f:ceiling;
 // Na saida do silencio o sensor ainda nao tem passado para medir: folga fixa, e mais .35 dB nos primeiros 50 ms de som.
 if(before.get(0).peak()<.01f*ceiling){if(++quietFor>=int(sr*.01f)){quietFor=int(sr*.01f);loudFor=0;young=1;}}else quietFor=0;
 if(quietFor<int(sr*.01f)){if(loudFor<int(sr*.05f))++loudFor;else young-=young*roofRate*.5f;}

 if(tp)cap*=(more?.985f:.992f)*(1-.0395f*young);
 float need=cap/std::max(cap,mx);if(pure&&need<=hush)hushHold=calmHold;hush=pure&&hushHold>0?std::min(need,hush):std::min(need,hush+returnSpeed*(1-hush));if(hushHold>0)--hushHold;
 // The detector looks four samples ahead: spread the gain step over them so the correction itself stays band limited.
 ease[easeAt]=hush;easeAt=(easeAt+1)%5;safe=.2f*(ease[0]+ease[1]+ease[2]+ease[3]+ease[4]);
 out=before.get(28)*safe;
 float trim=cap/std::max(cap,out.peak());out=out*trim;red=std::max(red,1-safe*trim);
 }
 if(!solo&&depth){out.l=quant(out.l,depth,ceiling);out.r=quant(out.r,depth,ceiling);}
 if(!solo){after.push(out);pkTP=std::max({pkTP,bank.truePeak(after),halfAfter.push(after,0)});loud.tick(out,r!=nullptr);}
 if(!solo){
 source.tick(dry,r!=nullptr);
 if(meter.learn.load(std::memory_order_relaxed)==2){
   probe.tick(out,r!=nullptr);++elapsed;
   if(elapsed>=int(sr*5)){meter.measured=probe.integrated;meter.learn=3;}
   else if(samples==0)meter.seconds=float(elapsed)/sr;
 }
 }
 pkL=std::max(pkL,std::abs(out.l));pkR=std::max(pkR,std::abs(out.r));monitor+=speed*((listen?1.f:0.f)-monitor);
 if(std::abs(monitor-(listen?1.f:0.f))<.00001f)monitor=listen?1:0;
 matchWet+=speed*((compare==1?1.f:0.f)-matchWet);
 matchDry+=speed*((compare==2?1.f:0.f)-matchDry);
 smoothWet+=blendRate*(wetTrim-smoothWet);smoothDry+=blendRate*(dryTrim-smoothDry);
 auto audition=[&](float orig,float result){
 float ab=result*(1-matchDry-matchWet+matchWet*smoothWet)+matchDry*smoothDry*orig;
 return ab*(1-monitor)+monitor*std::clamp((orig-result)*.25118864f,-1.f,1.f);};
 l[j]=audition(dry.l,out.l);if(r)r[j]=audition(dry.r,out.r);
 if(++samples>=int(sr*.01f)){
 int t=meter.head.load();auto& b=meter.bars[t];b.in=pkIn;b.out=std::max(pkL,pkR);b.gr=red;meter.head=(t+1)%800;
 meter.l=std::max(pkL,meter.l.load()*.974f);meter.r=std::max(pkR,meter.r.load()*.974f);meter.tp=pkTP;
 // 10 ms peak comparison avoids unstable instantaneous ratios at zero crossings.
 clipped=refPeak>1.e-5f?std::clamp(1-post/refPeak,0.f,1.f):0.f;refPeak=0;
 meter.driven=std::max(pre,meter.driven.load()*.973f);meter.bent=std::max(post,meter.bent.load()*.973f);pre=post=0;
 meter.gr=std::max(red,meter.gr.load()*.973f);meter.clip=std::max(clipped,meter.clip.load()*.973f);
 meter.m=loud.moment;meter.s=loud.shortL;meter.i=loud.integrated;
 pkIn=pkL=pkR=red=clipped=0;samples=0;
 }
 }
 }
};
}
