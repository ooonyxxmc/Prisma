// SPDX-License-Identifier: GPL-3.0-only
// SMOOTH: supressor de ressonancias. Acha o que sobra acima dos vizinhos no espectro e abaixa so ali, sem latencia.
// A analise roda numa janela de ~43 ms; o corte e um banco de sinos de 1/8 de oitava, e so os sinos em uso sao calculados.
// Os vizinhos sao medidos pelo topo, nao pela media: os harmonicos de uma voz normal estao todos na mesma altura e nao contam como sobra.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>
#include "Filters.h"
namespace prism {
struct Suave {
 static constexpr int B=54;static constexpr double Baixo=140,PorOitava=8,Sino=7; // 140 Hz a 13,8 kHz
 static double hz(int b){return Baixo*std::pow(2.,b/PorOitava);}
 double fs=48000;int F=2048,salto=256,w=0,conta=0,bandas=B;bool viva=false;
 std::vector<Pair> fila;std::vector<std::complex<double>> z,giro;std::vector<double> janela,pot;
 double pesos[B][B]{},alvo[B]{},corte[B]{},ganho[B]{},passo[B]{},pre[B]{};Coef c[B];Filter f[B][2];
 std::atomic<float> mostra[B]{};
 void prepara(double taxa){fs=taxa;F=2048;while(F<fs*.0427*.75)F*=2;salto=std::max(16,int(fs/187.5));salto-=salto%16;fila.assign(size_t(F),{});z.assign(size_t(F),{});giro.resize(size_t(F/2));janela.resize(size_t(F));pot.assign(size_t(F/2+1),0);
  for(int i=0;i<F/2;i++)giro[size_t(i)]=std::polar(1.,-6.283185307179586*i/F);
  for(int i=0;i<F;i++)janela[size_t(i)]=(.5-.5*std::cos(6.283185307179586*i/F))*4/F; // tom de amplitude 1: pico 1 no espectro
  bandas=0;while(bandas<B&&hz(bandas)<.42*fs)bandas++;
  for(int b=0;b<B;b++)pre[b]=std::tan(3.14159265358979*std::min(.475,hz(b)/fs));
  for(int a=0;a<B;a++)for(int b=0;b<B;b++)pesos[a][b]=db(std::sqrt(Coef::analog(hz(a)/hz(b),Sino,0,amp(-3.))))/-6; // quanto o sino b abaixa no centro de a
  limpa();}
 void limpa(){std::fill(fila.begin(),fila.end(),Pair{});w=conta=0;viva=false;for(int b=0;b<B;b++){alvo[b]=corte[b]=ganho[b]=passo[b]=0;mostra[b]=0;for(auto& k:f[b])k={};c[b]={};}}
 void analisa(double depth,double sharp){
  for(int i=0,j=0;i<F;i++){const Pair& p=fila[size_t((w+i)&(F-1))];z[size_t(j)]={p.l*janela[size_t(i)],p.r*janela[size_t(i)]};int bit=F>>1;while(bit&&(j&bit)){j^=bit;bit>>=1;}j^=bit;}
  for(int m=2;m<=F;m*=2){const int s=F/m;for(int j=0;j<F;j+=m)for(int k=0;k<m/2;k++){const auto g=giro[size_t(k*s)],q=z[size_t(j+k+m/2)];const std::complex<double> t(q.real()*g.real()-q.imag()*g.imag(),q.real()*g.imag()+q.imag()*g.real()),u=z[size_t(j+k)];z[size_t(j+k)]=u+t;z[size_t(j+k+m/2)]=u-t;}}
  for(int k=0;k<=F/2;k++)pot[size_t(k)]=.5*(std::norm(z[size_t(k)])+std::norm(z[size_t((F-k)&(F-1))])); // L e R juntos
  // Nivel de cada banda: energia dentro de 1/8 de oitava; no grave, onde a banda e menor que uma raia, a raia mais alta em volta.
  double n[B],e[B];const double raia=fs/F;
  for(int b=0;b<bandas;b++){const double lo=hz(b)*.9576/raia,hi=hz(b)*1.0443/raia;double s=0;const int a=std::max(1,int(std::ceil(lo))),d=std::min(F/2-1,int(hi));
   if(d-a>=2){for(int k=a;k<=d;k++)s+=pot[size_t(k)];s/=1.5;}else for(int k=std::max(1,int(lo));k<=std::min(F/2-1,int(hi)+1);k++)s=std::max(s,pot[size_t(k)]);n[b]=4.342944819*std::log(s+1e-12);}
  const int perto=2+int(std::lround(3*(1-sharp))),longe=perto+7;
  for(int b=0;b<bandas;b++){double lado[2]={-200,-200};for(int k=perto;k<=longe;k++){if(b-k>=0)lado[0]=std::max(lado[0],n[b-k]);if(b+k<bandas)lado[1]=std::max(lado[1],n[b+k]);}
   const double base=lado[0]<-190?lado[1]:lado[1]<-190?lado[0]:.5*(lado[0]+lado[1]),so=std::max(lado[0],lado[1]);
   // Na primeira oitava ha poucas raias e a leitura oscila: pede 2 dB a mais. O teto evita apagar um som que e uma nota so.
   // Precisa passar da media dos dois lados e tambem do lado mais alto: rampa e queda normais do espectro nao sao ressonancia.
   // Um lado muito abaixo do outro e a borda de um som filtrado, nao um pico: a folga cai de 4 para 1 dB.
   const double folga=4-3*std::clamp((std::abs(lado[0]-lado[1])-12)/12,0.,1.);
   const double sobra=std::min(n[b]-base,n[b]-so+folga)-(b<PorOitava?5:3);e[b]=n[b]>-78&&sobra>0?std::min(6+9*depth,2.2*depth*sobra*std::min(1.,(n[b]+78)/12)):0;}
  // Sharpness baixa alarga o corte para os vizinhos.
  const double r=.75*(1-sharp);for(int b=0;b<bandas;b++){double m=e[b];for(int k=1;k<=2;k++)for(int s:{-k,k})if(b+s>=0&&b+s<bandas)m=std::max(m,e[b+s]*std::pow(r,k));alvo[b]=m;}}
 // Sinos vizinhos se somam: acha os ganhos que, juntos, dao o corte pedido.
 void reparte(){double g[B]{};for(int v=0;v<5;v++)for(int a=0;a<bandas;a++){double s=0;for(int b=std::max(0,a-10);b<std::min(bandas,a+11);b++)s+=pesos[a][b]*g[b];g[a]=std::max(0.,g[a]+.8*(corte[a]-s));}
  const double n=salto/16.;for(int b=0;b<bandas;b++)passo[b]=(g[b]-ganho[b])/n;}
 Pair tick(Pair x,bool ligado,double depth,double sharp){
  if(!ligado&&!viva)return x;
  if(ligado)viva=true;
  fila[size_t(w)]=x;w=(w+1)&(F-1);
  if(conta%16==0){
   if(conta>=salto)conta=0;
   if(!conta){if(ligado)analisa(depth,sharp);else std::fill_n(alvo,B,0.);const double ms=1000*salto/fs,sobe=1-std::exp(-ms/8),desce=1-std::exp(-ms/60);bool resta=false;
    for(int b=0;b<bandas;b++){corte[b]+=(alvo[b]>corte[b]?sobe:desce)*(alvo[b]-corte[b]);if(corte[b]<.01&&alvo[b]<=0)corte[b]=0;mostra[b].store(float(corte[b]),std::memory_order_relaxed);resta|=corte[b]>0||ganho[b]>.02;}
    reparte();if(!ligado&&!resta){limpa();return x;}}
   for(int b=0;b<bandas;b++){const double antes=ganho[b];ganho[b]=std::max(0.,antes+passo[b]);if(ganho[b]<=.01&&passo[b]<=0){if(antes>0){ganho[b]=0;for(auto& k:f[b])k={};}continue;}if(ganho[b]!=antes)c[b].set(pre[b],Sino,0,-ganho[b]);}}
  conta++;
  for(int b=0;b<bandas;b++)if(ganho[b]>0){x.l=f[b][0].run(x.l,c[b]);x.r=f[b][1].run(x.r,c[b]);}
  return x;}
};
}
