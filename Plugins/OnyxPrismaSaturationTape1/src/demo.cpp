#include "Engine.h"
#include <cstdio>
using namespace ox;
int main(){
 int sr=48000,n=sr*3;
 for(int k=0;k<6;k++){
 Engine e;e.init(sr);Params v=defaults();v[Type]=k==4?1:k==5?2:0;
 if(!k)v[Mix]=0;
 if(k>=1&&k<=3){
 v[First+On]=v[First+2*Stride+On]=0;
 v[First+Stride+Style]=k==1?2:k==2?6:9;
 v[First+Stride+Drive]=16;v[First+Stride+Blend]=85;}
 std::vector<float>l(n+24),r(l);
 for(int i=0;i<n;i++){
 double t=double(i)/sr,u=fmod(t,.5),f=220*pow(2.,(int(t*2)%4)*.1666667),p=u*f*6.2831853;
 double env=(1-exp(-300*u))*exp(-5*u)*std::min(1.,(.5-u)*65);
 double y=.53*sin(p)+.23*sin(2*p)+.15*sin(3*p)+.08*sin(7*p)+.04*sin(17*p)+.29*sin(6.2831853*55*u);
 l[i]=r[i]=y*env;}
 e.process(l.data(),r.data(),n+24,v.data());double sum=0;for(int i=24;i<n+24;i++)sum+=l[i]*l[i];
 for(int i=24;i<n+24;i++){float z=l[i]*.1/sqrt(sum/n);if(!std::isfinite(z)||fabsf(z)>=1)return 2;fwrite(&z,4,1,stdout);}
 }}
