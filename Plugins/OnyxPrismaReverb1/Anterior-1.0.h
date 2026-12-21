// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
namespace ox {
enum {Type, Size, Pre, Decay, Time, Amount, Low, Mid, High, Comp, Rate, Phaser, Drive, In, Out, Mix, Manual, Width, Diffuse, Depth, Damping, Duck, Early, Count};
struct Spec { const char* name; float lo,hi,def,step; };
constexpr Spec spec[]={{"Type",0,5,3,1},{"Size",0,2,1,1},{"Pre-delay",0,10,4,1},{"Decay",0,13,9,1},{"Time",50,200,100,1},{"Amount",0,100,100,1},{"Lows",-50,50,-20,1},{"Mids",-50,50,-5,1},{"Highs",-50,50,7,1},{"Comp",0,100,12,1},{"Rate",0,20,.25,.01},{"Phaser",0,100,0,1},{"Dist",0,100,0,1},{"Input",-18,18,0,.1},{"Output",-18,18,0,.1},{"Mix",0,100,18,1},{"BPM fallback",30,300,120,.1},{"Width",0,160,105,1},{"Diffusion",0,100,78,1},{"Mod depth",0,100,16,1},{"Damping",0,100,32,1},{"Duck",0,100,22,1},{"Early",0,100,38,1}};
constexpr float pred[]={0,1.f/48,1.f/32,1.f/24,1.f/16,1.f/12,1.f/8,1.f/6,1.f/4,1.f/3,1.f/2};
constexpr float beats[]={1.f/6,.25f,1.f/3,.5f,2.f/3,1,4.f/3,2,8.f/3,4,16.f/3,8,32.f/3,16};
constexpr const char* divisions[]={"Off","1/128T","1/128","1/64T","1/64","1/32T","1/32","1/16T","1/16","1/8T","1/8"};
constexpr const char* tails[]={"1/16T","1/16","1/8T","1/8","1/4T","1/4","1/2T","1/2","1/1T","1/1","2/1T","2/1","4/1T","4/1"};
constexpr const char* modes[]={"Hall","Room","Chamber","Plate","Space","Ambience"};
constexpr const char* scales[]={"Small","Medium","Large"};
inline float preSec(float bpm,int n){return std::min(.5f,60.f/bpm*pred[n]);}
inline float rt(float bpm,int n,float pct){return std::clamp(60.f/bpm*beats[n]*pct*.01f,.075f,16.f);}
struct Ring {
 std::vector<float> data; int w=0;
 void init(int n){data.assign(n+4,0); w=0;}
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
 Ring input[2],line[8],diff[2][4];
 EQ eq[3];
 float sr=48000,p[Count]={},lp[8]={},ph[2][4]={},env=0,phase=0;
 int old[9]={},cur[9]={},ad[2][4]={};
 float gi=1,go=1;bool ready=false;float wave[8]={},slope[8]={};int modCount=0;bool modReady=false;float detector=0,osc[8]={};float fade=1; bool first=true;
 void init(float sampleRate){
 *this=Engine{};sr=sampleRate;
 for(auto& x:input)x.init(int(.51*sr));
 for(auto& x:line)x.init(int(.2*sr));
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
 if(first){std::copy(v,v+Count,p);std::copy(next,next+9,cur);std::copy(next,next+9,old);first=false;}
 if(fade>=1&&!std::equal(next,next+9,cur)){std::copy(cur,cur+9,old);std::copy(next,next+9,cur);fade=0;}
 float gain[8];for(int i=0;i<8;i++)gain[i]=std::exp(-6.907755f*cur[i]/(sr*decay));
 float smooth=1-std::exp(-100.f/sr),att=1-std::exp(-40.f/sr),rel=1-std::exp(-15.f/sr);
 auto db=[](float x){return std::pow(10.f,x*.05f);};
 float ti=db(v[In]),to=db(v[Out]);
 if(!ready){gi=ti;go=to;ready=true;}
 float fast=1-expf(-500.f/sr),slow=1-expf(-6.f/sr);
 for(int j=0;j<n;j++){
 for(int k=Amount;k<Count;k++)p[k]+=smooth*(v[k]-p[k]);
 if(j==0||((j&31)==0&&(p[Low]!=v[Low]||p[Mid]!=v[Mid]||p[High]!=v[High]))){eq[0].set(sr,60,p[Low],-1);eq[1].set(sr,2000,p[Mid],0);eq[2].set(sr,8000,p[High],1);}
 fade=std::min(1.f,fade+50/sr);gi+=smooth*(ti-gi);go+=smooth*(to-go);
 float dry[]={l[j]*gi,(r?r[j]:l[j])*gi},x[2],u[8],sum=0;
 float delta=std::max(fabsf(dry[0]),fabsf(dry[1]));detector+=(delta-detector)*(delta>detector?fast:slow);
 float q=density[m]*(.28f+.009f*p[Diffuse]);
 for(int c=0;c<2;c++){
 auto& a=input[c];a.push(dry[c]);x[c]=a.tap(cur[8]+1)*fade+a.tap(old[8]+1)*(1-fade);
 for(int i=0;i<4;i++){auto& b=diff[c][i];float y=b.tap(ad[c][i])-q*x[c];b.push(x[c]+q*y);x[c]=y;}
 }
 for(int i=0;i<8;i++){auto& b=line[i];osc[i]+=6.283185f*p[Rate]*(.69f+.083f*i)/sr;if(osc[i]>6.283185f)osc[i]-=6.283185f;
 // Interpolate the slow modulation between control points.
 if(!modCount){
 float u=osc[i]+i*2.4f;
 if(!modReady)wave[i]=sinf(u);
 slope[i]=(sinf(u+16*6.283185f*p[Rate]*(.69f+.083f*i)/sr)-wave[i])*.0625f;}
 float shift=sr*.000014f*p[Depth]*wave[i];wave[i]+=slope[i];
 auto read=[&](int d){float k=d+shift;int n=int(k);return b.tap(n)+(k-n)*(b.tap(n+1)-b.tap(n));};
 float y=read(cur[i]);if(fade<1)y=y*fade+read(old[i])*(1-fade);
 lp[i]+=damp*(y-lp[i]);u[i]=lp[i];sum+=u[i];}
 modCount=(modCount+1)&15;modReady=true;for(int i=0;i<8;i++)line[i].push((u[i]-.25f*sum)*gain[i]+x[i&1]*((i&2)?-.39f:.39f));
 float w[]={.43f*(u[0]+u[1]-u[2]+u[3]-u[4]+u[5]-u[6]-u[7]),.43f*(u[0]-u[1]+u[2]+u[3]+u[4]-u[5]-u[6]-u[7])};
 for(int c=0;c<2;c++)w[c]+=.0124f*p[Early]*x[c];
 float center=.5f*(w[0]+w[1]),side=.005f*p[Width]*(w[0]-w[1]);w[0]=center+side;w[1]=center-side;
 for(int c=0;c<2;c++){w[c]=dry[c]+.01f*p[Amount]*(w[c]-dry[c]);for(auto& b:eq)w[c]=b.tick(c,w[c]);}
 float peak=std::max(std::abs(w[0]),std::abs(w[1]));env+=(peak-env)*(peak>env?att:rel);
 float ratio=std::max(1.f,env*12.f),gr=1.f+p[Comp]*.01f*(1/std::sqrt(ratio)-1);
 phase+=6.2831853f*p[Rate]/sr;if(phase>6.2831853f)phase-=6.2831853f;
 for(int c=0;c<2;c++){
 float y=w[c]*gr,h=y;if(p[Phaser]>.0001f){float a=.71f+.24f*std::sin(phase+c*.72f);
 for(auto& mem:ph[c]){float z=mem-a*h;mem=h+a*z;h=z;}
 y+=.005f*p[Phaser]*(h-y);}float d=.01f*p[Drive];
 if(d>1e-6f)y+=d*(.4f*std::tanh(y*(2.5f+14*d))-y);
 w[c]=go*(dry[c]+.01f*p[Mix]*(y/(1+.15f*p[Duck]*detector)-dry[c]));
 }
 l[j]=r?w[0]:.5f*(w[0]+w[1]);if(r)r[j]=w[1];
 }
 }
};
}
