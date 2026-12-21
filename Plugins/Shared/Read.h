// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>
namespace shared {
// Lagrange de 4 pontos. Posicao inteira sai exata.
inline float interp4(float a,float b,float c,float d,float f){
 const float q=c-b;
 return b+f*(q+(f-1)*(.5f*(d-2*c+b)+(f-2)*(d-a-3*q)*(1.f/6)));
}
// Leitura de 8 pontos (sinc com janela de Kaiser): a posicao entre duas amostras quase nao escurece o som.
// O cubico de 4 pontos perde 2,5 dB em 15 kHz no meio do caminho, e a interpolacao linear, 5 dB.
struct Sinc8{
 static constexpr int P=256;float k[P+1][8];
 Sinc8(){
  auto bessel=[](double x){double s=1,t=1;for(int n=1;n<24;n++){t*=x*x/(4.*n*n);s+=t;}return s;};
  for(int p=0;p<=P;p++){double w[8],sum=0;const double f=p/double(P);
   for(int j=0;j<8;j++){const double x=j-3-f,a=3.14159265358979323846*x,u=x/4.;w[j]=(std::abs(x)<1.e-9?1:std::sin(a)/a)*(std::abs(u)<1?bessel(4.*std::sqrt(1-u*u)):0);sum+=w[j];}
   for(int j=0;j<8;j++)k[p][j]=float(w[j]/sum);}
 }
 // at(j) devolve a amostra j-3 posicoes depois da base; f, de 0 a 1, e a distancia da base ate o ponto lido.
 template<class At> double read(double f,At at)const{const double q=f*P;const int p=std::min(P-1,int(q));const double g=q-p;double s=0;for(int j=0;j<8;j++)s+=(k[p][j]+g*(k[p+1][j]-k[p][j]))*at(j);return s;}
};
inline const Sinc8 sinc8;
}
