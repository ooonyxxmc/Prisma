#include "Engine.h"
#include <cassert>
#include <cstdio>
using namespace ox;
int main(){
for(int sr:{44100,48000,96000}){
for(int mode=0;mode<3;mode++)for(int sync=0;sync<2;sync++){
 float v[Count];for(int i=0;i<Count;i++)v[i]=spec[i].def;
 v[Size]=mode;v[Sync]=sync;v[Type]=0;v[Mix]=100;v[Comp]=0;v[Time]=101;v[Amount]=177;
 Engine e;e.init(sr);std::vector<float>a(sr*2),b(a);a[0]=b[0]=.4;
 e.process(a.data(),b.data(),a.size(),v,120);
 auto start=[](auto& x){int i=0;while(i<x.size()&&fabsf(x[i])<1e-5)i++;return i;};
 float l=sync?.25:.101,r=sync?.5:.177;
 assert(fabsf(start(a)-l*sr)<1.2);assert(fabsf(start(b)-(mode==2?l:mode==1?l+r:r)*sr)<1.2);
 if(mode==2)assert(a==b);
 printf("%d route%d sync%d L %d R %d\n",sr,mode,sync,start(a),start(b));
}
for(int i=1;i<16;i+=2)assert(fabsf(beats[i]/beats[i+1]-2.f/3)<.00001);
assert(fabs(pow(feedback(.25,4,0),16)-.001)<.000001);
}}
