#include "Engine.h"
#include <cassert>
#include <cstdio>
using namespace ox;
int main(){
float v[N];for(int i=0;i<N;i++)v[i]=spec[i].init;v[More]=v[Pure]=0; // contas do ganho simples
v[OS]=0;v[TP]=0;v[Clip]=1;v[Drive]=6;v[Threshold]=-9;v[Protect]=0;
for(int m=0;m<4;m++){
 Engine e;e.init(48000);v[Wet]=m==0?0:100;v[Route]=m<2?0:m;v[Hardness]=m==1?100:0;
 std::vector<float>a(24000),b(a);for(int i=0;i<24000;i++){a[i]=.55*sin(i*.04);b[i]=.23*cos(i*.013);}
 auto l=a,r=b;e.process(l.data(),r.data(),24000,v);float err=0;
 for(int i=e.latency;i<24000;i++){int j=i-e.latency;float dl=l[i]-a[j],dr=r[i]-b[j];
 err=std::max(err,std::abs(m==0?dl:m==1?l[i]-std::clamp(a[j]*amp(6),-amp(-9),amp(-9)):m==2?dl-dr:dl+dr));}
 printf("mix0 / hard / mid / side test %d max error %.9g\n",m,err);assert(err<1e-5);
}
if(solo)return 0;
v[Clip]=0;v[Route]=0;
for(int k=0;k<2;k++){
 Engine e;e.init(48000);v[LinkA]=v[LinkR]=k*100;
 std::vector<float>l(24000,1.5),r(24000,.1);e.process(l.data(),r.data(),24000,v);
 printf("link %d right %.6f\n",k,r.back());assert(fabs(r.back()-(k?.0666667:.1))<.0001);
}
Engine e;e.init(48000);v[Boost]=6;e.meter.learn=1;
for(int j=0;j<600;j++){
 float l[480],r[480];for(int i=0;i<480;i++)l[i]=r[i]=.1*sin(i*6.283185307/48);
 if(j==500||j==550)e.meter.audition=j==500?1:2;
 e.process(l,r,480,v);
 if(j==499){printf("learn %.4f match %.4f\n",e.meter.measured.load(),e.meter.matchDb.load());assert(e.meter.learn==3&&fabs(e.meter.measured+14)<.2&&fabs(e.meter.matchDb+6)<.01);}
 if(j==549||j==599){double p=0;for(float y:l)p+=y*y;printf("AB RMS %.7f\n",sqrt(p/480));assert(fabs(sqrt(p/480)-.07071)<.0001);}
}
Engine t;t.init(48000);v[Boost]=0;v[Emphasis]=100;std::vector<float>x(4800,.1);t.process(x.data(),nullptr,x.size(),v);printf("emphasis %.4f\n",x[1000]);assert(x[1000]>.12);
}
