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
enum {Style,Key,Map,Voice,Low,High,Speed,Slide,Amount,Tol,Hold,Vib,VDepth,Formant,Ref,Level,Enable,Link,Group,Listen,ToneVol,Target,Learn,KeyOct,SpeedFX,SlideFX,AmountFX,TolFX,HoldFX,VibFX,VDepthFX,FormantFX,Keys,Octaves=Keys+12,Fine=Octaves+128,Count}; // Fine entrou na 1.1.0: 0 = som antigo
enum {BaseCount=Fine};
struct Settings{
 float v[Count]{};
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
 Frame detect(double lastHz,bool quick=false){
  const int window=quick&&lastHz>0?clamp(int(1.2*rate/lastHz),int(.003*rate),this->window):this->window;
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
   auto*p=t.x+t.index+2048-216;double r[15]{};
   for(int j=0;j<=14;j++)for(int i=j;i<216;i++)r[j]+=p[i]*p[i-j];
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
 double since=0,drift=0,prevRaw=0;int motion=0,jump=0,settled=0;int target=-1,pending=-1,wait=0,lost=0,lock=0;double conf=0,lastRaw=0;
 // Correct Pitch: a correcao segue o centro da nota, e o movimento curto da voz passa inteiro. O centro e uma media em que os trechos
 // parados pesam mais; enquanto a voz se move, a correcao fica onde estava e so anda quando a nota nova assenta.
 double weight=0,hold=0,edge=0,past=0,older=0,turn=0;int way=0,swings=0;
 // Vibrato: idas e voltas regulares entre 55 e 150 ms. Com duas seguidas, o meio entre os extremos diz qual e a nota.
 void sway(){
  turn+=step;
  if(!way){way=1;edge=past=older=note;}
  if((note-edge)*way>0){edge=note;turn=std::min(turn,400.);last=turn;}
  else if((edge-note)*way>.1){
   const double half=last,size=std::abs(edge-past);
   swings=half>=55&&half<=150&&size>.2&&size<2.6?std::min(swings+1,6):0;
   older=past;past=edge;turn-=last;last=turn;edge=note;way=-way;
  }
  if(turn>190)swings=0;
 }
 double last=0;
 bool swaying()const{return swings>=3&&std::abs(note-middle())<.75*std::abs(past-older)+.25;} // saiu da faixa: e nota nova
 double middle()const{return .5*(past+older);}
 void init(double fs){
  sr=fs;weight=hold=edge=past=older=turn=last=0;way=swings=0;tracker.start(fs);shift.start(fs);form.start(fs);
  prevRaw=0;motion=jump=settled=0;target=pending=-1;wait=lost=lock=0;frequency=note=goal=centre=amount=strength=detune=slowPitch=conf=lastRaw=tonePhase=toneGain=0;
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
   if(lost>=4){frequency=0;target=pending=-1;wait=lock=0;detune=0;}
   form.update(tracker,1,false,slim);return;
  }
  lost=0;frequency=f.hz;conf=f.confidence;
  // drift: velocidade da voz em semitons por segundo. Acima de 40 e troca de nota, nao vibrato: segue mais rapido e aceita logo.
  bool fresh=target<0;
  auto coef=[&](double ms){return 1-exp(-step/std::max(ms,.01));};
  if(fresh||std::abs(raw-note)>1.1){note=raw;if(fresh)drift=0;}else {const double was=note;note+=coef(hard?1.:std::abs(drift)>40.&&!fresh?2.:4.)*(raw-note);drift+=coef(5)*((note-was)/step*1000-drift);}
  if(!fresh&&std::abs(raw-prevRaw)>.15)motion=20;else if(motion>0)--motion;
  prevRaw=raw;shift.moving=motion>0;
  if(hard||fresh){way=swings=0;turn=last=0;}
  if(!hard)sway();
  int k;double aim=p.seek(!hard&&swaying()?centre:note,forced,k);
  if(k<0||!p.v[Enable]||p.get(Amount)<=0){
   target=-1;detune=amount=0;ratio=1;form.update(tracker,1,false,slim);return;
  }
  bool changed=false;
  if(fresh){target=k;goal=aim;centre=slowPitch=note;detune=0;lock=0;}
  else if(k!=target){
   double old=p.tuned(target),distance=std::abs(note-old)-std::abs(note-aim);
   if(pending!=k){pending=k;wait=0;}wait++;
   bool immediate=forced>=0||std::abs(drift)>40.||p.state(target)!=1||std::abs(note-old)>2.1;
   double tol=p.get(Tol),ms=p.get(Hold);
   bool accept=(!tol&&!ms)||(tol>0&&distance*50>=tol)||(ms>0&&wait*step>=ms);
   if(immediate||accept){goal=aim;target=k;pending=-1;wait=0;lock=std::max(1,int(p.get(Slide)/step));changed=true;}
  }else{goal=aim;pending=-1;wait=0;}
  // Five time constants: the slide is over in the time the control shows.
  const double depth=p.get(Vib)?p.get(VDepth)*.01:0,ms=lock>0?p.get(Slide)*.20:p.get(Speed);
  if(lock>0)lock--;
  if(!hard){
   const double span=clamp(p.get(Speed)*10.,20.,400.);
   if(fresh){weight=0;hold=goal-note;detune=clamp(hold,-12.,12.);}
   else if(changed||(!swaying()&&std::abs(note-centre)>.65)){centre=note;weight=0;hold=detune*.5;}
   if(!swaying()&&!fresh&&std::abs(drift)>25.){centre=note;weight=0;hold-=hold*coef(25.);}
   if(swaying()&&pending<0){centre+=coef(60)*(middle()-centre);weight=std::max(weight,60.);}
   else if(pending<0){const double still=step/(1+drift*drift/225.);weight+=still;centre+=std::min(1.,still/std::min(weight,span))*(note-centre);}
   since=fresh||changed?0:since+step;
   const double sure=forced>=0?1:weight/(weight+5.),want=hold+sure*(goal-centre-hold)+(depth-1)*(note-centre);
   if(!fresh)detune+=coef(ms)*(clamp(want,-12.,12.)-detune);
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
  if(tracker.feed(.5*(l+r)))update(p,force);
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
