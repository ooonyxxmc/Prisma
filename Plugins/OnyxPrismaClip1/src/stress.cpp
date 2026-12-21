#include "Engine.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace ox;
int main(){
 Engine e;std::mt19937 gen(90);
 for(int fs:{44100,48000,96000}){
 float v[N];for(int i=0;i<N;i++)v[i]=spec[i].init;
 e.init(fs);
 for(int j=0;j<1400;j++){
 if(j%33==0){v[OS]=gen()%3;v[Boost]=gen()%31;v[Clip]=gen()%2;v[Look]=(gen()%101)/10.f;v[Drive]=gen()%17;v[TP]=gen()%2;}
 float l[127],r[127];for(int k=0;k<127;k++){l[k]=std::uniform_real_distribution<float>(-.95,.95)(gen);r[k]=std::sin(.231*(k+127*j));}
 e.process(l,r,127,v);
 for(int k=0;k<127;k++){assert(std::isfinite(l[k])&&std::isfinite(r[k]));assert(std::max(std::abs(l[k]),std::abs(r[k]))<=amp(v[Ceil])+1e-5);}
 }
 printf("%d stereo automation passed\n",fs);
 }
}
