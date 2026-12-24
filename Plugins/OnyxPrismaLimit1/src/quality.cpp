#include "Engine.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace ox;
int main(){
 float v[N];auto reset=[&]{for(int i=0;i<N;i++)v[i]=spec[i].init;v[More]=v[Pure]=0;};reset(); // contas do ganho simples; More Volume e Pure tem as deles em limit_tp e controles_limit
 constexpr int sr=48000;Engine e;std::vector<float> x(sr);
 auto run=[&](double freq,float level,bool delta=false){
 e.init(sr);e.meter.delta=delta;
 for(int i=0;i<sr;i++)x[i]=level*sin(6.283185307179586*i*freq/sr);
 e.process(x.data(),nullptr,sr,v);
 double total=0,s=0,c=0;int count=sr/2;
 for(int j=count;j<sr;j++){double a=x[j],angle=6.283185307179586*j*freq/sr;total+=a*a;s+=a*sin(angle);c+=a*cos(angle);assert(std::isfinite(a));}
 double fundamental=2*(s*s+c*c)/count;
 return std::make_pair(sqrt(total/count),sqrt(std::max(0.,total-fundamental)/std::max(1.e-20,fundamental))*100);
 };
 if(solo){
 v[Clip]=1;v[Drive]=3;v[Threshold]=-6;
 for(int curve=0;curve<=7;curve++)for(int hz:{60,1000}){
 v[Curve]=curve;v[Protect]=0;auto a=run(hz,.80f);
 v[Protect]=75;auto b=run(hz,.80f);
 printf("curve %s %dHz residual relative to fundamental Protect 0: %.4f%% 75: %.4f%%\n",curves[curve],hz,a.second,b.second);
 if(curve==0||curve==5)assert(b.second<a.second);}
 for(float a:{0.f,15.f,41.f})for(float b:{0.f,40.f,83.f})for(float c:{0.f,50.f,100.f}){
 Knots k(a,b,c);float prev=0;for(int j=0;j<=5000;j++){float u=j/5000.f,y=k.map(u);assert(y>=prev-.00001f&&y<=1.0001f&&std::isfinite(y));prev=y;}}
 puts("27 custom curve shapes monotonic");return 0;}
 v[OS]=0;v[TP]=0;auto silent=run(440,.10,true);printf("Delta unity RMS %.9f\n",silent.first);assert(silent.first<1.e-6);
 v[Boost]=6;auto changed=run(440,.10,true);assert(changed.first>.01);reset();
 auto low=run(1000,.005f);v[Up]=6;auto lift=run(1000,.005f);
 printf("Upward +6 measured %.2f dB\n",db(lift.first/low.first));assert(lift.first/low.first>1.8f);
 reset();std::set<int> seen;v[Boost]=10;v[Look]=1;
 for(int i=0;i<8;i++){v[Style]=i;auto y=run(63,.87f);seen.insert(int(1.e7*y.first));printf("%s RMS %.8f\n",styles[i],y.first);}
 assert(seen.size()==8);
 reset();for(int index=1;index<=3;index++){v[Dither]=index;int bits=index==1?16:index==2?20:24;run(1000,.0123f);
 double p=0;for(int j=sr/2;j<sr;j++){float a=std::ldexp(x[j],bits-1);assert(a==std::round(a));p+=a*a;}assert(p>0);
 auto noise=run(1000,0);assert(noise.first>0);printf("Dither %d grid OK, silence %.1f dBFS\n",bits,20*log10(noise.first));}
}
