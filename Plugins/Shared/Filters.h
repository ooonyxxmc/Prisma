// SPDX-License-Identifier: GPL-3.0-only
// Filtros do Comp e do EQ: um lugar so, para nao corrigir duas vezes.
#pragma once
#include <algorithm>
#include <cmath>
namespace prism {
inline double amp(double x){return std::exp(x*.11512925465);}
inline double db(double x){return 8.685889638*std::log(std::max(1.e-7,x));}
struct Pair {double l=0,r=0;double& operator[](int i){return i?r:l;}
 Pair ms()const{return {(l+r)*.5,(l-r)*.5};}
 Pair lr()const{return {l+r,l-r};}
 double peak()const{return std::max(std::abs(l),std::abs(r));}
};
struct Coef {
 double a=1,b=0,c=0,m=1,h=0,k=0;
 void set(double g,double q,int type,double gain){
  double d=1/q,A=amp(gain*.5);
  m=1;h=k=0;
  switch(type){
   case 0:d/=A;h=d*(A*A-1);break;
   case 1:g/=sqrt(A);h=d*(A-1);k=A*A-1;break;
   case 2:g*=sqrt(A);m=A*A;h=d*A*(1-A);k=1-m;break;
   case 3:h=-d;k=-1;break;
   case 4:m=0;k=1;break;
   case 5:h=-d;break;
   case 6:m=0;h=d;break;
   case 7:h=-2*d;break;
  }
  a=1/(1+g*(g+d));b=g*a;c=g*b;
 }
 // Energia do prototipo analogico em x = frequencia / frequencia do filtro. Tipos 0 a 4, na mesma ordem de set().
 static double analog(double x,double q,int type,double A){
  const double v=x*x,i=1/(q*q);
  if(type==0){const double t=(1-v)*(1-v);return (t+v*i*A*A)/(t+v*i/(A*A));}
  const double y=type==1?v*A:type==2?v/A:v,D=(1-y)*(1-y)+y*i;
  switch(type){
   case 1:return ((A*A-y)*(A*A-y)+y*i*A*A)/D;
   case 2:return ((1-y*A*A)*(1-y*A*A)+y*i*A*A)/D;
   case 3:return y*y/D;
   case 6:return y*i/D;
   default:return 1/D;
  }
 }
 // Mesma estrutura de set(), com a curva do filtro analogico ate perto de Nyquist e sem latencia. w em radianos por amostra; tipos 0 a 4 e 6.
 // Primeiro uma conta fechada: polos pelo decaimento do analogico, zeros pela energia em 0 Hz, em Nyquist e num terceiro ponto (no sino,
 // com topo em w). Ela erra em Q alto perto de Nyquist; refine() corrige, cinco vezes mais cara. "quick" dispensa o refino, para
 // o sino dinamico, recalculado a cada amostra. Projeta o lado de polos mais graves e, se preciso, inverte: reforco e corte espelhados.
 void fit(double w,double q,int type,double gain,bool quick=false){
  constexpr double pi=3.14159265358979324;
  const bool flip=type<2?gain<0:type==2&&gain>0;const double A=amp(flip?-gain*.5:gain*.5),root=sqrt(A);
  const double wp=std::min(type==1?w/root:type==2?w*root:w,.98*pi),wz=type==1?w*root:type==2?w/root:w,z=.5/(type==0?q*A:q),e=std::exp(-z*wp);
  const double a2=e*e,a1=-2*e*(z<1?std::cos(wp*sqrt(1-z*z)):std::cosh(wp*sqrt(z*z-1))),s0=1+a1+a2,s1=1-a1+a2;
  const double at=type==1||type==2?std::min(wz,.6*pi):w,s=std::sin(.5*at),p1=s*s,p0=1-p1,p2=4*p0*p1;
  const double aim=analog(at/w,q,type,A)*(s0*s0*p0+s1*s1*p1-4*a2*p2);
  // {raiz da energia em 0 Hz, em Nyquist, primeiro e ultimo coeficiente} de polos e zeros
  double d[4]={s0,s1,1,a2},n[4];
  if(type==3){n[0]=0;n[2]=n[3]=sqrt(aim)/(4*p1);n[1]=4*n[2];}
  else{
   n[0]=type==1?s0*A*A:type==6?0:s0;n[1]=s1*sqrt(analog(pi/w,q,type,A));double B=(aim-n[0]*n[0]*p0-n[1]*n[1]*p1)/p2;
   if(type==0){
    const double slope=(s1*s1-s0*s0-16*(p0-p1)*a2)*A*A*A*A,c2=(aim-slope*p1-s0*s0)/(4*p1*p1),c1=slope+s0*s0+4*(p1-p0)*c2;
    if(c1>0){B=c2;n[1]=sqrt(c1);}
   }
   // Os zeros nunca amortecem menos que os do analogico: e o que mantem o filtro estavel quando e invertido.
   const double sum=.5*(n[0]+n[1]),rho=std::exp(-wz*(type==0?A:1)/q),least=type==4||type==6?0:sum*(1-rho)/(1+rho),diff=std::max(least,sqrt(std::max(0.,sum*sum+B)));
   n[2]=.5*(sum+diff);n[3]=.5*(sum-diff);
  }
  if(!quick&&type<5&&w>.02*pi)refine(w,q,type,A,d,n);
  if(flip)for(int j=0;j<4;j++)std::swap(d[j],n[j]);
  const double g=sqrt(d[0]/d[1]),one=1/d[2];a=.25*d[1]*one;b=g*a;c=g*b;m=n[1]/d[1];k=n[0]/d[0]-m;h=((n[2]-n[3])*one-m*(1-d[3]*one))/(2*b);
 }
private:
 // c0+c1 p+c2 p^2, com p = sen^2(w/2), vira secao de fase minima.
 static bool factor(double c0,double c1,double c2,double* o){
  const double top=c0+c1+c2;if(!(c0>0&&top>0))return false;
  o[0]=sqrt(c0);o[1]=sqrt(top);const double W=.5*(o[0]+o[1]),d=W*W-c2/4;if(!(d>0))return false;
  o[2]=.5*(W+sqrt(d));o[3]=.5*(W-sqrt(d));return std::abs(o[3])<o[2];
 }
 // Polos e zeros livres: a energia da secao e uma razao de quadraticas em p, e sai de um sistema linear 4x4 por minimos quadrados. O peso e
 // o denominador do analogico, entao o erro minimizado e o relativo, em dB. Exato em 0 Hz e, no sino e nos cortes, tambem em w.
 // Parte da conta fechada: quando polo e zero quase se cancelam ha infinitas respostas, e a mais proxima dela muda sem salto.
 static void refine(double w,double q,int type,double A,double* d,double* n){
  constexpr double pi=3.14159265358979324,top=.95*pi;
  const bool shelf=type==1||type==2;const double AA=A*A,root=sqrt(A),i2=1/(q*q);
  const double s=std::sin(.5*w),P=s*s,dc=type==1?AA*AA:type==3?0:1,ratio=2*s/w,G=ratio*ratio*ratio*ratio,at=shelf?0:analog(1,q,type,A);
  const double near=std::min(.5,.5/(type==0?q*A:q));double R[4][5]={};
  auto add=[&](double* r,double W){
   if(type==3){const double f=r[2]/-at;r[2]=0;r[3]+=f*at;r[4]-=f*(at-G);}
   else if(!shelf){const double f=r[0];r[0]=0;r[1]-=f;r[2]+=f*at;r[3]+=f*at;r[4]-=f*(at-dc);}
   for(int j=0;j<4;j++)for(int z=j;z<5;z++)R[j][z]+=r[j]*r[z]*W;
  };
  auto point=[&](double x){
   if(x>top)return;
   const double e=std::sin(.5*x),v=e*e/P,t=x/w,y=type==1?t*t*A:type==2?t*t/A:t*t,D=(1-y)*(1-y)+y*i2*(type==0?1/AA:1);
   const double N=type==0?(1-y)*(1-y)+y*i2*AA:type==1?(AA-y)*(AA-y)+y*i2*AA:type==2?(1-y*AA)*(1-y*AA)+y*i2*AA:type==3?y*y:1,H=N/D;
   double r[5]={type==3?0:v,type==3?0:v*v,-H*v,-H*v*v,type==3?H-G*v*v:H-dc};add(r,1/(N*N));
  };
  for(int z=0;z<(shelf?2:1);z++){const double x=type==1?(z?w*root:w/root):type==2?(z?w/root:w*root):w;point(x);for(double f:{near,1.98*near}){point(x*(1-f));point(x*(1+f));}}
  for(double x:{.2,.4,.6,.8,1.})point(x*top);
  auto terms=[&](const double* o,double& c1,double& c2){const double W=.5*(o[0]+o[1]),f=o[2]-o[3],z=1/(d[0]*d[0]);c2=4*(W*W-f*f)*z;c1=(o[1]*o[1]-o[0]*o[0])*z-c2;c1*=P;c2*=P*P;};
  // Menor que isto, as prateleiras de Q perto de 0,5 saltam; maior, as de Q alto perdem precisao.
  constexpr double ridge=3e-4;double from[4]={};terms(d,from[2],from[3]);if(type!=3)terms(n,from[0],from[1]);
  // No high cut, se a energia em Nyquist sair negativa, repete com ela presa em quase zero.
  for(int pass=0;pass<(type==4?2:1);pass++){
   if(pass){double r[5]={1/P,1/(P*P),0,0,1e-5-dc};add(r,1e6);}
   double M[4][5],x[4],scale[4];
   for(int j=0;j<4;j++)scale[j]=R[j][j]>0?1/sqrt(R[j][j]):0;
   for(int j=0;j<4;j++){for(int z=j;z<4;z++)M[j][z]=R[j][z]*scale[j]*scale[z];M[j][4]=R[j][4]*scale[j];if(scale[j]>0){M[j][j]+=ridge;M[j][4]+=ridge*from[j]/scale[j];}else M[j][j]=1;}
   for(int j=0;j<4;j++)for(int z=j+1;z<4;z++){const double f=M[j][z]/M[j][j];for(int t=z;t<5;t++)M[z][t]-=f*M[j][t];}
   for(int j=3;j>=0;j--){double z=M[j][4];for(int t=j+1;t<4;t++)z-=M[j][t]*x[t];x[j]=z/M[j][j];}
   for(int j=0;j<4;j++)x[j]*=scale[j];
   if(type==3)x[2]=G/at-1-x[3];else if(!shelf)x[0]=at*(1+x[2]+x[3])-dc-x[1];
   double e[4],v[4];if(!factor(1,x[2]/P,x[3]/(P*P),e))return;
   if(type==3){v[0]=0;v[1]=sqrt(G)/P;v[2]=v[3]=.25*v[1];}
   else if(!factor(dc,x[0]/P,x[1]/(P*P),v))continue;
   for(int j=0;j<4;j++){d[j]=e[j];n[j]=v[j];}
   return;
  }
 }
};// Brickwall: eliptico de 8a ordem, 0,05 dB de ondulacao e 72 dB de rejeicao a partir de 0,36 oitava do corte, -3 dB na frequencia
// pedida. {frequencia do polo, Q, frequencia do zero} do passa-baixa normalizado; o Low cut usa os inversos. Quatro secoes, como em 48 dB/oct.
struct Section{double w,q,z;};
constexpr Section walls[4]={{.500885784429,.586618117839,5.46111759222},{.737142658018,1.26127204271,2.02873423519},{.91324577546,3.09686975081,1.45981299394},{.990849405876,11.5461010906,1.2996657129}};
inline Coef wallCoef(double g,bool low,const Section& t){
 Coef c;c.set(low?g/t.w:g*t.w,t.q,3,0);const double ratio=t.w*t.w/(t.z*t.z),d=1/t.q;
 if(low){c.m=1;c.h=-d;c.k=ratio-1;}else{c.m=ratio;c.h=-ratio*d;c.k=1-ratio;}
 return c;
}
struct Filter {
 double x=0,y=0;
 double run(double v,const Coef& t){
  double u=t.a*x+t.b*(v-y),w=y+t.b*x+t.c*(v-y);
  x=2*u-x;y=2*w-y;return t.m*v+t.h*u+t.k*w;
 }
};
inline double knee(double x,double w){return x<=-w*.5?0:x>=w*.5?x:(x+w*.5)*(x+w*.5)/std::max(1.e-10,2*w);}
}
