// SPDX-License-Identifier: GPL-3.0-only
// Prisma Tape: tres gravadores num plugin, cada um com o seu carater.
//  Studio : fita de estudio, tipos A (limpo), B (encorpado) e C (colorido) em tres velocidades. So impares no A; o grave satura antes.
//  Ferrite: fita usada como dinamica: densidade, saturacao e teto macio.
//  Momo   : harmonicos escolhidos, do par ao impar, com corpo e brilho.
// Motor proprio. As leis miram medidas de caixa-preta (docs/REFERENCIAS.md): 3o harmonico por nivel e frequencia e ganho no topo.
// A parte nao linear roda em 4x e volta como diferenca para o sinal seco: sem cor, a saida e a entrada atrasada em 24 amostras.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "Resample.h"
namespace fita{
using ox::Frame;
enum {Model,In,Mix,Out,Match,Kind,Speed,Amount,High,Flutter,Cross,Dens,Sat,Lim,Rec,Harm,Color,Body,Tone,
 Voicing,Classe,Side,Moda,Noise,Run,Count};
constexpr int BaseCount=Voicing; // gravados por posicao; parametro novo entra depois
enum {Studio,Ferrite,Momo};
struct Spec{const char* name;float lo,hi,def,step;};
constexpr Spec spec[]={{"Model",0,2,0,1},{"Input",-18,18,0,.1f},{"Mix",0,100,100,1},{"Output",-18,18,0,.1f},{"Level Match",0,1,0,1},
 {"Tape type",0,2,0,1},{"Speed",0,2,1,1},{"Amount",0,100,50,1},{"High",-6,6,0,.1f},{"Flutter",0,100,0,1},{"Crosstalk",0,100,0,1},
 {"Density",0,100,35,1},{"Saturation",0,100,40,1},{"Limiter",0,100,0,1},{"Recovery",40,600,180,1},
 {"Harmonics",0,100,40,1},{"Color",-100,100,0,1},{"Body",-6,6,0,.1f},{"Tone",-6,6,0,.1f},
 {"Voicing",0,1,1,1},{"Saturation class",0,1,0,1},{"SC Filter",0,200,0,1},{"MoMa mode",0,3,0,1},{"Noise",0,1,0,1},{"Run",0,1,1,1}};
static_assert(sizeof(spec)/sizeof(spec[0])==Count);
inline float legacy(int i){return i==Voicing?0.f:spec[i].def;} // projeto salvo antes da 2.2 continua na lei antiga
inline float dbgain(float d){return std::exp(.11512925465f*d);}
// tanh racional: suave ate a segunda derivada em 3, onde encosta em 1.
inline float satura(float x){x=std::clamp(x,-3.f,3.f);const float u=x*x;return x*(27+u)/(27+9*u);}
// Tudo o que muda o som, ja como numero continuo: trocar tipo ou velocidade desliza em vez de saltar.
struct Lei{
 float g=1,odd=0,even=0;      // empurro, impares e pares
 float pl=0,ph=0;             // enfase antes da fita no grave e no agudo, desfeita depois
 float ql=0,qh=0;             // resposta linear: grave e agudo
 float cross=0,dens=0,lim=0,teto=1,flutter=0;
 static constexpr int N=12;float* v(){return &g;}const float* v()const{return &g;}
 // Curva estatica da fita, sem os filtros: a mesma conta do motor e do desenho.
 float cor(float z)const{const float t=z*g,u=t*t;return odd*(satura(t)/g-z)+even*u/(1+u)/g;}
 float topo(float y)const{const float q=y/teto,u=q*q;return y+lim*(y/std::sqrt(std::sqrt(1+u*u))-y);}
};
static_assert(sizeof(Lei)==Lei::N*sizeof(float));
inline Lei lei(const float* p){
 Lei a;const int m=int(p[Model]);
 auto quanto=[](float k){k=1-k;k*=k;return 1-k*k;}; // some junto com o botao, sem degrau
 if(m==Studio){
  const int t=int(p[Kind]),s=int(p[Speed]);const float k=p[Amount]*.01f,q=quanto(k);
  constexpr float gt[]={1.386f,1.72f,2.35f},gs[]={1.26f,1.f,.8f},ev[]={0,.06f,.15f},pl[]={.585f,1.f,.41f},ph[]={-.16f,-.25f,.12f};
  constexpr float bump[]={1.2f,.6f,0},corpo[]={0,.6f,.9f},queda[]={-3,-1,0},veu[]={0,-.5f,-1.5f};
  a.g=gt[t]*gs[s]*dbgain(-14*(1-k));a.odd=q;a.even=q*ev[t];a.pl=pl[t];a.ph=ph[t];
  a.ql=dbgain(q*(bump[s]+corpo[t]))-1;a.qh=dbgain(q*(queda[s]+veu[t])+p[High])-1;a.cross=p[Cross]*.0015f;a.flutter=p[Flutter]*.01f;
 }else if(m==Ferrite){
  const float k=p[Sat]*.01f,q=quanto(k),l=p[Lim]*.01f;
  a.g=2.2f*dbgain(-14*(1-k));a.odd=q;a.even=.08f*q;a.ph=.41f;a.dens=p[Dens]*.01f;a.lim=std::min(1.f,8*l);a.teto=dbgain(-6*l);
 }else{
  const float k=p[Harm]*.01f,q=quanto(k),c=p[Color]*.01f;
  a.g=2.4f*dbgain(-16*(1-k));a.odd=q*std::min(1.f,1+c);a.even=.6f*q*std::min(1.f,1-c);a.ql=dbgain(p[Body])-1;a.qh=dbgain(p[Tone])-1;
 }
 return a;}
struct Engine{
 ox::Bank bank;ox::History input,down[4],align;float sr=48000;
 std::atomic<float> entra[2]{},sai[2]{},ganho{1}; // medidores
 Lei now;int model=-1;float fade=1,mix=1,gi=1,go=-1,env=0,gr=1,matchGain=1;double dryPower=0,wetPower=0;
 struct Canal{float x1=0,y1=0,t1=0,half=0,dc=0,pl=0,ph=0,dl=0,dh=0,ql=0,qh=0;} c[2];
 Frame volta[256]{};int pos=0;double wow=0,flut=0,treme=0; // linha da oscilacao de velocidade
 void limpa(){for(auto& k:c)k=Canal{};env=0;gr=1;}
 void init(float fs){sr=fs;bank.init();input=align={};for(auto& h:down)h={};limpa();model=-1;fade=1;go=-1;matchGain=1;dryPower=wetPower=0;pos=0;wow=flut=treme=0;for(auto& f:volta)f={};for(int k=0;k<2;k++)entra[k]=sai[k]=0;ganho=1;}
 void process(float* l,float* r,int n,const float* p){
  auto pole=[&](float f){return 1-std::exp(-6.2831853f*std::min(f,1.6f*sr)/(4*sr));};
  if(model<0){model=int(p[Model]);now=lei(p);mix=p[Mix]*.01f;gi=dbgain(p[In]);}
  float q[Count];std::copy(p,p+Count,q);
  const float fall=1/(.004f*sr),sobe=1/(.012f*sr),hp=pole(9),um=1-std::exp(-1/(.005f*sr));
  const float atk=1-std::exp(-1/(.004f*sr)),rel=1-std::exp(-1/(.001f*p[Rec]*sr));
  const bool equal=p[Match]>.5f;const float powerRate=1-std::exp(-2.5f/sr),matchRate=1-std::exp(-6.f/sr);
  float kpl=0,kph=0,kdl=0,kdh=0,kql=0,kqh=0,goStep=0,pe[2]={},ps[2]={},menor=2;const float esc=sr/48000;
  for(int i=0;i<n;i++){
   if(model!=int(p[Model])){fade-=fall;if(fade<=0){fade=0;model=int(p[Model]);q[Model]=p[Model];now=lei(p);limpa();}} // troca de modelo: a cor some, troca e volta
   else if(fade<1)fade=std::min(1.f,fade+sobe);
   if(i%16==0){
    const int m=std::min(16,n-i);const float s=1-std::exp(-125.f*m/sr);q[Model]=float(model);const Lei a=lei(q);
    for(int k=0;k<Lei::N;k++)now.v()[k]+=s*(a.v()[k]-now.v()[k]);
    const float next=dbgain(p[Out]);if(go<0)go=next;goStep=s*(next-go)/m;
    const float fl=model==Ferrite?200.f:140.f,fh=model==Ferrite?4000.f:3000.f;
    kpl=pole(fl);kph=pole(fh);kdl=pole(fl*(1+now.pl));kdh=pole(fh/(1+now.ph));kql=pole(model==Momo?150.f:90.f);kqh=pole(model==Momo?5000.f:9000.f);
   }
   gi+=um*(dbgain(p[In])-gi);mix+=um*(p[Mix]*.01f-mix);
   const Frame seco{l[i],r?r[i]:l[i]};pe[0]=std::max(pe[0],std::abs(seco.l));pe[1]=std::max(pe[1],std::abs(seco.r));
   const Frame raw=seco*gi;input.push(raw);align.push(raw);const Frame dry=align.get(24);
   // Densidade: sobe o baixo e segura o alto em torno de -12 dBFS; os dois lados andam juntos.
   const float level=raw.peak();env+=(level-env)*(level>env?atk:rel);
   const float alvo=now.dens<1e-5f?1:(1+6*now.dens*.19f)/(1+6*now.dens*std::max(0.f,env-.06f)),gAntes=gr;gr=alvo;menor=std::min(menor,gr);
   Frame res;
   for(int k=0;k<4;k++){
    const Frame a=bank.read(input,k);const float x[]={a.l,a.r},g=gAntes+(gr-gAntes)*(k+1)*.25f,meio=.5f*(a.l+a.r);float out[2];
    for(int j=0;j<2;j++){Canal& z=c[j];
     const float y=(x[j]+now.cross*(2*meio-2*x[j]))*g;
     z.pl+=kpl*(y-z.pl);float e=y+now.pl*z.pl;z.ph+=kph*(e-z.ph);e+=now.ph*(e-z.ph);
     const float meia=now.cor(.5f*(z.t1+e));float d=.25f*(z.half+meia)+.5f*now.cor(z.t1);z.half=meia;z.t1=e;
     z.dh+=kdh*(d-z.dh);d-=now.ph/(1+now.ph)*(d-z.dh);z.dl+=kdl*(d-z.dl);d-=now.pl/(1+now.pl)*z.dl;
     z.dc+=hp*(d-z.dc);float o=z.y1+d-z.dc;z.y1=y;
     z.ql+=kql*(o-z.ql);o+=now.ql*z.ql;z.qh+=kqh*(o-z.qh);o+=now.qh*(o-z.qh);
     out[j]=now.lim>0?now.topo(o):o;}
    down[k].push({out[0]-c[0].x1,out[1]-c[1].x1});c[0].x1=x[0];c[1].x1=x[1];res=res+bank.write(down[k],k-1)*.25f;}
   Frame wet=dry+res;
   dryPower+=powerRate*(double(dry.l)*dry.l+double(dry.r)*dry.r-dryPower);wetPower+=powerRate*(double(wet.l)*wet.l+double(wet.r)*wet.r-wetPower);
   if(equal){if(dryPower>2e-8&&wetPower>2e-9)matchGain+=matchRate*(std::clamp(float(std::sqrt(dryPower/wetPower)),.1f,10.f)-matchGain);}
   else if(matchGain!=1){matchGain+=4*matchRate*(1-matchGain);if(std::abs(matchGain-1)<1e-5f)matchGain=1;}
   const float m=mix*fade;Frame y{(dry.l+m*(wet.l*matchGain-dry.l))*go,(dry.r+m*(wet.r*matchGain-dry.r))*go};go+=goStep;
   // Oscilacao de velocidade (wow e flutter) sobre a saida inteira: com Mix parcial nao faz filtro pente.
   volta[pos]=y;
   if(now.flutter>1e-4f){wow+=6.283185307*.55/sr;flut+=6.283185307*6.3/sr;treme+=6.283185307*17.01/sr;if(treme>6.283185307)treme-=6.283185307;if(wow>6.283185307)wow-=6.283185307;if(flut>6.283185307)flut-=6.283185307;
    const float d=std::min(220.f,esc*now.flutter*float(9+6*std::sin(wow)+.9*std::sin(flut)+.5*std::sin(treme)));const int b=int(d);const float f=d-b;
    auto le=[&](int k){return volta[(pos-std::max(0,k))&255];};const Frame a0=le(b-1),a1=le(b),a2=le(b+1),a3=le(b+2);
    auto h=[f](float w,float x,float yy,float z){const float c1=.5f*(yy-w),c2=w-2.5f*x+2*yy-.5f*z,c3=.5f*(z-w)+1.5f*(x-yy);return ((c3*f+c2)*f+c1)*f+x;};
    y={h(a0.l,a1.l,a2.l,a3.l),h(a0.r,a1.r,a2.r,a3.r)};}
   pos=(pos+1)&255;
   l[i]=y.l;if(r)r[i]=y.r;ps[0]=std::max(ps[0],std::abs(y.l));ps[1]=std::max(ps[1],std::abs(r?y.r:y.l));
  }
  auto sobePico=[](std::atomic<float>& a,float x){if(x>a.load(std::memory_order_relaxed))a.store(x,std::memory_order_relaxed);};
  for(int k=0;k<2;k++){sobePico(entra[k],pe[k]);sobePico(sai[k],ps[k]);}ganho.store(menor,std::memory_order_relaxed);
 }
};
}
