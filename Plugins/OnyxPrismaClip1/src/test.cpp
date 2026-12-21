#include "Engine.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace ox;
int main(){
 float v[N];for(int i=0;i<N;i++)v[i]=spec[i].init;
 assert(v[Ceil]==0&&v[Look]==1);v[Ceil]=-1;std::mt19937 gen(101);
 for(int sr:{44100,48000,96000}){
 Engine e;e.init(sr);std::vector<float> l(4*sr),r(l.size());for(int i=0;i<int(l.size());i++)l[i]=r[i]=.1*sin(6.283185307179586*1000*i/sr);
 e.process(l.data(),r.data(),l.size(),v);printf("%d stereo 1k sine -20 dBFS LUFS %.3f\n",sr,e.loud.integrated);assert(std::abs(e.loud.integrated+20)<.2);
 for(int f=0;f<3;f++)for(int tp=0;tp<=1;tp++){
 e.init(sr);v[OS]=f;v[TP]=tp;v[Boost]=0;v[Clip]=0;
 std::fill(l.begin(),l.end(),0);l[0]=.45;e.process(l.data(),nullptr,2000,v);
 assert(std::max_element(l.begin(),l.begin()+2000)-l.begin()==e.latency);
 e.init(sr);v[Boost]=14;v[Clip]=f==1;v[Look]=f*3;v[Style]=f;
 for(int i=0;i<sr;i++)l[i]=r[i]=i<sr/2?.92*std::sin(1.57079632679*i+.78539816):std::uniform_real_distribution<float>(-1,1)(gen);
 for(int i=0;i<sr;i+=127)e.process(l.data()+i,r.data()+i,std::min(127,sr-i),v);
 float hi=0;for(int i=0;i<sr;i++){assert(std::isfinite(l[i]));hi=std::max(hi,std::abs(l[i]));}
 printf("%d %dx TP %d latency %d peak %.3f TP %.3f\n",sr,1<<f,tp,e.latency,db(hi),db(e.pkTP));assert(db(hi)<-.999f);if(tp)assert(db(e.pkTP)<-1);
 if(sr==48000&&tp){FILE* file=fopen(f==0?"1.raw":f==1?"2.raw":"4.raw","wb");fwrite(l.data(),4,sr,file);fclose(file);}
 v[Boost]=0;v[Clip]=0;
 }
 }
}
