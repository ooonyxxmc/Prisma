// SPDX-License-Identifier: GPL-3.0-only
// Oversampling 4x compartilhado por Saturation, Clip e Limit.
// Interpolador de 8 amostras + decimador de 16 = 24 amostras, a mesma latencia da versao anterior.
// O decimador mais longo rejeita o que dobraria para a faixa audivel (a partir de ~27 kHz em 48 kHz).
#pragma once
#include <algorithm>
#include <cmath>
namespace ox{
struct Frame{float l=0,r=0;float peak()const{return std::max(std::abs(l),std::abs(r));}
Frame operator*(float v)const{return {l*v,r*v};}Frame operator+(Frame v)const{return {l+v.l,r+v.r};}};
inline double bessel0(double x){double s=1,t=1;for(int k=1;k<40;k++){t*=x/(2*k);s+=t*t;}return s;}
// Sinc com janela de Kaiser; offset em amostras base, meia largura D. Coeficientes na ordem do buffer (antigo -> novo).
template<int D> struct Kernel{
 static constexpr int T=2*D+1,Pad=(T+3)&~3;
 float g[Pad]={};
 void init(double offset,double beta){
 double sum=0,h[T];
 for(int j=0;j<T;j++){double x=D-j+offset,z=x*3.141592653589793,u=x/D;
 h[j]=std::abs(u)>1?0:(std::abs(x)<1e-9?1:std::sin(z)/z)*bessel0(beta*std::sqrt(1-u*u))/bessel0(beta);sum+=h[j];}
 for(int j=0;j<T;j++)g[T-1-j]=float(h[j]/sum);
 }
};
struct History{
 Frame data[128]={};int i=0;
 void push(Frame x){i=(i+1)&63;data[i]=data[i+64]=x;}
 Frame get(int d)const{return data[i+64-d];}
 template<int D> Frame fir(const Kernel<D>& k)const{
 constexpr int T=Kernel<D>::T;const Frame* q=data+i+64-(T-1);float a[8]={};int m=0;
 for(;m+4<=T;m+=4)for(int t=0;t<4;t++){a[2*t]+=q[m+t].l*k.g[m+t];a[2*t+1]+=q[m+t].r*k.g[m+t];}
 Frame y{a[0]+a[2]+a[4]+a[6],a[1]+a[3]+a[5]+a[7]};
 for(;m<T;m++){y.l+=q[m].l*k.g[m];y.r+=q[m].r*k.g[m];}
 return y;}
};
// Ponto no meio de duas amostras. Perto de Nyquist ele depende de centenas de amostras: o futuro para em 24, mas o
// passado inteiro entra por quatro polos que somam 1/(k+.5) para k > 24. Nao acrescenta latencia.
struct Halfway{
 float q[4],w[4],past[25],next[24],s[4][2]={},blur=0;
 Halfway(){const double pi=3.141592653589793;for(int j=0;j<4;j++){double a=.22*std::exp(-2.*j);q[j]=float(std::exp(-a));w[j]=float(-2*a*std::exp(-a*25.5)/pi);}
 for(int k=0;k<25;k++)past[k]=float((k&1?-1:1)/(pi*(k+.5)));for(int k=0;k<24;k++){double t=k<12?1:.5+.5*std::cos(pi*(k-11)/13);next[k]=float((k&1?-1:1)*t/(pi*(k+.5)));}}
 void clear(){blur=0;for(auto&x:s)x[0]=x[1]=0;}
 // Centro em h.get(24), o mesmo de Bank::truePeak. "blur" e a media da cauda passada: estima o que o futuro ainda pode somar.
 float push(const History& h,float reserve){
 Frame old=h.get(49),y;for(int j=0;j<4;j++){s[j][0]=old.l-q[j]*s[j][0];s[j][1]=old.r-q[j]*s[j][1];y.l+=w[j]*s[j][0];y.r+=w[j]*s[j][1];}
 blur+=.01f*(y.peak()-blur);for(int k=0;k<25;k++)y=y+h.get(24+k)*past[k];for(int k=0;k<24;k++)y=y+h.get(23-k)*next[k];return y.peak()+reserve*blur;}
};struct Bank{
 static constexpr int In=8,Out=16,Total=In+Out,Peak=24;
 Kernel<In> up[4];Kernel<Out> down[8],sharp[2];Kernel<Peak> tp[8],edge;
 void init(){
 for(int p=0;p<4;p++)up[p].init(-.25*p,5.6);
 // Medidor de pico: 8 pontos por amostra e janela mais aberta, para nao perder agudos perto de Nyquist.
 for(int p=0;p<8;p++)tp[p].init(-.125*p,1.5);
 for(int j=0;j<Kernel<Peak>::T;j++){double x=j-Peak,z=x*3.141592653589793/8,u=x/Peak;edge.g[j]=float((j&1?-1.:1.)*(j==Peak?1.:std::sin(z)/z)/8*bessel0(4*std::sqrt(1-u*u))/bessel0(4));}
 for(int q=0;q<8;q++)down[q].init(.25*(q-4),5.0);
 for(int s=0;s<2;s++)for(int j=0;j<Kernel<Out>::Pad;j++)sharp[s].g[j]=down[2*s+2].g[j]/6-(down[2*s].g[j]+down[2*s+4].g[j])/12;}
 // Para 1x e 2x (f), na fase p: o que falta para desfazer a perda de agudos do triangulo, 1-w^2/12 por passo.
 // Recebe so a parte curva; a parte linear nao passa pelo triangulo.
 Frame flatten(const History& h,int f,int p)const{
 if(f==2)return h.fir(sharp[p/2]);
 return h.get(Out-1)*(1.f/6)+(h.get(Out-2)+h.get(Out))*(-1.f/12);}
 // Valor no instante base-In+p/4. A fase zero e a propria amostra.
 Frame read(const History& h,int p)const{return p?h.fir(up[p]):h.get(In);}
 // q = atraso do ponto em quartos de amostra, de -4 a 3 (negativo = ponto anterior a grade).
 Frame write(const History& h,int q)const{return q==0?h.get(Out):h.fir(down[q+4]);}
 float truePeak(const History& h)const{float a=h.get(Peak).peak();for(int p=1;p<8;p++)a=std::max(a,h.fir(tp[p]).peak());
 // Os ultimos 3 kHz antes de Nyquist sao lidos a menos por qualquer filtro curto: soma a parte que falta.
 return a+std::clamp(2*(h.fir(edge).peak()-.12f*a),0.f,.25f*a);}
};
}
