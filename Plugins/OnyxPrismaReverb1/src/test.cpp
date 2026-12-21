#include "Engine.h"
#include <cstdio>
#include <cassert>
using namespace ox;
int main(){
for(int sr:{44100,48000,96000}){
 float v[Count];for(int i=0;i<Count;i++)v[i]=spec[i].def;v[Mix]=100;
#ifdef DELAY
 v[Size]=0;v[Phaser]=0;v[Diffuse]=0;
#else
 v[Depth]=0;
#endif
 Engine e;e.init(sr);std::vector<float> a(sr*2),b(a);a[0]=b[0]=.5;
 e.process(a.data(),b.data(),a.size(),v,120);
 auto start=[](auto& x){int i=0;while(i<x.size()&&std::abs(x[i])<1e-6)i++;return i;};
 printf("%d Hz impulse at 120 BPM: L %d R %d\n",sr,start(a),start(b));
#ifdef DELAY
 assert(std::abs(start(a)-sr*.375)<1.1&&std::abs(start(b)-sr*.5)<1.1);
 v[Size]=1;e.init(sr);a.assign(sr*2,0);a[0]=.5;b=a;e.process(a.data(),b.data(),a.size(),v,120);assert(std::abs(start(b)-sr*.875)<1.1);
#else
 assert(std::abs(start(a)-sr*.03125)<1.1);
#endif
 e.init(sr);v[Mix]=0;a.assign(sr,.2);e.process(a.data(),nullptr,sr,v,140);for(float x:a)assert(fabs(x-.2)<.00001);
 for(int mode=0;mode<6;mode++){
 e.init(sr);float peak=0;
 for(int j=0;j<250;j++){
 for(int i=0;i<Count;i++)v[i]=(j/25)%2?spec[i].lo:spec[i].hi;
 v[Type]=mode;v[Mix]=100;v[In]=v[Out]=0;
 for(int i=0;i<512;i++){a[i]=sinf((j*512+i)*.041f)*.6f;b[i]=.4f*cosf(i*.12f);}
 e.process(a.data(),j%3?b.data():nullptr,512,v,(j/10)%2?30:290);
 for(int i=0;i<512;i++){assert(std::isfinite(a[i])&&std::isfinite(b[i]));peak=std::max(peak,std::abs(a[i]));}
 }
 printf("%s stress maximum %.4f\n",modes[mode],peak);
 }
}
}
