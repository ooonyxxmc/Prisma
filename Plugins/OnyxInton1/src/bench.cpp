#include "Inton.h"
#include <cstdio>
#include <cstdlib>
using namespace it;
int main(int argc,char**argv){
 double fs=atof(argv[1]);Settings p;
 p.v[Ref]=440;p.v[High]=1170;p.v[Low]=63;p.v[Enable]=1;p.v[Style]=atoi(argv[2]);
 p.v[Speed]=15;p.v[Slide]=120;p.v[Amount]=100;p.v[VDepth]=100;p.v[Vib]=1;p.v[Tol]=12;p.v[Hold]=38;p.v[Formant]=1;
 p.v[SpeedFX]=.1;p.v[SlideFX]=.1;p.v[AmountFX]=100;p.v[FormantFX]=1;
 if(argc>3){p.v[Key]=5;p.v[Map]=2;} static Engine e;e.init(fs);float x;int i=0;
 while(fread(&x,4,1,stdin)){
  double l=x,r=x;e.process(l,r,p,-1,-1);
  float z[4]={float(l),float(e.frequency),float(e.target),float(1200*log2(e.ratio))};
  fwrite(z,4,4,stdout);i++;
 }
}
