// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include "Read.h"
#include "Halfband.h"
namespace ox {
enum {Type, Size, Pre, Decay, Time, Amount, Low, Mid, High, Comp, Rate, Phaser, Drive, In, Out, Mix, Manual, Width, Diffuse, Depth, Damping, Duck, Early, Return, LowHz, Clean, Dense, RevOn, RevDecay, RevTone, RevOver, RevLevel, RevStart, RevEnd, Count};
constexpr int BaseCount=Return; // parametros da 1.1.0, gravados por posicao
struct Spec { const char* name; float lo,hi,def,step; };
constexpr Spec spec[]={{"Type",0,5,3,1},{"Size",0,2,1,1},{"Pre-delay",0,10,4,1},{"Decay",0,13,9,1},{"Time",50,200,100,1},{"Amount",0,100,100,1},{"Lows",-50,50,-50,1},{"Mids",-50,50,-5,1},{"Highs",-50,50,7,1},{"Comp",0,100,12,1},{"Rate",0,20,.25,.01},{"Phaser",0,100,0,1},{"Dist",0,100,0,1},{"Input",-18,18,0,.1},{"Output",-18,18,0,.1},{"Mix",0,100,18,1},{"BPM fallback",30,300,120,.1},{"Width",0,160,105,1},{"Diffusion",0,100,78,1},{"Mod depth",0,100,16,1},{"Damping",0,100,32,1},{"Duck",0,100,22,1},{"Early",0,100,38,1},{"Return",0,1,0,1},{"Low freq",0,1,1,1},{"Dist clean",0,1,1,1},{"Dense",0,1,0,1},
 {"Reverse",0,1,0,1},{"Reverse decay",.5,16,6,.1},{"Reverse tone",-100,100,0,1},{"Reverse overlap",0,100,30,1},{"Reverse level",-24,12,0,.1},{"Reverse start",0,100,0,.1},{"Reverse end",0,100,100,.1}}; // so o Reverso.h usa
constexpr float legacy(int i){return i==LowHz||i==Clean?0:spec[i].def;} // estado sem o parametro: Low em 60 Hz, como ate a 1.2.0, e Dist como ate a 1.3.0
constexpr float pred[]={0,1.f/48,1.f/32,1.f/24,1.f/16,1.f/12,1.f/8,1.f/6,1.f/4,1.f/3,1.f/2};
constexpr float beats[]={1.f/6,.25f,1.f/3,.5f,2.f/3,1,4.f/3,2,8.f/3,4,16.f/3,8,32.f/3,16};
constexpr const char* divisions[]={"Off","1/128T","1/128","1/64T","1/64","1/32T","1/32","1/16T","1/16","1/8T","1/8"};
constexpr const char* tails[]={"1/16T","1/16","1/8T","1/8","1/4T","1/4","1/2T","1/2","1/1T","1/1","2/1T","2/1","4/1T","4/1"};
constexpr const char* modes[]={"Hall","Room","Chamber","Plate","Space","Ambience"};
constexpr const char* scales[]={"Small","Medium","Large"};
inline float preSec(float bpm,int n){return std::min(.5f,60.f/bpm*pred[n]);}
inline float rt(float bpm,int n,float pct){return std::clamp(60.f/bpm*beats[n]*pct*.01f,.075f,16.f);}
using shared::interp4;using shared::Halfband;
struct Ring {
 std::vector<float> data; int w=0;
 void init(int n){data.assign(n+4,0); w=0;}
 float cubic(int n,float f)const{
 int j=w-n;if(j<0)j+=int(data.size());
 if(j>1&&j+1<int(data.size())){auto* v=data.data()+j;return interp4(v[1],v[0],v[-1],v[-2],f);}
 return interp4(tap(n-1),tap(n),tap(n+1),tap(n+2),f);
 }
 float tap(int n) const {int p=w-n; if(p<0)p+=int(data.size()); return data[p];}
 void push(float v){data[w]=v;if(++w==int(data.size()))w=0;}
};
struct EQ {
 float b0=1,b1=0,b2=0,a1=0,a2=0,z[2][2]={};
 void set(float sr,float freq,float level,int kind){
 float A=std::pow(10.f,level*.006f),w=6.2831853f*std::min(.42f,freq/sr),c=std::cos(w),s=std::sin(w),k=std::sqrt(2*A)*s,u=A+1,v=A-1;
 float a0;
 if(kind==0){float alpha=s/.95f;a0=1+alpha/A;b0=1+alpha*A;b1=a1=-2*c;b2=1-alpha*A;a2=1-alpha/A;}
 else {float h=kind;a0=u-h*v*c+k;b0=A*(u+h*v*c+k);b1=-2*h*A*(v+h*u*c);b2=A*(u+h*v*c-k);a1=2*h*(v-h*u*c);a2=u-h*v*c-k;}
 b0/=a0;b1/=a0;b2/=a0;a1/=a0;a2/=a0;
 }
 float tick(int i,float x){float y=b0*x+z[i][0];z[i][0]=b1*x-a1*y+z[i][1];z[i][1]=b2*x-a2*y;return y;}
};
struct Engine {
 Ring input[2],line[8],diff[2][4],thick[8][2];int body[8][2]={};float soak[8][2]={},keep[8][2]={},front[8]={},thickMix=0;int warm=0;bool thickOn=false;
 EQ eq[3];
 Halfband<8> wide[2];Halfband<4> tall[2];float soft=0,clean=0;
 float sr=48000,p[Count]={},lp[8]={},ph[2][4]={},env=0,phase=0;
 int old[9]={},cur[9]={},ad[2][4]={};
 float gi=1,go=1;bool ready=false;float wave[8]={},slope[8]={};int modCount=0;bool modReady=false;float recirculation[8]={};bool recInit=false;float detector=0,osc[8]={};float fade=1,qNow=-1,dampNow=-1; bool first=true;
 void init(float sampleRate){
 *this=Engine{};sr=sampleRate;for(int c=0;c<2;c++){wide[c].design(.04);tall[c].design(.2);}
 for(auto& x:input)x.init(int(.51*sr));
 for(auto& x:line)x.init(int(.2*sr));
 constexpr float extra[8][2]={{19.43f,7.13f},{23.57f,9.41f},{15.89f,11.27f},{27.11f,6.31f},{17.93f,12.89f},{21.19f,8.23f},{25.37f,10.61f},{29.63f,5.59f}};
 for(int i=0;i<8;i++)for(int k=0;k<2;k++){body[i][k]=int(sr*.001f*extra[i][k])|1;thick[i][k].init(body[i][k]);}
 for(int c=0;c<2;c++)for(int j=0;j<4;j++){
 float ms[]={1.73f,4.19f,7.67f,11.33f};
 ad[c][j]=int(sr*.001f*(ms[j]+c*(.24f+j*.21f)))|1;diff[c][j].init(ad[c][j]);}
 }
 void process(float* l,float* r,int n,const float* v,float bpm){
 const int m=int(v[Type]),sz=int(v[Size]);
 constexpr float length[]={1.22f,.59f,.91f,.77f,1.61f,.39f},cut[]={6100,5100,4400,11300,7300,9000},density[]={.66f,.48f,.61f,.71f,.67f,.39f};
 constexpr float ms[]={17.31f,21.73f,25.19f,29.89f,32.83f,37.79f,42.13f,47.23f};
 float decay=rt(bpm,int(v[Decay]),v[Time]),damp=1-std::exp(-6.2831853f*cut[m]*expf((32-v[Damping])*.026f)/sr);
 int next[9];next[8]=int(.5f+sr*preSec(bpm,int(v[Pre])));
 for(int i=0;i<8;i++)next[i]=int(sr*.001f*ms[i]*length[m]*(.72f+.32f*sz))|1;
 // O caminho a 4x atrasa 4 amostras. Se a voz direta tambem passa pelo Dist, ela se cancelaria com o Mix: fica a conta antiga.
 const float pure=v[Amount]<100&&v[Return]<.5f?0.f:v[Clean];
 const bool fresh=first;if(first){std::copy(v,v+Count,p);std::copy(next,next+9,cur);std::copy(next,next+9,old);soft=p[Drive]>1e-4f?1.f:0.f;clean=pure;first=false;}
 if(fade>=1&&!std::equal(next,next+9,cur)){std::copy(cur,cur+9,old);std::copy(next,next+9,cur);fade=0;}
 // "Denso": dois difusores dentro de cada linha multiplicam as ressonancias da cauda, que fica menos metalica.
 // Cada difusor perde volume e agudo na proporcao do proprio comprimento, entao a cauda segue Decay e Damping.
 const bool dense=v[Dense]>.5f;
 if(dense&&!thickOn){for(auto& t:thick)for(auto& x:t)std::fill(x.data.begin(),x.data.end(),0.f);std::fill_n(soak[0],16,0.f);std::copy_n(lp,8,front);thickOn=true;warm=fresh?0:int(.15f*sr);thickMix=fresh?1.f:0.f;}
 else if(!dense&&thickMix<=0)thickOn=false;
 // Ligado no meio do som, os difusores enchem por 150 ms antes de entrar: sem degrau.
 float gain[8],dull[8][2],lose[8][2],fill[8];for(int i=0;i<8;i++){fill[i]=.8f*std::sqrt((body[i][0]+body[i][1])/float(cur[i]));gain[i]=std::exp(-6.907755f*cur[i]/(sr*decay));if(dense||thickOn)for(int k=0;k<2;k++){lose[i][k]=std::exp(-6.907755f*body[i][k]/(sr*decay));dull[i][k]=1-std::pow(1-damp,std::sqrt(cur[i]/float(body[i][k])));if(thickMix<=0||fresh)keep[i][k]=lose[i][k];}}
 float smooth=1-std::exp(-100.f/sr),att=1-std::exp(-40.f/sr),rel=1-std::exp(-15.f/sr);
 if(!recInit){std::copy(gain,gain+8,recirculation);recInit=true;}
 auto db=[](float x){return std::pow(10.f,x*.05f);};
 float ti=db(v[In]),to=db(v[Out]);
 if(!ready){gi=ti;go=to;ready=true;}
 float fast=1-expf(-500.f/sr),slow=1-expf(-6.f/sr);
 bool moving=false;
 for(int k=Amount;k<Count;k++)if(v[k]!=p[k])moving=true;
 bool settling=false;for(int i=0;i<8;i++)if(recirculation[i]!=gain[i])settling=true;
 const float invSr=6.283185f/sr;
 for(int j=0;j<n;j++){
 if(moving)for(int k=Amount;k<Count;k++){float gap=v[k]-p[k];p[k]=std::abs(gap)<.00005f?v[k]:p[k]+smooth*gap;}
 if(j==0||((j&31)==0&&(p[Low]!=v[Low]||p[Mid]!=v[Mid]||p[High]!=v[High]||p[LowHz]!=v[LowHz]))){eq[0].set(sr,60*std::pow(5.f,p[LowHz]),p[Low],-1);eq[1].set(sr,2000,p[Mid],0);eq[2].set(sr,8000,p[High],1);}
 fade=std::min(1.f,fade+50/sr);if(thickOn){if(warm>0)--warm;thickMix=std::clamp(thickMix+(dense&&warm<=0?20:-20)/sr,0.f,1.f);}gi+=smooth*(ti-gi);go+=smooth*(to-go);
 float dry[]={l[j]*gi,(r?r[j]:l[j])*gi},x[2],u[8],sum=0;
 float delta=std::max(fabsf(dry[0]),fabsf(dry[1]));detector+=(delta-detector)*(delta>detector?fast:slow);
 // Tipo novo: difusao e amortecimento andam em 10 ms em vez de saltar; parados, sao os valores de sempre.
 const float qWant=density[m]*(.28f+.009f*p[Diffuse]);if(qNow<0){qNow=qWant;dampNow=damp;}
 {const float a=qWant-qNow,b=damp-dampNow;qNow=std::abs(a)<1e-6f?qWant:qNow+smooth*a;dampNow=std::abs(b)<1e-7f?damp:dampNow+smooth*b;}
 const float q=qNow,ld=dampNow;
 for(int c=0;c<2;c++){
 auto& a=input[c];a.push(dry[c]);x[c]=a.tap(cur[8]+1);if(fade<1)x[c]=x[c]*fade+a.tap(old[8]+1)*(1-fade);
 for(int i=0;i<4;i++){auto& b=diff[c][i];float y=b.tap(ad[c][i])-q*x[c];b.push(x[c]+q*y);x[c]=y;}
 }
 for(int i=0;i<8;i++){auto& b=line[i];osc[i]+=invSr*p[Rate]*(.69f+.083f*i);if(osc[i]>6.283185f)osc[i]-=6.283185f;
 // Interpolate the slow modulation between control points.
 if(!modCount){
 float u=osc[i]+i*2.4f;
 if(!modReady)wave[i]=sinf(u);
 slope[i]=(sinf(u+16*invSr*p[Rate]*(.69f+.083f*i))-wave[i])*.0625f;}
 float shift=sr*.000014f*p[Depth]*wave[i];wave[i]+=slope[i];
 auto read=[&](int d){float k=d+shift;int n=int(k);return b.cubic(n,k-n);};
 float y=read(cur[i]);if(fade<1)y=y*fade+read(old[i])*(1-fade);
 if(thickOn){front[i]+=damp*(y-front[i]);float z=y;for(int k=0;k<2;k++){auto& t=thick[i][k];keep[i][k]+=smooth*(lose[i][k]-keep[i][k]);soak[i][k]+=dull[i][k]*(t.tap(body[i][k])-soak[i][k]);const float s=keep[i][k]*soak[i][k]-.5f*z;t.push(z+.5f*s);z=s;}y+=thickMix*(z-y);}
 lp[i]+=ld*(y-lp[i]);u[i]=lp[i];sum+=u[i];}
 modCount=(modCount+1)&15;modReady=true;for(int i=0;i<8;i++){
 if(settling){float gap=gain[i]-recirculation[i];recirculation[i]=std::abs(gap)<.00005f?gain[i]:recirculation[i]+smooth*gap;}
 line[i].push((u[i]-.25f*sum)*recirculation[i]+x[i&1]*((i&2)?-.39f:.39f));}
 // A saida sai antes dos difusores, com a densidade de sempre nos primeiros ecos, e soma o que sai deles para manter o volume da cauda.
 if(thickOn)for(int i=0;i<8;i++)u[i]=front[i]+thickMix*fill[i]*u[i];
 float w[]={.43f*(u[0]+u[1]-u[2]+u[3]-u[4]+u[5]-u[6]-u[7]),.43f*(u[0]-u[1]+u[2]+u[3]+u[4]-u[5]-u[6]-u[7])};
 for(int c=0;c<2;c++)w[c]+=.0124f*p[Early]*x[c];
 float center=.5f*(w[0]+w[1]),side=.005f*p[Width]*(w[0]-w[1]);w[0]=center+side;w[1]=center-side;
 for(int c=0;c<2;c++){w[c]=dry[c]+.01f*p[Amount]*(w[c]-dry[c]);
 // Retorno: Amount regula so o reverb, sem reintroduzir a voz direta.
 if(p[Return]>0)w[c]-=p[Return]*(1-.01f*p[Amount])*dry[c];for(auto& b:eq)w[c]=b.tick(c,w[c]);}
 float peak=std::max(std::abs(w[0]),std::abs(w[1]));env+=(peak-env)*(peak>env?att:rel);
 float ratio=std::max(1.f,env*12.f),gr=1.f+p[Comp]*.01f*(1/std::sqrt(ratio)-1);
 const float d=.01f*p[Drive];const bool dist=d>1e-6f;clean=std::abs(pure-clean)<1e-4f?pure:clean+smooth*(pure-clean);if(dist&&soft<=0)for(int c=0;c<2;c++){wide[c].clear();tall[c].clear();}soft=std::clamp(soft+(dist?50.f:-50.f)/sr,0.f,1.f);
  phase+=6.2831853f*p[Rate]/sr;if(phase>6.2831853f)phase-=6.2831853f;
 for(int c=0;c<2;c++){
 float y=w[c]*gr,h=y;if(p[Phaser]>.0001f){float a=.71f+.24f*std::sin(phase+c*.72f);
 for(auto& mem:ph[c]){float z=mem-a*h;mem=h+a*z;h=z;}
 y+=.005f*p[Phaser]*(h-y);}
 
   // Dist: a 4x quando Clean esta ligado; desligado, a conta antiga na taxa do projeto.
   if(dist||soft>0){const float g=2.5f+14*d;auto bend=[&](float q){return q+d*(.4f*std::tanh(q*g)-q);};const float keep=1-clean;float out=keep>0?keep*bend(y):0;
    if(keep<1){float a,b,q[4];wide[c].raise(y,a,b);tall[c].raise(a,q[0],q[1]);tall[c].raise(b,q[2],q[3]);for(auto& k:q)k=bend(k);a=tall[c].lower(q[0],q[1]);b=tall[c].lower(q[2],q[3]);out+=(1-keep)*(y+soft*(wide[c].lower(a,b)-y));}
    y=out;}
 float mix=.01f*p[Mix];mix+=p[Return]*(1-mix);w[c]=go*(dry[c]+mix*(y/(1+.15f*p[Duck]*detector)-dry[c]));
 }
 l[j]=r?w[0]:.5f*(w[0]+w[1]);if(r)r[j]=w[1];
 }
 }
};
}
