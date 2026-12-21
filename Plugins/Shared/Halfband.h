// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
namespace shared {
// Dobra ou divide a taxa com dois ramos passa-tudo (meia banda eliptica de fase minima): corta acima da faixa com
// poucas amostras de atraso em vez das 24 do banco linear, entao o Dist nao precisa declarar latencia.
template<int N> struct Halfband{
 float k[N]={},up[N][2]={},down[N][2]={};
 void design(double transition){
  const double pi=3.141592653589793,t=std::tan((1-2*transition)*pi/4),m=t*t,s=std::pow(1-m*m,.25),e=.5*(1-s)/(1+s),e4=e*e*e*e,q=e*(1+e4*(2+e4*(15+150*e4)));
  for(int i=0;i<N;i++){double a=0,b=.5;const double w=(i+1)*pi/(2*N+1);
   for(int j=0;j<12;j++)a+=(j&1?-1:1)*std::pow(q,j*(j+1))*std::sin((2*j+1)*w);
   for(int j=1;j<12;j++)b+=(j&1?-1:1)*std::pow(q,j*j)*std::cos(2*j*w);
   const double r=a*std::pow(q,.25)/b,r2=r*r,x=std::sqrt((1-r2*m)*(1-r2/m))/(1+r2);k[i]=float((1-x)/(1+x));}
 }
 void clear(){for(int i=0;i<N;i++)up[i][0]=up[i][1]=down[i][0]=down[i][1]=0;}
 float branch(float(&z)[N][2],int first,float x){for(int i=first;i<N;i+=2){const float y=k[i]*(x-z[i][1])+z[i][0];z[i][0]=x;z[i][1]=y;x=y;}return x;}
 void raise(float x,float&a,float&b){a=branch(up,0,x);b=branch(up,1,x);}
 float lower(float a,float b){return .5f*(branch(down,0,b)+branch(down,1,a));}
};
}
