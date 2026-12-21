#include "Engine.h"
#include <cstdio>
#include <cassert>
using namespace ox;
int main(){
for(int sr:{44100,48000,96000}){
 Engine e;std::vector<float>x(12288),l,r;
 for(int j=0;j<int(x.size());j++)x[j]=.4f*sin(.03f*j)+.21f*cos(.83f*j);
 auto v=defaults();
 auto run=[&](){e.init(sr);l=x;r=x;e.process(l.data(),r.data(),l.size(),v.data());for(int j=0;j<int(l.size());j++)assert(std::isfinite(l[j])&&fabs(l[j])<5&&r[j]==l[j]);};
 v[Bands]=6;for(int j=0;j<6;j++)v[First+j*Stride+On]=0;
 run();float err=0;for(int i=24;i<int(l.size());i++)err=std::max(err,fabsf(l[i]-x[i-24]));printf("%d bypass max %.9g\n",sr,err);assert(err<1e-6);
 for(int k=0;k<11;k++){v=defaults();v[Bands]=6;for(int j=0;j<6;j++){int i=First+j*Stride;v[i+Style]=k;v[i+Feed]=35;v[i+Drive]=14;}run();}
 v=defaults();v[Type]=1;run();auto y=l;v[Master+Glue]=90;v[Master+Harm]=99;v[Air]=100;run();assert(y==l);
 v[Type]=2;run();y=l;v[Inst+Push]=22;v[Air]=0;run();assert(y==l);
 for(int j=0;j<3;j++){v[Type]=j;v[Mix]=0;run();for(int k=24;k<int(l.size());k++)assert(l[k]==x[k-24]);}
 printf("11 styles + isolated tape controls + dry delay OK\n");
}}
