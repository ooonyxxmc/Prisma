// SPDX-License-Identifier: GPL-3.0-only
// Prisma Tape, lei 2.2: SoftTube, Ferric e Moma.
// Formulas proprias ajustadas a medidas de caixa-preta (docs/REFERENCIAS.md): curva de transferencia, resposta e tempos.
//  SoftTube: tipos A, B e C. O botao Amount vale 6 dB de empurro a cada 10%; ate a metade quase so a resposta da fita aparece.
//  Ferric  : dinamica (sobe o baixo, segura o alto), saturacao e limitador. Em Mod o empurro recua quando o grave cresce; em Class, nao. O grave satura inteiro e o resto, 9 dB a menos,
//            em caminhos separados: o grave nao modula a voz.
//  Moma    : quantidade, mistura e quatro cores. Glue e aberto, Mojo e escuro; Even dobra so um lado da onda, Odd os dois.
#pragma once
#include "Engine.h"
#include "../../Shared/Filters.h"
#include <array>
#include <vector>
namespace fita{
// Curva parada, guardada como r(t)/t: residuo sobre o sinal, inclinacao 1 na origem. Eixo comprimido u/(1+u).
struct Curva{
 static constexpr int N=2048;std::array<float,N+2> lado[2];
 template<class F> explicit Curva(F f){const double e=1e-4;
  for(int s=0;s<2;s++)for(int i=0;i<N+2;i++){const double w=std::min(i/double(N),.9995),u=std::max(e,w/(1-w)),t=s?-u:u;lado[s][size_t(i)]=float(f(t)/t-1);}
  for(auto& l:lado)l[0]=0;}
 float residuo(float t)const{const float u=std::abs(t),w=u/(1+u)*N;const int i=std::min(N,int(w));const auto& l=lado[t<0];return t*(l[size_t(i)]+(w-i)*(l[size_t(i)+1]-l[size_t(i)]));}
};
enum Cor{SoftA,SoftB,SoftC,FerMod,FerClass,GlueEven,GlueOdd,MojoEven,MojoOdd,Cores};
inline const Curva& curva(int c){
 using std::pow;using std::exp;using std::abs;
 // dobra: reta de inclinacao a, com 1 na origem, menos um patamar k
 static auto dobra=[](double t,double a,double t0,double p,double k,double t1,double q){const double u=abs(t),v=std::min(1e9,pow(u/t1,q));return std::copysign(a*u+(1-a)*u*exp(-std::min(300.,pow(u/t0,p)))-k*v/(1+v),t);};
 static auto duro=[](double t){return t/pow(1+pow(abs(t)/.88,10),.1);};
 static auto ferro=[](double t){return t*(.4068+.5932/pow(1+pow(abs(t)/.4885,2.2334),.8103));};
 static const Curva l[Cores]={
  Curva([](double t){return t*(.2068+.7932/pow(1+pow(abs(t)/.6559,2.4759),1.0761));}),
  Curva([](double t){return (duro(t+.03)-duro(.03));}),
  Curva([](double t){return t/pow(1+pow(abs(t)/.36,3.6),1/3.6);}),
  Curva(ferro),Curva(ferro),
  Curva([](double t){return t>0?t:dobra(t,1,1,2,1.0346,1.0886,3.58);}),
  Curva([](double t){return dobra(t,.5201,.8698,1.7494,.1634,.8204,5.74);}),
  Curva([](double t){return t>0?t:dobra(t,1,1,2,3,2.2,2.2);}),
  Curva([](double t){return dobra(t,.526,1.64,2.0329,.6773,1.0397,2.7036);})};
 return l[c];}
inline int corDe(const float* p){const int m=int(p[Model]);return m==0?SoftA+int(p[Kind]):m==1?FerMod+int(p[Classe]):GlueEven+int(p[Moda]);}
// Resposta de cada cor em torno de 1 kHz; tipo 0 sino, 1 prateleira grave, 2 aguda, 3 passa-altas, 9 passa-baixas de um polo.
struct Faixa{double hz=0,q=.5,db=0;int tipo=-1;};
inline std::array<Faixa,5> resposta(int c,int vel){
 std::array<Faixa,5> f{};int n=0;auto poe=[&](double hz,double q,double db,int t){f[size_t(n++)]={hz,q,db,t};};
 if(c<=SoftC&&vel==2)poe(12000,.5,2.2,2);
 switch(c){case SoftA:poe(20,.5,-.7,1);break;case SoftB:poe(150,.55,2.1,1);poe(20,.6,-1.8,1);poe(16000,.6,1.1,2);break;
  case SoftC:poe(500,.5,-.9,1);if(vel==1)poe(49,1,1.4,0);if(vel==2)poe(35,.8,0,3);break;
  case GlueEven:poe(6000,.5,-.8,2);break;case GlueOdd:poe(11000,.5,-.7,2);break;case MojoEven:case MojoOdd:poe(3900,0,0,9);break;default:break;}
 return f;}
// Ganho da dinamica do Ferric em dB, para um nivel de pico em dBFS ja pesado pelo detector.
inline float dinamica(float d,float nivel){
 constexpr float sobe[]={0,.33f,1.07f,2.62f,5.44f,5.44f},desde[]={-6,-11,-19,-27,-33,-33},rampa[]={0,.10f,.13f,.17f,.25f,.25f};
 const float k=std::clamp(d,0.f,1.f)*4;const int i=int(k);const float f=k-i;auto l=[&](const float* t){return t[i]+f*(t[i+1]-t[i]);};
 const float x=(nivel-l(desde))/2.5f;return l(sobe)-l(rampa)*2.5f*(x>30?x:std::log1p(std::exp(x)));}
inline float limita(float l,float nivel){const float x=(nivel+10)/2.5f;return -l*.17f*2.5f*(x>30?x:std::log1p(std::exp(x)));}
struct Ajuste{float g=1,pl=0,ph=0,sub=1,vol=1,cross=0,flutter=0,dyn=0,lim=0;static constexpr int N=9;float* v(){return &g;}const float* v()const{return &g;}};
static_assert(sizeof(Ajuste)==Ajuste::N*sizeof(float));
inline Ajuste ajuste(const float* p){
 Ajuste a;const int c=corDe(p);
 if(c<=SoftC){constexpr float pl[]={.585f,1.1f,-.9f},ph[]={-.1f,-.3f,-.1f};a.g=std::pow(10.f,3*(p[Amount]*.01f-1));a.pl=pl[c];a.ph=ph[c];a.cross=p[Cross]*.0015f;a.flutter=p[Flutter]*.01f;}
 else if(c<=FerClass){const float s=p[Sat]*.01f;a.g=dbgain(-12*(1-s));a.sub=.355f;a.vol=dbgain((c==FerMod?1.04f:.72f)*s*s);a.dyn=p[Dens]*.01f;a.lim=p[Lim]*.01f;}
 else{constexpr float vol[]={0,.48f,.07f,1.f};a.g=std::pow(10.f,.97f*p[Harm]*.01f);a.vol=dbgain(vol[c-GlueEven]);}
 return a;}
struct Nova{
 ox::Bank bank;ox::History input,down[4],align;float sr=48000;
 std::atomic<float> entra[2]{},sai[2]{},vu[2]{},ganho{1},teto{1};
 Ajuste now;int cor=-1,vel=1;float fade=1,mix=1,gi=1,go=1,gr=1,matchGain=1,high=0,ruido=0,anda=1;double dryPower=0,wetPower=0;
 struct Canal{float x1=0,y1=0,t1=0,half=0,h1=0,halfH=0,dc=0,pl=0,ph=0,dl=0,dh=0,low=0,hp=0,sc=0,lp=0;double u1=0,w1=0;prism::Filter f[6];} c[2];
 prism::Coef k[6];Faixa faixa[6];double um0=0,um1=0;float pico=0,env=0,envL=0,grave=0,envG=0,recuo=1,solta=1,vuNow[2]={};unsigned semente=1;
 std::vector<Frame> volta;unsigned pos=0;double wow=0,flut=0,treme=0,atraso=0;float rosa[2]={};
 void limpa(){for(auto& q:c)q=Canal{};pico=env=envL=grave=envG=0;gr=recuo=solta=1;}
 void escolhe(const float* p){cor=corDe(p);vel=int(p[Speed]);const auto f=resposta(cor,vel);for(int i=0;i<5;i++){faixa[i]=f[size_t(i)];if(faixa[i].tipo==9){const double t=std::tan(3.14159265358979*std::min(faixa[i].hz,.45*sr)/sr);um0=t/(1+t);um1=(1-t)/(1+t);}else if(faixa[i].tipo>=0)k[i].set(std::tan(3.14159265358979*std::min(faixa[i].hz,.45*sr)/sr),faixa[i].q,faixa[i].tipo,faixa[i].db);}
  now=ajuste(p);trim(p[High]);}
 void trim(float db){high=db;faixa[5].tipo=cor<=SoftC&&std::abs(db)>1e-3f?2:-1;k[5].set(std::tan(3.14159265358979*(db<0?8500:4500)/sr),.5,2,db*(db<0?1.6:.9));}
 void init(float fs){sr=fs;for(int i=0;i<Cores;i++)curva(i);bank.init();input=align={};for(auto& h:down)h={};limpa();cor=-1;fade=1;matchGain=1;dryPower=wetPower=0;ruido=0;anda=1;atraso=0;wow=flut=treme=0;pos=0;
  unsigned n=1024;while(n<.2f*sr)n*=2;volta.assign(n,Frame{});for(int i=0;i<2;i++)entra[i]=sai[i]=vu[i]=vuNow[i]=rosa[i]=0;ganho=teto=1;}
 void process(float* l,float* r,int n,const float* p){
  auto pole=[&](float f){return 1-std::exp(-6.2831853f*std::min(f,1.6f*sr)/(4*sr));};auto base=[&](float f){return 1-std::exp(-6.2831853f*f/sr);};auto tempo=[&](float ms){return 1-std::exp(-1000/(ms*sr));};
  if(cor<0){escolhe(p);mix=p[Mix]*.01f;gi=dbgain(p[In]);go=dbgain(p[Out]);anda=p[Run]>.5f?1.f:0.f;ruido=p[Noise];}
  const int quer=corDe(p),querVel=int(p[Speed]);
  const float fall=1/(.004f*sr),sobe=1/(.012f*sr),hp=pole(9),um=tempo(5),kp=1-tempo(2),atk=tempo(8),rel=tempo(2.3f+.092f*p[Rec]),atkL=tempo(1),relL=tempo(50),h600=base(600),l2k=base(2500),k250=base(250),hsc=base(std::max(1.f,p[Side]));
  const bool equal=p[Match]>.5f,sc=p[Side]>.5f;const float powerRate=1-std::exp(-2.5f/sr),matchRate=1-std::exp(-6.f/sr),vuRate=tempo(65);
  const float kSplit=pole(250),kfl=pole(140),kfh=pole(3000);float kdl=0,kdh=0,pe[2]={},ps[2]={},menor=2,menorL=2;const Curva* cv=&curva(cor);const unsigned mask=unsigned(volta.size()-1);
  for(int i=0;i<n;i++){
   if(cor!=quer||(vel!=querVel&&cor<=SoftC)){fade-=fall;if(fade<=0){fade=0;limpa();escolhe(p);cv=&curva(cor);}} // a cor some, troca e volta
   else if(fade<1)fade=std::min(1.f,fade+sobe);
   if(i%16==0){const float s=1-std::exp(-125.f*std::min(16,n-i)/sr);
    if(cor==quer){const Ajuste a=ajuste(p);for(int j=0;j<Ajuste::N;j++)now.v()[j]+=s*(a.v()[j]-now.v()[j]);if(high!=p[High]){const float v=high+s*(p[High]-high);trim(std::abs(v-p[High])<.01f?p[High]:v);}}
    kdl=pole(140*(1+now.pl));kdh=pole(3000/(1+now.ph));}
   gi+=um*(dbgain(p[In])-gi);go+=um*(dbgain(p[Out])-go);mix+=um*(p[Mix]*.01f-mix);
   const Frame seco{l[i],r?r[i]:l[i]};pe[0]=std::max(pe[0],std::abs(seco.l));pe[1]=std::max(pe[1],std::abs(seco.r));
   const Frame raw=seco*gi;input.push(raw);align.push(raw);const Frame dry=align.get(24);
   float g1=1,r1=1;
   if(cor==FerMod||cor==FerClass){float nivel=0;const float x[]={raw.l,raw.r}; // o detector ouve os medios: grave e ar puxam menos
    for(int j=0;j<2;j++){Canal& z=c[j];z.hp+=h600*(x[j]-z.hp);float d=x[j]-z.hp;if(sc){z.sc+=hsc*(d-z.sc);d-=z.sc;}z.lp+=l2k*(d-z.lp);nivel=std::max(nivel,std::abs(z.lp));}
    pico=std::max(1.27f*nivel,pico*kp);env+=(pico-env)*(pico>env?atk:rel);const float cheio=raw.peak();envL+=(cheio-envL)*(cheio>envL?atkL:relL);
    const float topo=dinamica(now.dyn,-120),dB=dinamica(now.dyn,20*std::log10(env+1e-6f)),lm=limita(now.lim,20*std::log10(envL+1e-6f));
    menor=std::min(menor,dbgain(dB-topo));menorL=std::min(menorL,dbgain(lm));g1=dbgain(dB+lm);
    grave+=k250*(.5f*(raw.l+raw.r)-grave);const float a=std::abs(grave)*g1;envG+=(a-envG)*(a>envG?atkL:relL);if(cor==FerMod){const float e=std::max(envG,0.f);r1=1/(1+1.3f*std::pow(now.g,1.7f)*1.6f*e*e);}}
   const float gAntes=gr;gr=g1;recuo=r1;solta=std::pow(recuo,.55f);Frame res;
   const bool divide=now.sub<.999f;const float g=now.g*recuo,ig=1/g,gh=now.g*now.sub,igh=1/gh,ql=now.ph/(1+now.ph),qg=now.pl/(1+now.pl);
   for(int q=0;q<4;q++){
    const Frame a=bank.read(input,q);const float x[]={a.l,a.r},ga=gAntes+(gr-gAntes)*(q+1)*.25f,meio=.5f*(a.l+a.r);float out[2];
    for(int j=0;j<2;j++){Canal& z=c[j];const float y=(x[j]+now.cross*(2*meio-2*x[j]))*ga;
     // media de meio passo na curva: segura a dobra sem mais superamostragem
     auto passa=[&](float e,float& t1,float& half,float gg,float inv){const float meia=cv->residuo(.5f*(t1+e)*gg)*inv,d=.25f*(half+meia)+.5f*cv->residuo(t1*gg)*inv;half=meia;t1=e;return d;};
     float d;
     if(divide){z.low+=kSplit*(y-z.low);const float velho=z.t1;d=passa(z.low,z.t1,z.half,g,ig);d=solta*(velho+d)-velho+passa(y-z.low,z.h1,z.halfH,gh,igh);}
     else{z.pl+=kfl*(y-z.pl);float e=y+now.pl*z.pl;z.ph+=kfh*(e-z.ph);e+=now.ph*(e-z.ph);d=passa(e,z.t1,z.half,g,ig);
      z.dh+=kdh*(d-z.dh);d-=ql*(d-z.dh);z.dl+=kdl*(d-z.dl);d-=qg*z.dl;}
     z.dc+=hp*(d-z.dc);out[j]=z.y1+d-z.dc;z.y1=y;}
    down[q].push({out[0]-c[0].x1,out[1]-c[1].x1});c[0].x1=x[0];c[1].x1=x[1];res=res+bank.write(down[q],q-1)*.25f;}
   Frame wet=dry+res;
   for(int j=0;j<2;j++){Canal& z=c[j];double y=j?wet.r:wet.l;for(int q=0;q<6;q++)if(faixa[q].tipo==9){const double w=um0*(y+z.u1)+um1*z.w1;z.u1=y;z.w1=w;y=w;}else if(faixa[q].tipo>=0)y=z.f[q].run(y,k[q]);(j?wet.r:wet.l)=float(y*now.vol);}
   ruido+=um*(p[Noise]-ruido);
   if(ruido>1e-4f)for(int j=0;j<2;j++){semente=semente*1664525u+1013904223u;const float w=float(int(semente))*4.66e-10f;rosa[j]+=.35f*(w-rosa[j]);(j?wet.r:wet.l)+=ruido*9.4e-5f*rosa[j];}
   dryPower+=powerRate*(double(dry.l)*dry.l+double(dry.r)*dry.r-dryPower);wetPower+=powerRate*(double(wet.l)*wet.l+double(wet.r)*wet.r-wetPower);
   if(equal){if(dryPower>2e-8&&wetPower>2e-9)matchGain+=matchRate*(std::clamp(float(std::sqrt(dryPower/wetPower)),.1f,10.f)-matchGain);}
   else if(matchGain!=1){matchGain+=4*matchRate*(1-matchGain);if(std::abs(matchGain-1)<1e-5f)matchGain=1;}
   const float m=mix*fade;Frame y{(dry.l+m*(wet.l*matchGain-dry.l))*go,(dry.r+m*(wet.r*matchGain-dry.r))*go};
   // Velocidade da fita: oscilacao (0,8 e 6,3 Hz) e parada do motor em 0,3 s, com a altura caindo. Parada, silencio.
   volta[pos&mask]=y;double at=0;
   if(now.flutter>1e-4f){wow+=6.283185307*.8/sr;flut+=6.283185307*6.3/sr;treme+=6.283185307*17.01/sr;if(treme>6.283185307)treme-=6.283185307;if(wow>6.283185307)wow-=6.283185307;if(flut>6.283185307)flut-=6.283185307;at=sr*.001*now.flutter*(2.45+2.1*std::sin(wow)+.18*std::sin(flut)+.1*std::sin(treme));}
   const bool toca=p[Run]>.5f;
   if(!toca&&anda>0){anda=std::max(0.f,anda-1/(.3f*sr));atraso+=1-anda;}
   else if(toca&&anda<1){if(atraso>0){atraso=0;anda=0;}anda=std::min(1.f,anda+1/(.02f*sr));}
   if(atraso>0)at+=std::min<double>(atraso,mask-8);
   if(at>0){const int b=int(at);const float f=float(at-b);auto le=[&](int q){return volta[(pos-unsigned(std::max(0,q)))&mask];};const Frame a0=le(b-1),a1=le(b),a2=le(b+1),a3=le(b+2);
    auto h=[f](float w,float x,float yy,float z){const float c1=.5f*(yy-w),c2=w-2.5f*x+2*yy-.5f*z,c3=.5f*(z-w)+1.5f*(x-yy);return ((c3*f+c2)*f+c1)*f+x;};y={h(a0.l,a1.l,a2.l,a3.l),h(a0.r,a1.r,a2.r,a3.r)};}
   if(anda<1){const float v=toca?anda:std::min(1.f,anda*8);y=y*v;}
   pos++;l[i]=y.l;if(r)r[i]=y.r;
   for(int j=0;j<2;j++){const float a=std::abs(j&&r?y.r:y.l);ps[j]=std::max(ps[j],a);vuNow[j]+=vuRate*(a-vuNow[j]);}
  }
  auto sobePico=[](std::atomic<float>& a,float x){if(x>a.load(std::memory_order_relaxed))a.store(x,std::memory_order_relaxed);};
  for(int j=0;j<2;j++){sobePico(entra[j],pe[j]);sobePico(sai[j],ps[j]);vu[j].store(vuNow[j]*1.1107f,std::memory_order_relaxed);}ganho.store(std::min(1.f,menor),std::memory_order_relaxed);teto.store(std::min(1.f,menorL),std::memory_order_relaxed);
 }
};
// As duas leis num so lugar. A troca passa de uma para a outra em 15 ms.
struct Fita{
 Engine antiga;Nova nova;double lei=-1;int espera=64;float sr=48000;std::vector<float> copia[2];
 void init(float fs,int bloco){sr=fs;antiga.init(fs);nova.init(fs);lei=-1;for(auto& b:copia)b.assign(size_t(std::max(1,bloco)),0);}
 void process(float* l,float* r,int n,const float* p){
  const double quer=p[Voicing]>.5f?1:0;if(lei<0)lei=quer;
  if(lei==quer){if(quer>0)nova.process(l,r,n,p);else antiga.process(l,r,n,p);espera=64;return;} // a lei que entra corre 64 amostras calada: enche a memoria antes de aparecer
  const int m=int(copia[0].size());for(int at=0;at<n;at+=m){const int b=std::min(m,n-at);float* c[2]={l+at,r?r+at:nullptr};for(int k=0;k<2;k++)if(c[k])std::copy(c[k],c[k]+b,copia[k].begin());
   antiga.process(copia[0].data(),r?copia[1].data():nullptr,b,p);nova.process(c[0],c[1],b,p);
   for(int i=0;i<b;i++){if(espera>0)espera--;else lei=quer>lei?std::min(1.,lei+1/(.015*sr)):std::max(0.,lei-1/(.015*sr));for(int k=0;k<2;k++)if(c[k]){const float a=copia[k][size_t(i)];c[k][i]=float(a+lei*(c[k][i]-a));}}}
 }
};
}
