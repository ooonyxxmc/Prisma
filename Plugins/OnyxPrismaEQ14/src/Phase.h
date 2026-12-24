// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <immintrin.h>
#include <memory>
namespace prism {
constexpr int PhaseMode=Ext-1; // previously unused in EQ
// Two polyphase half-band interpolators, one decimator. Group delay 32+32.
struct Half {
 Pair ring[128]{};int w=0;
 void push(Pair a){w=(w+1)&127;ring[w]=a;}
 Pair past(int n){return ring[(w-n)&127];}
 Pair odd(const double*h){
  Pair y{};
  for(int i=0;i<32;i++){auto a=past(i),b=past(63-i);y.l+=(a.l+b.l)*h[i];y.r+=(a.r+b.r)*h[i];}
  return y;
 }
};
struct Natural {
 Half in,key,even,odd;double h[32];
 Natural(){
  double sum=0;
  for(int i=0;i<32;i++){
   double t=i-31.5,z=3.141592653589793*t;
   h[i]=sin(z)/z*(.42+.5*cos(z/32)+.08*cos(z/16));sum+=2*h[i];
  }
  for(auto&v:h)v/=sum;
 }
 Pair down(Pair a,Pair b){
  even.push(a);auto x=even.past(32),y=odd.odd(h);odd.push(b);
  return { .5*(x.l+y.l),.5*(x.r+y.r) };
 }
};
// Linear phase uses a real 2x2 frequency response, including M/S and L/R
// routing in band order. Overlapping cosine windows sum to unity.
//
// Same result as one 8192-point convolution per 1024 samples, with the work spread out:
// - left and right travel as one complex signal (one transform instead of two);
// - the 8192 bins are handled as four independent 2048-point transforms;
// - the first 1024 taps are convolved at the hop boundary, the rest during the hop;
// - a new curve is designed in small steps after the remainder is done.
// As contas pesadas existem em duas larguras: SSE2, que todo x64 tem, e AVX2, escolhida ao abrir. O corpo e um so e nao
// ha fusao de multiplicacao e soma, entao as duas dao os mesmos bits.
#define ONYX_BODY inline __attribute__((always_inline))
#define ONYX_AVX2 __attribute__((target("avx2"),noinline))
struct Linear {
 bool wide=(__builtin_cpu_init(),__builtin_cpu_supports("avx2")!=0);
 static constexpr int L=8192,M=2048,H=1024,D=2048;
 static constexpr int Snapshot=400;
 static constexpr double pi=3.141592653589793;
 struct Wave{alignas(32) double re[M],im[M];};
 struct Spectrum{Wave r[4];};           // bin 4m+r
 Wave twiddle[4],scratch,work,frame;    // twiddle[r][n]=exp(-2 pi i n r/L)
 double wr[M],wi[M];int reverse[M];
 Spectrum input;
 // Kernels as {A,B} for the head (even bins only) and {A,B} for the remainder. One set plays, the other is designed.
 Spectrum sets[2][4],ka,kb;int live=0;
 std::vector<double> kernel[4],timeA[2],timeB[2];
 Pair hist[2*H]{},out[L]{};int pos=0;bool valid=false,ready=false,designing=false,cross=false;int step=0; // cross: a mid or side band makes the l<-r and r<-l kernels non-zero
 double bent[L/2+1],flat[L/2+1];const double*freq2=bent;double mag[L/2+1],side[2][L/2+1],window[2*H],taper[2*D],last[N][11]{};
 Linear(){
  for(int r=0;r<4;r++)for(int n=0;n<M;n++){twiddle[r].re[n]=cos(2*pi*n*r/L);twiddle[r].im[n]=-sin(2*pi*n*r/L);}
  for(int n=0;n<M;n++){wr[n]=cos(2*pi*n/M);wi[n]=-sin(2*pi*n/M);int x=n,y=0;for(int k=1;k<M;k*=2){y=2*y+(x&1);x>>=1;}reverse[n]=y;}
  for(int i=0;i<=L/2;i++){double t=tan(pi*std::min(.4999999,double(i)/L));bent[i]=t*t;t=pi*double(i)/L;flat[i]=t*t;}
  for(int n=0;n<2*D;n++)taper[n]=.5-.5*cos(pi*n/D);
  for(int i=0;i<2*H;i++)window[i]=.5-.5*cos(pi*i/H);
  for(auto& k:kernel)k.assign(L/2+1,0);
  for(auto* t:{timeA,timeB})for(int i:{0,1})t[i].assign(L,0);
 }
 void reset(){pos=0;valid=ready=designing=false;step=0;std::fill_n(hist,2*H,Pair{});std::fill_n(out,L,Pair{});}
 // Radix-4 passes over bit-reversed data. Swapping re and im gives the inverse.
 void transform(double*re,double*im){if(wide)transformWide(re,im);else transformBody(re,im);}
 ONYX_AVX2 void transformWide(double*re,double*im){transformBody(re,im);}
 ONYX_BODY void transformBody(double*re,double*im){
  for(int i=0;i<M;i++){int j=reverse[i];if(j>i){std::swap(re[i],re[j]);std::swap(im[i],im[j]);}}
  for(int i=0;i<M;i+=2){double a=re[i],b=re[i+1],c=im[i],d=im[i+1];re[i]=a+b;re[i+1]=a-b;im[i]=c+d;im[i+1]=c-d;}
  for(int q=2;q<M;q*=4){ // q = size already transformed
   double cr[M/4],ci[M/4],dr[M/4],di[M/4];const int s=M/(4*q);
   for(int k=0;k<q;k++){cr[k]=wr[2*k*s];ci[k]=wi[2*k*s];dr[k]=wr[k*s];di[k]=wi[k*s];}
   for(int j=0;j<M;j+=4*q){
    double *__restrict r0=re+j,*__restrict r1=r0+q,*__restrict r2=r1+q,*__restrict r3=r2+q;
    double *__restrict i0=im+j,*__restrict i1=i0+q,*__restrict i2=i1+q,*__restrict i3=i2+q;
    for(int k=0;k<q;k++){
     double ar=r1[k]*cr[k]-i1[k]*ci[k],ai=r1[k]*ci[k]+i1[k]*cr[k];
     double br=r3[k]*cr[k]-i3[k]*ci[k],bi=r3[k]*ci[k]+i3[k]*cr[k];
     double p0=r0[k]+ar,p1=i0[k]+ai,m0=r0[k]-ar,m1=i0[k]-ai;
     double q0=r2[k]+br,q1=i2[k]+bi,n0=r2[k]-br,n1=i2[k]-bi;
     double tr=q0*dr[k]-q1*di[k],ti=q0*di[k]+q1*dr[k];
     double ur=n0*dr[k]-n1*di[k],ui=n0*di[k]+n1*dr[k];
     r0[k]=p0+tr;i0[k]=p1+ti;r2[k]=p0-tr;i2[k]=p1-ti;
     r1[k]=m0+ui;i1[k]=m1-ur;r3[k]=m0-ui;i3[k]=m1+ur;
    }
   }
  }
 }
 // One of the four bin groups of a signal of 'size' samples (multiple of M).
 void analyse(const double*re,const double*im,int size,int r,Wave& y){if(wide)analyseWide(re,im,size,r,y);else analyseBody(re,im,size,r,y);transform(y.re,y.im);}
 ONYX_AVX2 void analyseWide(const double*re,const double*im,int size,int r,Wave& y){analyseBody(re,im,size,r,y);}
 ONYX_BODY void analyseBody(const double*re,const double*im,int size,int r,Wave& y){
  std::copy_n(re,M,work.re);std::copy_n(im,M,work.im);
  for(int s=1;s<size/M;s++){
   const double*a=re+s*M,*b=im+s*M;
   switch((s*r)&3){ // multiply by (-i)^(s r)
    case 0:for(int n=0;n<M;n++){work.re[n]+=a[n];work.im[n]+=b[n];}break;
    case 1:for(int n=0;n<M;n++){work.re[n]+=b[n];work.im[n]-=a[n];}break;
    case 2:for(int n=0;n<M;n++){work.re[n]-=a[n];work.im[n]-=b[n];}break;
    case 3:for(int n=0;n<M;n++){work.re[n]-=b[n];work.im[n]+=a[n];}break;
   }
  }
  const auto& t=twiddle[r];
  for(int n=0;n<M;n++){y.re[n]=work.re[n]*t.re[n]-work.im[n]*t.im[n];y.im[n]=work.re[n]*t.im[n]+work.im[n]*t.re[n];}
 }
 // Inverse of one bin group; leaves the partial result (without the i^(s r) factor) in y. Destroys x.
 void synthesise(Wave& x,int r,Wave& y){transform(x.im,x.re);if(wide)untwistWide(x,r,y);else untwistBody(x,r,y);}
 ONYX_AVX2 void untwistWide(Wave& x,int r,Wave& y){untwistBody(x,r,y);}
 ONYX_BODY void untwistBody(Wave& x,int r,Wave& y){
  const auto& t=twiddle[r];
  for(int n=0;n<M;n++){y.re[n]=x.re[n]*t.re[n]+x.im[n]*t.im[n];y.im[n]=x.im[n]*t.re[n]-x.re[n]*t.im[n];}
 }
 // y = A z + B conj(z mirrored): 2x2 real convolution of two channels packed as l+ir.
 void multiply(const Spectrum& A,const Spectrum& B,int r,Wave& y){if(wide)multiplyWide(A,B,r,y);else multiplyBody(A,B,r,y);}
 ONYX_AVX2 void multiplyWide(const Spectrum& A,const Spectrum& B,int r,Wave& y){multiplyBody(A,B,r,y);}
 ONYX_BODY void multiplyBody(const Spectrum& A,const Spectrum& B,int r,Wave& y){
  const auto& z=input.r[r];const auto& c=input.r[(4-r)&3];const auto &a=A.r[r],&b=B.r[r];
  auto bin=[&](int m,int j)__attribute__((always_inline)){double cr=c.re[j],ci=-c.im[j];
   y.re[m]=a.re[m]*z.re[m]-a.im[m]*z.im[m]+b.re[m]*cr-b.im[m]*ci;
   y.im[m]=a.re[m]*z.im[m]+a.im[m]*z.re[m]+b.re[m]*ci+b.im[m]*cr;};
  if(!r)bin(0,0);const int top=r?M-1:M;for(int m=r?0:1;m<M;m++)bin(m,top-m);
 }
 // from, first and last are multiples of H, so each stretch of H is contiguous and has a single turn.
 void add(const Wave& y,int r,int from,int first,int last,double scale){if(wide)addWide(y,r,from,first,last,scale);else addBody(y,r,from,first,last,scale);}
 ONYX_AVX2 void addWide(const Wave& y,int r,int from,int first,int last,double scale){addBody(y,r,from,first,last,scale);}
 ONYX_BODY void addBody(const Wave& y,int r,int from,int first,int last,double scale){
  for(int n=first;n<last;n+=H){
   const int turn=((n/M)*r)&3;const double*a=y.re+(n&(M-1)),*b=y.im+(n&(M-1));if(turn&1)std::swap(a,b);
   const double sa=turn==1||turn==2?-scale:scale,sb=turn>=2?-scale:scale;double*__restrict o=&out[(from+n)&(L-1)].l;
   for(int k=0;k<H;k++){o[2*k]+=sa*a[k];o[2*k+1]+=sb*b[k];}
  }
 }
 void head(){
  for(int r:{0,2}){analyse(frame.re,frame.im,M,r,input.r[r]);}
  for(int r:{0,2}){multiply(sets[live][0],sets[live][1],r,scratch);synthesise(scratch,r,work);add(work,r,pos,0,2*M,1./(2*M));}
 }
 void remainder(int k){
  if(k<2){int r=2*k+1;analyse(frame.re,frame.im,M,r,input.r[r]);return;}
  int r=k-2;multiply(sets[live][2],sets[live][3],r,scratch);synthesise(scratch,r,work);add(work,r,pos-pos%H,H,2*H+2*D,1./L); // nothing before H: those samples were already played
 }
 bool snapshot(Stage*st){
  bool changed=!valid;
  for(int i=0;i<N;i++){
   auto& s=st[i];auto p=s.p;
   double now[]={double(s.ready&&p[On]),p[Chan],p[Shape],s.fine?.5*s.w0:s.g,!s.wall&&(p[Shape]==3||p[Shape]==4)&&p[Slope]>0?s.agudo:p[Q],p[Gain],s.wall?4.:p[Slope],p[Parallel],s.focused?s.cur[0]:0,s.focused?s.cur[1]:0,double(s.fine)+2*s.nova};
   for(int j=0;j<11;j++)if(now[j]!=last[i][j]){last[i][j]=now[j];changed=true;}
  }
  return changed;
 }
 ONYX_AVX2 static void rootWide(double*y,int n){int k=0;for(;k+3<n;k+=4)_mm256_storeu_pd(y+k,_mm256_sqrt_pd(_mm256_loadu_pd(y+k)));for(;k<n;k++)y[k]=sqrt(y[k]);}
 void root(double*y,int n){if(wide)rootWide(y,n);else rootSlim(y,n);}
 static void rootSlim(double*y,int n){int k=0;for(;k+1<n;k+=2)_mm_storeu_pd(y+k,_mm_sqrt_pd(_mm_loadu_pd(y+k)));for(;k<n;k++)y[k]=sqrt(y[k]);}
 void band(const double*p){if(wide)bandWide(p);else bandBody(p);}
 ONYX_AVX2 void bandWide(const double*p){bandBody(p);}
 ONYX_BODY void bandBody(const double*p){
  int ch=p[1],type=p[2],depth=type==3||type==4?std::min(4,int(p[6])+1):1;const bool wall=p[6]>3;
  double g=p[3],q=p[4],A=amp(p[5]*.5),blend=p[7]*.01;const bool nova=p[10]>=2;const double dq=nova?q:focusedQ(q);const int forma=nova?type:0;
  double dyn[]={amp(.5*p[8]),amp(.5*p[9])};
  double invQ2[4];for(int j=0;j<depth;j++){double r=depth==1?1/q:2*cos((2*j+1)*pi/(4*depth))/(nova&&j==depth-1?q:1);invQ2[j]=r*r;}
  // Plain loops, one operation each, so the compiler can vectorise them.
  constexpr int K=L/2+1;const double ig=1/(g*g),A2=A*A,iA2=1/A2;double*__restrict m=mag;
  auto each=[&](double scale,auto f)__attribute__((always_inline)){for(int k=0;k<K;k++){double w=freq2[k]*scale;m[k]=f(w,(1-w)*(1-w),w*invQ2[0]);}};
  switch(type){
   case 0:each(ig,[=](double,double t,double b)__attribute__((always_inline)){return (t+b*A2)/(t+b*iA2);});break;
   case 1:each(ig*A,[=](double w,double t,double b)__attribute__((always_inline)){return ((A2-w)*(A2-w)+b*A2)/(t+b);});break;
   case 2:each(ig/A,[=](double w,double t,double b)__attribute__((always_inline)){return ((1-w*A2)*(1-w*A2)+b*A2)/(t+b);});break;
   case 5:each(ig,[](double,double t,double b)__attribute__((always_inline)){return t/(t+b);});break;
   case 6:each(ig,[](double,double t,double b)__attribute__((always_inline)){return b/(t+b);});break;
   default:std::fill_n(m,K,1.);
    if(wall&&(type==3||type==4)){
     for(const auto& t:walls){const double a=type==3?1/(t.w*t.w):t.w*t.w,b=type==3?1/(t.z*t.z):t.z*t.z,c=a/(t.q*t.q),s=type==3?1:a*a/(b*b);
      for(int k=0;k<K;k++){double w=freq2[k]*ig;m[k]*=s*(w-b)*(w-b)/((w-a)*(w-a)+w*c);}}
     break;
    }
    for(int j=0;j<depth;j++){const double c=invQ2[j];
     if(type==3)for(int k=0;k<K;k++){double w=freq2[k]*ig;m[k]*=w*w/((1-w)*(1-w)+w*c);}
     else for(int k=0;k<K;k++){double w=freq2[k]*ig;m[k]/=(1-w)*(1-w)+w*c;}
    }
  }
  auto gain=[&](int c,double*__restrict y)__attribute__((always_inline)){
   const double z2=dyn[c]*dyn[c],iz2=1/z2,d2=dq*dq;
   if(z2==1)for(int k=0;k<K;k++)y[k]=m[k];
   else if(forma==1||forma==2){const double s=forma==1?ig*dyn[c]:ig/dyn[c],i2=1/d2;for(int k=0;k<K;k++){const double x=freq2[k]*s,b=x*i2,o=forma==1?z2-x:1-x*z2;y[k]=m[k]*(o*o+b*z2)/((1-x)*(1-x)+b);}}
   else for(int k=0;k<K;k++){double x=freq2[k]*ig,t=(1-x)*(1-x)*d2;y[k]=m[k]*(t+x*z2)/(t+x*iz2);}
   root(y,K);for(int k=0;k<K;k++)y[k]=1+blend*(y[k]-1);
  };
  gain(0,side[0]);const double*l=side[0],*r=l;if(dyn[0]!=dyn[1]){gain(1,side[1]);r=side[1];}
  cross|=ch==1||ch==2;
  if(!cross){double*__restrict a=kernel[0].data();double*__restrict b=kernel[3].data();if(ch!=4)for(int k=0;k<K;k++)a[k]*=l[k];if(ch!=3)for(int k=0;k<K;k++)b[k]*=r[k];return;}
  for(int c=0;c<2;c++){
   double*__restrict a=kernel[c].data();double*__restrict b=kernel[c+2].data();
   if(ch==1)for(int k=0;k<K;k++){double d=(a[k]+b[k])*(.5*(l[k]-1));a[k]+=d;b[k]+=d;}
   else if(ch==2)for(int k=0;k<K;k++){double d=(a[k]-b[k])*(.5*(r[k]-1));a[k]+=d;b[k]-=d;}
   else{if(ch!=4)for(int k=0;k<K;k++)a[k]*=l[k];if(ch!=3)for(int k=0;k<K;k++)b[k]*=r[k];}
  }
 }
 // Design steps: 24 bands, 4 packing, 8 inverse, window, 4 head and 8 remainder transforms.
 static constexpr int Steps=N+4+8+1+12;
 void design(int k){
  if(k<N){
   if(k==0)cross=false;
   if(k==0)for(int i=0;i<=L/2;i++){kernel[0][i]=kernel[3][i]=1;kernel[1][i]=kernel[2][i]=0;}
   if(last[k][0]){freq2=int(last[k][10])&1?flat:bent;band(last[k]);}return;}
  k-=N;
  if(k<4){ // kernels are l<-l, l<-r, r<-l, r<-r
   pack(k);
   {auto& t=(k<2?timeA:timeB)[k&1];std::fill_n(t.begin(),2*D,0.);} // only the first 2D are ever used
   return;}
  k-=4;
  if(k<8){ // time response, centred at D
   int r=k&3;auto* t=k<4?timeA:timeB;synthesise((k<4?ka:kb).r[r],r,work);unfold(t,r);return;}
  k-=8;
  if(k==0){for(auto* t:{timeA,timeB})for(int i:{0,1})for(int n=0;n<2*D;n++)t[i][n]*=taper[n];return;}
  k-=1;
  auto* t=k%2?timeB:timeA;int part=k/2; // part 0-1: head bins 0,2; part 2-5: remainder bins 0-3
  if(part<2){double re[2*M]{},im[2*M]{};std::copy_n(t[0].data(),H,re);std::copy_n(t[1].data(),H,im);analyse(re,im,2*M,2*part,sets[1-live][k%2].r[2*part]);return;}
  double re[2*M],im[2*M];std::copy_n(t[0].data(),2*M,re);std::copy_n(t[1].data(),2*M,im);std::fill_n(re,H,0.);std::fill_n(im,H,0.);
  analyse(re,im,2*M,part-2,sets[1-live][2+k%2].r[part-2]);
 }
 // Bins i=4m+r of one quarter. The response is symmetric, so the upper half reads it backwards.
 void pack(int k){if(wide)packWide(k);else packBody(k);}
 ONYX_AVX2 void packWide(int k){packBody(k);}
 ONYX_BODY void packBody(int k){
  const int from=k*M/4,turn=k<2?4:-4;
  for(int r=0;r<4;r++){
   const int b=k<2?4*from+r:L-4*from-r;const double*p=&kernel[0][b],*q=&kernel[1][b],*s=&kernel[2][b],*t=&kernel[3][b];
   double*__restrict ar=ka.r[r].re+from,*__restrict ai=ka.r[r].im+from,*__restrict br=kb.r[r].re+from,*__restrict bi=kb.r[r].im+from;
   for(int m=0;m<M/4;m++){const int j=turn*m;ar[m]=.5*(p[j]+t[j]);br[m]=.5*(p[j]-t[j]);}
   for(int m=0;m<M/4;m++){const int j=turn*m;ai[m]=.5*(s[j]-q[j]);bi[m]=.5*(s[j]+q[j]);}
  }
 }
 // Adds one bin group to the time response centred at D: samples -M..-1 come from the last block of L, 0..M-1 from the first.
 void unfold(std::vector<double>* t,int r){if(wide)unfoldWide(t,r);else unfoldBody(t,r);}
 ONYX_AVX2 void unfoldWide(std::vector<double>* t,int r){unfoldBody(t,r);}
 ONYX_BODY void unfoldBody(std::vector<double>* t,int r){
  for(int half=0;half<2;half++){
   const int turn=half?0:(3*r)&3;const double*a=work.re,*b=work.im;if(turn&1)std::swap(a,b);
   const double sa=turn==1||turn==2?-1./L:1./L,sb=turn>=2?-1./L:1./L;double*__restrict x=t[0].data()+half*M,*__restrict y=t[1].data()+half*M;
   for(int n=0;n<M;n++){x[n]+=sa*a[n];y[n]+=sb*b[n];}
  }
 }
 // Steps cost different amounts of time (about this many microseconds): pace them by cost, and stop before the block that
 // holds the next boundary, which already has the head to compute.
 static constexpr int cost(int k){return k<N?6:k<N+4?5:k<N+12?10:k<N+13?3:11;}
 static constexpr int Budget=6*N+4*5+8*10+3+12*11,Finish=984;int spent=0;
 void activate(){live=1-live;designing=false;valid=true;}
 Pair tick(Pair x,Stage* st){
  hist[pos%(2*H)]=x;Pair y=out[pos];out[pos]={};pos=(pos+1)%L;
  const int p=pos%H;
  if(p==0){
   if(!valid){snapshot(st);for(int k=0;k<Steps;k++)design(k);activate();}
   else if(designing){while(step<Steps)design(step++);activate();}
   for(int j=0;j<2*H;j++){Pair v=hist[(pos+j)%(2*H)];frame.re[j]=v.l*window[j];frame.im[j]=v.r*window[j];}
   head();ready=true;
  }else if(ready&&p<Snapshot){if(p%64==0&&p/64<=6)remainder(p/64-1);}
  else if(ready&&p==Snapshot){if((designing=snapshot(st)))step=spent=0;}
  else if(designing&&step<Steps&&(p-Snapshot)*Budget>=(spent+cost(step))*(Finish-Snapshot)){spent+=cost(step);design(step++);}
  return y;
 }
};
}
