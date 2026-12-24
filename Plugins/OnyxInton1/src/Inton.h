// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Scales.h"
#include "Read.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <complex>
namespace it {
using std::clamp;
constexpr double pi=3.141592653589793;
enum {Style,Key,Map,Voice,Low,High,Speed,Slide,Amount,Tol,Hold,Vib,VDepth,Formant,Ref,Level,Enable,Link,Group,Listen,ToneVol,Target,Learn,KeyOct,SpeedFX,SlideFX,AmountFX,TolFX,HoldFX,VibFX,VDepthFX,FormantFX,Keys,Octaves=Keys+12,Fine=Octaves+128,SpeedSync,SlideSync,SpeedSyncFX,SlideSyncFX,Count}; // Fine entrou na 1.1.0, Sync na 1.5.0: 0 = som antigo
enum {BaseCount=Fine};
// Sync (1.5.0): Speed e Transition em fracao de compasso, 240000 / BPM / divisor ms, tercinas x 2/3, sem pontuadas.
// 0 = ms livre. Sem BPM do host vale o ms do botao.
inline constexpr const char* syncNames="Off|1/4|1/8|1/16|1/32|1/64|1/128|1/8T|1/16T|1/32T|1/64T|1/128T";
inline double syncMs(int d,double bpm){constexpr int den[]={0,4,8,16,32,64,128,8,16,32,64,128};if(d<=0||d>11||!(bpm>=20&&bpm<=999))return -1;
 return clamp(240000/bpm/den[d]*(d>=7?2./3:1.),.1,800.);}
struct Settings{
 float v[Count]{};
 // Troca Speed e Transition do banco ativo pelo tempo da divisao escolhida.
 void tempo(double bpm){const bool fx=v[Style]!=0;for(int j=0;j<2;j++){const double ms=syncMs(int(v[(fx?SpeedSyncFX:SpeedSync)+j]),bpm);if(ms>0)v[bank(Speed+j)]=float(ms);}}
 int bank(int i)const{return v[Style]&&i>=Speed&&i<=Formant?i+SpeedFX-Speed:i;}
 double get(int i)const{return v[bank(i)];}
 int degree(int n)const{return (n+120-int(v[Key]))%12;}
 int state(int n)const{
  int k=clamp(n,0,127);int a=v[Octaves+k]?int(v[Octaves+k]):int(v[Keys+k%12]);
  if(a)return a;
  return scales[int(v[Map])].cents[degree(n)]<500?1:2;
 }
 double tuned(int n)const{double d=scales[int(v[Map])].cents[degree(n)];return n+(d<500?d*.01:0);}
 double seek(double m,int force,int& key)const{
  if(force>=0){key=force;return key;}
  int here=clamp(int(std::round(m)),0,127),policy=state(here);
  key=-1;if(policy==5)return m;
  double best=1000,t=m;
  for(int i=std::max(0,here-12);i<=std::min(127,here+12);i++){
   if(state(i)!=1||(policy==3&&i<=here)||(policy==4&&i>=here))continue;
   double n=tuned(i),d=std::abs(m-n);
   if(d<best){best=d;t=n;key=i;}
  }
  return t;
 }
};
struct Frame{double hz=0,confidence=0,energy=0;};
// Short, decimated running signal. Evaluate normalized autocorrelation against the newest samples.
struct Tracker{
 float x[4096]{},corr[512]{};
 int div=4,index=0,counter=0,timer=0,hop=0,window=0,maxLag=0;
 double rate=0,dc=0,smooth=0,aa=0,raw=0,alpha=0;
 void start(double sr){
  *this=Tracker{};div=std::max(1,int(std::round(sr/12000.)));rate=sr/div;
  hop=int(std::round(rate*.002));window=int(.012*rate);maxLag=std::min(509,int(rate/55)+2);
  alpha=1-exp(-2*pi*3400/sr);
 }
 bool feed(double sample){
  dc+=.003*(sample-dc);aa+=alpha*(sample-dc-aa);smooth+=alpha*(aa-smooth);raw+=smooth;
  if(++counter<div)return false;
  counter=0;x[index]=x[index+2048]=float(raw/div);raw=0;index=(index+1)&2047;
  if(++timer<hop)return false;
  timer=0;return true;
 }
 // Hard Tune: com a nota ja conhecida, 1,2 periodo basta para ler a altura. A janela curta atrasa menos e a voz gruda antes.
 // Piso de 6 ms (era 3): acima de 200 Hz a leitura tremia e a nota aguda saia aspera (333 Hz: sujeira de -22 para menos de -45 dB); na
 // voz real a afinacao ficou igual.
 Frame detect(double lastHz,bool quick=false){
  const int window=quick&&lastHz>0?clamp(int(1.2*rate/lastHz),int(.006*rate),this->window):this->window;
  const float* p=x+index+2048-window;
  double energy=0,now=0;
  for(int i=0;i<window;i++){energy+=p[i]*p[i];if(i>=window-hop*2)now+=p[i]*p[i];}
  if(energy<window*1.e-8||now<energy*.001)return {};
  double past=0;
  int lo=int(rate/1260.);
  double best=0;
  for(int lag=lo-1;lag<=maxLag;lag++){
   float xy=0,yy=0;const float* y=p-lag;
   for(int i=0;i<window;i++){xy+=p[i]*y[i];yy+=y[i]*y[i];}
   double c=2*xy/(energy+yy+1.e-12);corr[lag]=float(c);past=yy;
   if(lag>lo&&corr[lag-1]>corr[lag-2]&&corr[lag-1]>=c)best=std::max(best,double(corr[lag-1]));
  }
  if(best<.64)return {};
  int lag=lo;
  while(lag<maxLag&&!(corr[lag]>=best*.905&&corr[lag]>corr[lag-1]&&corr[lag]>=corr[lag+1]))lag++;
  if(lag>=maxLag)return {};
  // Right after an onset, longer periods have no history to be compared with. Vowel ringing inside the first
  // cycle correlates at short lags, so a first reading needs that history or a near perfect repetition.
  if(lastHz<=0&&past<energy*.05&&corr[lag]<.92)return {};
  if(lastHz>0){
   int prior=int(rate/lastHz+.5);
   if(std::abs(lag-prior)>prior*.38){
    int left=std::max(lo,int(.925*prior)),right=std::min(maxLag-1,int(1.075*prior+.5));
    int prev=left;
    for(int i=left;i<=right;i++)if(corr[i]>corr[prev])prev=i;
    if(prev>lo&&prev<maxLag&&corr[prev]>.78&&corr[prev]>=best*.92&&corr[prev]>=corr[prev-1]&&corr[prev]>=corr[prev+1]&&lag<prior&&corr[prev]>corr[lag]+.005)lag=prev;
   }
  }
  double a=corr[lag-1],b=corr[lag],c=corr[lag+1];
  double off=clamp(.5*(a-c)/std::min(-1.e-9,a-2*b+c),-.5,.5);
  return {rate/(lag+off),b,sqrt(energy/window)};
 }
};
// Smoothed spectral compensation from a regularised LPC envelope of recent input.
struct Resonance{
 struct Biquad{
  double f=0,w=0,co=0,a=1,x[2]{},y[2]{};
  void init(double hz,double sr,double q=2.4){f=hz;co=-2*cos(2*pi*hz/sr);w=sin(2*pi*hz/sr)/q;}
  double run(int c,double v){
   double d=1/(1+w/a),out=d*((1+w*a)*v+x[c]);
   x[c]=co*(v-out)+y[c];y[c]=(1-w*a)*v-(1-w/a)*out;return out;
  }
 } eq[8],fine[16];
 // Formant fino: dezesseis bandas estreitas. Cada uma olha tres pontos, para nao perder a ressonancia que cai entre bandas.
 double aim[16]{};bool thin=false;
 double coeff[15]{};int tick=0;
 void start(double sr){
  *this=Resonance{};int j=0;
  for(double hz:{300.,460.,700.,1050.,1550.,2250.,3200.,4350.})eq[j++].init(hz,sr);
  for(j=0;j<16;j++)fine[j].init(280*pow(4700/280.,j/15.),sr,10);
 }
 double response(double angle)const{
  std::complex<double> z=std::polar(.96,angle),t=1,h=1;
  for(int j=1;j<=14;j++){t*=z;h+=coeff[j]*t;}
  return -10*log10(std::norm(h)+.00001);
 }
 void update(const Tracker&t,double ratio,bool enabled,bool slim){
  if(slim)thin=true;
  if(thin){ // os passos sao grandes: anda a cada leitura, e so sai do caminho quando volta a zero
   bool still=!slim;for(int j=0;j<16;j++){auto& q=fine[j];q.a+=.12*(pow(10.,aim[j]/40)-q.a);still=still&&fabs(q.a-1)<1.e-5&&aim[j]==0;}
   if(still){thin=false;for(auto& q:fine){q.a=1;q.x[0]=q.x[1]=q.y[0]=q.y[1]=0;}}
  }
  if(++tick%3)return;
  if(enabled){
   // Quadro de 384 amostras decimadas (32 ms) com janela de Hann: o quadro de 216 sem janela fazia o envelope pulsar com o periodo
   // da voz, e a compensacao somava ruido modulado (-46 dB; com Hann 384, -53 dB, igual ao Formant desligado). Rodada 038.
   constexpr int L=384;static const auto hann=[]{std::array<double,L> w{};for(int i=0;i<L;i++)w[i]=.5-.5*cos(2*pi*(i+.5)/L);return w;}();
   const auto*p0=t.x+t.index+2048-L;double r[15]{},p[L];for(int i=0;i<L;i++)p[i]=p0[i]*hann[i];
   for(int j=0;j<=14;j++)for(int i=j;i<L;i++)r[j]+=p[i]*p[i-j];
   double err=r[0]*1.004+1.e-9;
   for(int i=1;i<=14;i++){
    double val=r[i],prev[15];for(int j=1;j<i;j++){prev[j]=coeff[j];val+=coeff[j]*r[i-j];}
    double k=clamp(-val/err,-.985,.985);
    for(int j=1;j<i;j++)coeff[j]=prev[j]+k*prev[i-j];
    coeff[i]=k;err*=1-k*k;
   }
  }
  for(auto& q:eq){
   double f=2*pi*q.f/t.rate;
   double boost=enabled&&!slim?clamp(.62*(response(f)-response(f/ratio)),-3.,3.):0;
   q.a+=.32*(pow(10.,boost/40)-q.a);
  }
  if(thin)for(int j=0;j<16;j++){
   double sum=0;if(enabled&&slim)for(double s:{-.12,0.,.12}){const double f=2*pi*fine[j].f*exp2(s)/t.rate;sum+=response(f)-response(f/ratio);}
   aim[j]=clamp(sum/3,-12.,12.);
  }
 }
 double run(int c,double in){for(auto&q:eq)in=q.run(c,in);if(thin)for(auto&q:fine)in=q.run(c,in);return in;}
};
// Two fractional read heads. A new splice is one local period away from the current read head.
struct Shift{
 float buffer[2][32768]{};int head=0,delay=0,steps=0,total=0;
 double pos=0,next=0,velocity=0,slew=0,period=0;bool moving=false;
 // While the voice moves between notes one period no longer lines up the splice: look near it for the distance where the
 // target resembles the current stretch most. At most 48 points per distance, whatever the pitch or sample rate.
 double match(double dir)const{
  const int W=std::max(16,int(period*.8)),hop=std::max(3,W/48);double now[64],best=-2,at=period;int n=0;
  for(int j=0;j<W&&n<64;j+=hop)now[n++]=sample(0,pos+j)+sample(1,pos+j);
  for(int k=-25;k<=25;k++){
   const double d=period*(1+.02*k),to=pos+dir*d;if(to<3||to+W>32000)continue;
   double xy=0,xx=0,yy=0;for(int i=0;i<n;i++){const double b=sample(0,to+i*hop)+sample(1,to+i*hop);xy+=now[i]*b;xx+=now[i]*now[i];yy+=b*b;}
   const double c=xy/sqrt(xx*yy+1.e-20)-.0005*std::abs(k);if(c>best){best=c;at=d;}
  }
  return at;
 }
 // How much the corrected stretch resembles the original one, from the newest sample available to a period back.
 double same()const{
  const double from=3-std::min(pos,double(delay));const int W=int(period-from),hop=std::max(2,W/64);double xy=0,xx=0,yy=0;
  for(int j=0;j<W;j+=hop){const double a=sample(0,pos+from+j)+sample(1,pos+from+j),b=sample(0,delay+from+j)+sample(1,delay+from+j);xy+=a*b;xx+=a*a;yy+=b*b;}
  return xx<1.e-9&&yy<1.e-9?1:xy/sqrt(xx*yy+1.e-20);
 }
 void start(double sr){moving=false;head=steps=0;velocity=0;delay=int(std::round(sr*.002));pos=delay;slew=1-exp(-1800/sr);period=sr/220;for(auto&b:buffer)std::fill_n(b,32768,0.f);}
 double sample(int c,double age)const{
  age=clamp(age,2.,32760.);int n=int(age);double u=age-n;
  const auto* p=buffer[c];int i=head-n;
  double a=p[(i+1)&32767],b=p[i&32767],d=p[(i-1)&32767],e=p[(i-2)&32767];
  return b+.5*u*(d-a+u*(2*a-5*b+4*d-e+u*(3*(b-d)+e-a)));
 }
 // O que vai para a saida e lido com 8 pontos. Perto demais da amostra mais nova faltam pontos: fica o cubico.
 double clear(int c,double age)const{if(age<4||age>32750)return sample(c,age);const int n=int(age),i=head-n;const auto* p=buffer[c];return shared::sinc8.read(age-n,[&](int j){return double(p[(i+3-j)&32767]);});}
 void process(double&l,double&r,double ratio,double strength,double T,Resonance& form){
  buffer[0][head]=float(l);buffer[1][head]=float(r);
  velocity+=slew*((1-ratio)-velocity);
  if(strength<.0001){steps=0;pos=delay;velocity=0;}
  else{
   period+=slew*(T-period);
   if(!steps){
    double margin=std::max(4.,period*.19);
    if((velocity<0&&pos<margin+3)||(velocity>0&&pos>period+margin+3)){
     const double jump=moving?match(velocity<0?1:-1):period;next=pos+(velocity<0?jump:-jump);
     total=steps=std::max(3,int(std::min(period*.83,(pos-2)/std::max(.001,-velocity+.01))));
    }
   }
  }
  double blend=steps?1-steps/double(total):0;blend*=blend*(3-2*blend);
  for(int c=0;c<2;c++){
   double dry=buffer[c][(head-delay)&32767],y=clear(c,pos);
   if(steps)y+=blend*(clear(c,next)-y);
   y=form.run(c,y);
   (c?r:l)=dry+strength*(y-dry);
  }
  pos+=velocity;if(steps){next+=velocity;if(--steps==0)pos=next;}
  head=(head+1)&32767;
 }
};
struct Engine{
 Tracker tracker;Shift shift;Resonance form;
 double sr=48000,frequency=0,note=0,goal=0,ratio=1,strength=0,amount=0,centre=0,detune=0,slowPitch=0,level=1,fade=0,step=0,tonePhase=0,toneGain=0,toneHz=440;
 double since=0,drift=0,hS=1,uS=0,dS=0,prevRaw=0;int motion=0,jump=0,settled=0;int target=-1,pending=-1,wait=0,lost=0,lock=0;double conf=0,lastRaw=0;
 // Correct Pitch: a correcao segue o centro da nota, e o movimento curto da voz passa inteiro. O centro e uma media em que os trechos
 // parados pesam mais; enquanto a voz se move, a correcao fica onde estava e so anda quando a nota nova assenta.
 double weight=0,hold=0,edge=0,past=0,older=0,turn=0;int way=0,swings=0;
 // Vibrato: idas e voltas regulares entre 55 e 150 ms. Com duas seguidas, o meio entre os extremos diz qual e a nota.
 void sway(){
  turn+=step;
  if(!way){way=1;edge=past=older=note;held=0;}
  if(held<256)trail[held++]=note;
  if((note-edge)*way>0){edge=note;turn=std::min(turn,400.);last=turn;}
  else if((edge-note)*way>.1){
   const double half=last,size=std::abs(edge-past);
   // Ida e volta lenta (meio periodo de 150 a 400 ms, ate 0,8 semitom) e expressao, nao desafinacao: tres seguidas e o centro
   // vira o meio dos extremos, como no vibrato. Uma deriva nao tem viradas e continua corrigida. Trinado de semitom fica de fora.
   // Trinado nao e vibrato: a voz para nas notas. Numa senoide, 51% do meio periodo fica a menos de 15% da amplitude de um
   // extremo; num trinado, 75% ou mais. Acima de 68% (e de 0,7 semitom) a ida e volta e troca de nota.
   int near=0;for(int i=0;i<held;i++)near+=std::abs(trail[i]-edge)<.15*size||std::abs(trail[i]-past)<.15*size;
   const bool plateau=size>.7&&held>8&&near>.68*held;held=0;
   const bool fast=half>=55&&half<=150&&size>.2&&size<2.6&&!plateau,slow=!fast&&half>150&&half<=400&&size>.15&&size<.8;
   swings=fast?std::min(swings+1,6):0;slows=slow?std::min(slows+1,6):0;
   older=past;past=edge;turn-=last;last=turn;edge=note;way=-way;
  }
  if(turn>190)swings=0;if(turn>450)slows=0;
 }
 // Motor adaptativo (2.1): ritmo do canto. pace e a duracao tipica das ultimas notas, em ms: cai quando elas vem curtas (melisma,
 // rap) e sobe na hora em que uma nota se sustenta. Abaixo de 450 ms, Speed e Transition encurtam por dentro; em 200 ms ou menos
 // valem 7 e 8% do botao, sem descer de 1 e 10 ms (o ajuste do OnyxMC): quem pede uma correcao lenta continua mais lento. Nunca alonga nada: ajuste ja rapido e canto lento soam como antes, e nem o
 // botao nem a automacao se mexem. So no Correct Pitch; o Hard Tune faz exatamente o que o botao diz.
 static double tetoSpeed(double ms){return std::max(1.,.45*ms);}static double tetoSlide(double ms){return std::max(10.,.65*ms);}
 double pace=600,age=0;
 void nota(){pace+=.6*(std::min(age,1000.)-pace);age=0;}
 double pressa()const{return clamp((450-std::max(pace,age))/250,0.,1.);}
 double rapido(double ms,double teto)const{const double a=pressa();return a<=0||ms<=teto?ms:std::exp((1-a)*std::log(ms)+a*std::log(teto));}
 double last=0;
 int slows=0,held=0;double trail[256]{};
 bool swaying()const{return (swings>=3||slows>=3)&&std::abs(note-middle())<.75*std::abs(past-older)+.25;} // saiu da faixa: e nota nova
 double middle()const{return .5*(past+older);}
 // O detector ouve a soma dos canais. Com os lados em fase oposta (dobra invertida, cabo trocado) a soma some e nada era
 // corrigido: se ela cai 14 dB abaixo do canal mais forte por uns 30 ms, ouve so esse canal; volta quando a soma passa de -9 dB.
 double eL=0,eR=0,eM=0;int lado=0;
 double ouve(double l,double r){
  const double m=.5*(l+r),k=1/(.03*sr);eL+=k*(l*l-eL);eR+=k*(r*r-eR);eM+=k*(m*m-eM);const double top=std::max(eL,eR);
  if(top>1e-12){if(lado==0&&eM<.04*top)lado=eL>=eR?1:2;else if(lado&&eM>.125*top)lado=0;}
  return lado==1?l:lado==2?r:m;}
 void init(double fs){
  sr=fs;pace=600;age=0;eL=eR=eM=0;lado=0;weight=hold=edge=past=older=turn=last=0;way=swings=slows=0;tracker.start(fs);shift.start(fs);form.start(fs);
  prevRaw=0;hS=1;uS=dS=0;motion=jump=settled=0;target=pending=-1;wait=lost=lock=0;frequency=note=goal=centre=amount=strength=detune=slowPitch=conf=lastRaw=tonePhase=toneGain=0;
  fade=1-exp(-1600/sr);ratio=level=1;step=tracker.hop*1000./tracker.rate;
 }
 void update(const Settings&p,int forced){
  Frame f=tracker.detect(frequency,p.v[Style]>0);bool hard=p.v[Style],slim=p.v[Fine]&&p.get(Formant);double ref=p.v[Ref];
  double raw=f.hz?69+12*log2(f.hz/ref):0;
  bool valid=f.hz>=p.v[Low]&&f.hz<=p.v[High]&&f.confidence>.66;
  if(valid&&target>=0&&std::abs(raw-note)>7){
   jump=std::abs(raw-lastRaw)>1.2?1:jump+1;
   if(jump<(hard?3:5)){lastRaw=raw;return;}
  }
  jump=0;
  if(valid&&target<0&&frequency<=0){
   // A first reading is accepted when two in a row agree. A doubtful one has to repeat for longer.
   settled=std::abs(raw-lastRaw)>.4?0:settled+1;lastRaw=raw;
   if(settled<(f.confidence>.85?1:4))return;
  }
  lastRaw=raw;
  if(!valid){
   // Stop correcting at once, but go back to the dry signal only when both look alike: crossfading them out of phase
   // cancels harmonics and sounds like a wrong octave. After 20 readings go back anyway.
   if(++lost>=2){if(lost>=20||(lost>=4&&shift.same()>.8))amount=0;ratio=1;conf=0;}
   if(lost>=4){if(target>=0&&age>30)nota();age=0;frequency=0;target=pending=-1;wait=lock=0;detune=0;}
   form.update(tracker,1,false,slim);return;
  }
  lost=0;frequency=f.hz;conf=f.confidence;
  // drift: velocidade da voz em semitons por segundo. Acima de 40 e troca de nota, nao vibrato: segue mais rapido e aceita logo.
  bool fresh=target<0;
  auto coef=[&](double ms){return 1-exp(-step/std::max(ms,.01));};
  if(fresh||std::abs(raw-note)>1.1){note=raw;if(fresh)drift=0;}else {const double was=note;note+=coef(hard?1.:std::abs(drift)>40.&&!fresh?2.:4.)*(raw-note);drift+=coef(5)*((note-was)/step*1000-drift);}
  if(!fresh&&std::abs(raw-prevRaw)>.15)motion=20;else if(motion>0)--motion;
  prevRaw=raw;shift.moving=motion>0;
  if(hard||fresh){way=swings=slows=0;turn=last=0;}
  if(!hard)sway();
  int k;double aim=p.seek(!hard&&swaying()?centre:note,forced,k);
  if(k<0||!p.v[Enable]||p.get(Amount)<=0){
   target=-1;detune=amount=0;ratio=1;form.update(tracker,1,false,slim);return;
  }
  bool changed=false;age+=step;
  const double veloz=hard?p.get(Speed):rapido(p.get(Speed),tetoSpeed(p.get(Speed)));double passagem=hard?p.get(Slide):rapido(p.get(Slide),tetoSlide(p.get(Slide)));
  if(fresh){target=k;goal=aim;centre=slowPitch=note;detune=0;lock=0;}
  else if(k!=target){
   double old=p.tuned(target),distance=std::abs(note-old)-std::abs(note-aim);
   if(pending!=k){pending=k;wait=0;}wait++;
   bool immediate=forced>=0||std::abs(drift)>40.||p.state(target)!=1||std::abs(note-old)>2.1;
   double tol=p.get(Tol),ms=p.get(Hold);
   bool accept=(!tol&&!ms)||(tol>0&&distance*50>=tol)||(ms>0&&wait*step>=ms);
   if(immediate||accept){goal=aim;target=k;pending=-1;wait=0;if(age>30)nota();if(!hard)passagem=rapido(p.get(Slide),tetoSlide(p.get(Slide)));lock=std::max(1,int(passagem/step));changed=true;}
  }else{goal=aim;pending=-1;wait=0;}
  // Five time constants: the slide is over in the time the control shows.
  const double depth=p.get(Vib)?p.get(VDepth)*.01:0,ms=lock>0?passagem*.20:veloz;
  if(lock>0)lock--;
  if(!hard){
   // Janela do centro: dez vezes a Speed, de 2 a 400 ms. Com piso de 20 ms a Speed rapida (0,1 ms) nao chegava ao centro, que ficava
   // atras da voz no ataque e corrigia demais ou de menos (voz real, 22/12/2026).
   const double span=clamp(veloz*10.,2.,400.);
   if(fresh){weight=0;hold=goal-note;detune=clamp(hold,-12.,12.);}
   bool restart=fresh||changed;
   if(!fresh&&(changed||(!swaying()&&std::abs(note-centre)>.65))){centre=note;weight=0;hold=detune*.5;restart=true;}
   if(!swaying()&&!fresh&&std::abs(drift)>25.){centre=note;weight=0;hold-=hold*coef(25.);restart=true;}
   if(swaying()&&pending<0){centre+=coef(60)*(middle()-centre);weight=std::max(weight,60.);}
   else if(pending<0){const double still=step/(1+drift*drift/225.);weight+=still;centre+=std::min(1.,still/std::min(weight,span))*(note-centre);}
   // Tempo na nota: volta a zero junto com o peso (troca de nota, salto de mais de 0,65 semitom do centro, glide). Sem isso a
   // confianca ficava alta no meio do glide e puxava a voz para a nota antiga ate a troca (Voz 2, 1:23,5: +79 e -93 cents).
   since=restart?0:since+step;
   // Confianca na nota: cresce com o tempo parado (preserva o glide) ou com o tempo na nota, na escala de Transition/4. A Speed fica
   // fora: ela ja e a constante de tempo da correcao, e entrar aqui tambem somava atraso as Speeds altas (controles_inton, 1.5.0).
   // So o tempo parado deixava a voz que nunca para (rap melodico, ornamentos) quase sem correcao.
   const double T=clamp(passagem*.25,2.,400.),sure=forced>=0?1:std::max(weight/(weight+5.),since/(since+T)),want=hold+sure*(goal-centre-hold)+(depth-1)*(note-centre);
   // Estados vocais (1.5.0): modelo de Markov de 3 estados sobre a velocidade da altura (st/s): parado, subindo, descendo.
   // Subir e descer so passam por parado, entao a oscilacao (que troca de sinal) nao vira glide, e o glide lento acumula.
   // A correcao vale na proporcao da chance de a voz estar parada: no glide ela nao puxa para a nota antiga (Voz 2, 1:23,5;
   // 280 transicoes de Mi menor: 10 disparos -> 0), e a nota parada continua corrigida com a Speed pedida.
   {auto g=[](double x,double m,double s){const double z=(x-m)/s;return std::exp(-.5*z*z)/s;};
    const double eh=g(drift,0,14),eu=drift>0?g(drift,30,15):1e-9,ed=drift<0?g(drift,-30,15):1e-9;
    const double h=(hS*.995+(uS+dS)*.15)*eh,u=(hS*.0025+uS*.85)*eu,d=(hS*.0025+dS*.85)*ed,s=h+u+d+1e-30;
    hS=h/s;uS=u/s;dS=d/s;if(fresh||swaying()){hS=1;uS=dS=0;}}
   const double still=hold+(want-hold)*hS;
   if(!fresh)detune+=coef(ms)*(clamp(still,-12.,12.)-detune);
  }else{
  centre+=coef(42)*(note-centre);
  slowPitch+=coef(7)*(note-slowPitch);
  double residual=clamp(slowPitch-centre,-.48,.48);
  if(changed||fabs(note-centre)>.65){centre=slowPitch=note;residual=0;}since=fresh||changed?0:since+step;
  // The end of a slide between notes is not vibrato: keep the natural movement only once the note has settled.
  const double keep=depth*clamp((since-90.)/110.,0.,1.);
  const double wanted=goal-note+keep*residual;
  // Note after silence: there is no previous pitch to glide from, so start on the corrected one.
  if(fresh)detune=clamp(wanted,-12.,12.);else detune+=coef(ms)*(clamp(wanted,-12.,12.)-detune);
  }
  // Low confidence means less correction, never a mix of corrected and dry: they sit up to a period apart and cancel harmonics.
  double correction=detune*p.get(Amount)*.01*clamp((conf-.66)/.16,0.,1.);
  ratio=exp2(correction/12.);
  amount=conf>.66?1:0;
  form.update(tracker,ratio,p.get(Formant)&&fabs(correction)>.025,slim);
 }
 void process(double& l,double&r,const Settings&p,int force,int tone){
  if(tracker.feed(ouve(l,r)))update(p,force);
  strength+=fade*(amount-strength);
  shift.process(l,r,ratio,strength,frequency?sr/frequency:shift.period,form);
  if(tone>=0)toneHz=p.v[Ref]*exp2((tone-69.)/12);
  toneGain+=fade*((tone>=0?pow(10.,p.v[ToneVol]*.05):0)-toneGain);
  tonePhase+=toneHz/sr;if(tonePhase>=1)tonePhase-=1;
  double t=toneGain*sin(2*pi*tonePhase);
  level+=fade*(pow(10.,p.v[Level]*.05)-level);
  l=l*level+t;r=r*level+t;
 }
};
}
