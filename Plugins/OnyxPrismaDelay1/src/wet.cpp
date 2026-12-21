#include "Engine.h"
#include <cassert>
#include <cstdio>
using namespace ox;
int main(){
 int runs=0;
 for(int rate:{44100,48000,96000})for(int route=0;route<4;route++)for(int type=0;type<6;type++){
 Engine e;e.init(rate);float v[Count];for(int i=0;i<Count;i++)v[i]=spec[i].def;
 v[Type]=type;v[Size]=route%3;
 float a[1024],b[1024];auto block=[&](float f){v[Mix]=f;std::fill_n(a,1024,.5f);std::fill_n(b,1024,.25f);e.process(a,route==3?nullptr:b,1024,v,120);};
 block(0);assert(a[0]==.5f&&b[0]==.25f);block(50);assert(a[1023]==.25f);block(100);
 for(int i=500;i<1024;i++)assert(a[i]==0&&(route==3||b[i]==0));
 block(0);assert(a[1023]==.5f);runs++;
 }
 printf("%d dry/half/wet/dry transitions OK, no direct leakage at wet\n",runs);
}
