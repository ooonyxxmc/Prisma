#include "Engine.h"
#include <cstdio>
using namespace ox;
int main(){
 const int sr=48000,n=sr*5;float v[Count];for(int i=0;i<Count;i++)v[i]=spec[i].def;
 for(int mode=0;mode<3;mode++){
 std::vector<float> l(n),r(n);
 double notes[]={293.66,440,523.25,659.25,587.33,440,349.23,329.63};
 double at[]={0,1,1.5,2,3,4,4.5,6};
 for(int k=0;k<8;k++)for(int i=0;i<sr;i++){
 double t=i/double(sr),x=t*6.283185307*notes[k];
 l[i+int(at[k]*sr*60/140)]+=float(.42*(1-exp(-1000*t))*exp(-8*t)*(sin(x)+.36*sin(x*2.002)+.12*sin(x*4.01)*exp(-20*t)));}
 r=l;Engine e;e.init(sr);v[Mix]=mode==0?0:mode==1?18:34;
 if(mode==2){v[Type]=5;v[Size]=0;v[Pre]=8;v[Decay]=9;v[Mid]=64;v[Comp]=40;v[Drive]=0;v[Mix]=35;v[Phaser]=52;v[Width]=135;v[Diffuse]=90;} else if(mode==1)v[Mix]=20;
 e.process(l.data(),r.data(),n,v,140);
 for(int i=0;i<n;i++){float a=std::min(1.f,(n-i)/9600.f);float data[]={l[i]*a,r[i]*a};fwrite(data,4,2,stdout);}
 }
}
