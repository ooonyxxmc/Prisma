// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "desvio.h"
#include "Engine.h"
#include "Suave.h"
#include "Phase.h"
using namespace juce;
using namespace prism;
using Str=String;
const char* stages[]={"FET 76","OPTO 2A","CLEAN"};
double fc(int i){constexpr double defaults[]={55,110,240,500,1200,2500,6200,12000};return i<8?defaults[i]:30*pow(600.,(i-8)/15.);}
struct Rack:AudioProcessor,private AsyncUpdater{
 std::unique_ptr<Linear> linear=std::make_unique<Linear>();
 Natural natural;int currentPhase=-1;
 static int phaseDelay(int mode){return mode==2?4096:mode==1?64:0;}
 std::vector<Pair> delay;int write=0;
 std::atomic<int> latency{0};
 void handleAsyncUpdate()override{setLatencySamples(latency.load());}
 int samples(double sr){if(IS_EQ)return phaseDelay(int(val(PhaseMode)));return int(std::round(sr*.001*val(Ahead)));}
 ~Rack()override{cancelPendingUpdate();}
 AudioProcessorValueTreeState state;
 std::array<RangedAudioParameter*,Total> pars{};
 std::array<std::atomic<float>*,Total> raw{};
 Duck ducks[2];std::atomic<float> reduction[2]{},detector[2]{};std::atomic<int> monitor{-1},page{0};
 Stage st[N];std::atomic<float> gr[N]{},meter[N]{},tempo{120},fs{48000},out{0},lrPk[2]{};
 std::atomic<int> listen{-1},head{0};std::atomic<float> ring[3][8192]{};
 // 5 seconds, 240 peak bins per second. Audio thread publishes complete bins.
 std::atomic<float> trace[3][3][1200]{};std::atomic<int> clockPos{0};
 float accum[3][3]{};int frame=0;
 std::atomic<bool> wired{false};
 double mix=1,volume=1;bool fresh=true;
 static AudioProcessorValueTreeState::ParameterLayout layout(){
  AudioProcessorValueTreeState::ParameterLayout l;int base=0;Str prefix;
  auto f=[&](int j,Str name,float lo,float hi,float init,float step,Str unit="",float middle=0){
   NormalisableRange<float> rng(lo,hi,step);if(middle>lo&&middle<hi&&middle!=0)rng.setSkewForCentre(middle);
   l.add(std::make_unique<AudioParameterFloat>(ParameterID{"ox"+Str(base+j),1},prefix+name,rng,init,AudioParameterFloatAttributes().withLabel(unit).withStringFromValueFunction([=](float v,int){return Str(v,step>=1?0:step>=.1f?1:step>=.01f?2:3)+unit;})));
  };
  auto menu=[&](int j,Str name,Str data,int init=0){
   l.add(std::make_unique<AudioParameterChoice>(ParameterID{"ox"+Str(base+j),1},prefix+name,StringArray::fromTokens(data,"|",""),init));};
  for(int i=0;i<N;i++){
   base=i*Count;prefix=IS_EQ?"B"+Str(i+1)+" ":Str(stages[i])+" ";
   bool fet=!IS_EQ&&i==0,opt=!IS_EQ&&i==1;
   menu(On,"Active","Off|On",IS_EQ?i==0:true);
   if(IS_EQ||i<2)menu(Shape,"Type",IS_EQ?"Bell|Low shelf|High shelf|Low cut|High cut|Notch|Band pass|All pass":fet?"4:1|8:1|12:1|20:1|All":"Compress|Limit");
   if(IS_EQ){f(Freq,"Frequency",20,20000,i==0?1000:fc(i),1," Hz",632);f(Q,"Q",.1,25,1,.01,"",1.4);menu(Slope,"Cut slope","12 dB/oct|24 dB/oct|36 dB/oct|48 dB/oct");}
   f(Gain,IS_EQ?"Gain":"Makeup",-24,24,0,.1," dB");
   menu(Chan,"Target","Stereo|Mid|Side|Left|Right");
   f(Thresh,"Threshold",-72,0,opt?-23:-18,.1," dB");
   if(!fet&&!opt)f(Ratio,"Ratio",1,40,IS_EQ?40:3,.1,":1",4);
   f(Atk,"Attack",fet?.02:.1,fet?.8:200,fet?.25:opt?10:IS_EQ?4:15,fet?.001:.1," ms",fet?.2:12);
   f(Rel,"Release",fet?50:5,fet?1100:3000,opt?60:IS_EQ?200:125,1," ms",180);
   f(Knee,"Knee",0,30,opt?12:fet?2:6,.1," dB");
   f(prism::Range,"Range",IS_EQ?-24:0,IS_EQ?24:60,IS_EQ?0:18,.1," dB");
   f(Hold,"Hold",0,500,0,1," ms");
   menu(Source,"Source","Internal|External");if(IS_EQ)menu(Free,"SC filter","Band|Free");
   if(IS_EQ){f(Low,"SC low cut",20,20000,70,1," Hz",632);f(High,"SC high cut",20,20000,16000,1," Hz",632);}
   f(Trim,"SC trim",-24,24,0,.1," dB");menu(Pick,"Trigger","Stereo|Mid|Side|Left|Right");
   f(Link,"Stereo link",0,100,100,1,"%");menu(Mode,"Detector","Peak|RMS",opt);
   if(!IS_EQ)menu(prism::Grid,"Release sync","Manual|1/2|1/2 T|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32|1/32 T|1/64|1/64 T");
   if(!IS_EQ)f(prism::Colour,"Colour",0,100,fet?32:opt?40:0,1,"%");
   if(!IS_EQ){menu(Makeup,"Auto makeup","Manual|Auto");if(i==2)menu(Action,"Action","Compress|Expand|Upward|Gate");}
   f(Parallel,"Blend",0,100,100,1,"%");menu(AutoR,"Adaptive","Fixed|Auto",!IS_EQ&&i==2);
  }
  base=0;prefix="";f(Wet,"Mix",0,100,100,1,"%");f(Output,"Output",-24,12,0,.1," dB");
  if(!IS_EQ){menu(Clock,"Tempo","Host|Manual");f(Manual,"BPM",30,300,120,.1," BPM");}
  if(!IS_EQ)menu(Order,"Model","FET 76|Opto 2A|Clean",2);
  if(!IS_EQ)f(Ahead,"Lookahead",0,10,0,.1," ms");
  menu(Delta,"Monitor","Normal|Delta");
  if(IS_EQ){menu(PhaseMode,"Processing","Zero Latency|Natural Phase|Linear Phase");
   for(int i=0;i<N;i++)menu(Ext+i,"B"+Str(i+1)+" Brickwall","Off|On"); // so age com Cut slope em 48 dB/oct; o menu antigo guarda a escala da automacao
   menu(Exact,"Analog HF","Off|On",1); // curva analogica nos agudos; desligada, o som e o de sempre
   menu(Voicing,"Voicing","Legacy|2.2",1);menu(Smooth,"Smooth","Off|On");f(SmoothDepth,"Smooth depth",0,100,50,1,"%");f(SmoothSharp,"Smooth sharpness",0,100,50,1,"%");
   return l;}
  menu(RouteSC,"SC routing","Main only|SC only|Main + SC");
  for(int i=0;i<2;i++){
   base=SC0+i*Count;prefix="SC "+Str(i+1)+" ";
   menu(On,"Power","Off|On",i==0);
   menu(Source,"Key","Internal|External",1);
   menu(Pick,"Input","Stereo|Mid|Side|Left (3)|Right (4)");
   menu(Chan,"Target","Stereo|Mid|Side");
   menu(Free,"Filter","Band|Free",1);
   menu(Mode,"Detector","Peak|RMS");
   f(Low,"Key low",20,20000,30,1," Hz",632);f(High,"Key high",20,20000,170,1," Hz",632);
   f(Freq,"Target low",20,20000,20,1," Hz",632);f(Q,"Target high",20,20000,145,1," Hz",632);
   f(Trim,"Key trim",-24,24,0,.1," dB");f(Link,"Link",0,100,100,1,"%");
   f(Thresh,"Threshold",-72,0,-26,.1," dB");f(prism::Range,"Range",0,24,5,.1," dB");
   f(Ratio,"Ratio",1,40,5,.1,":1",4);f(Knee,"Knee",0,24,4,.1," dB");
   f(Atk,"Attack",.1,200,.5,.1," ms",8);f(Hold,"Hold",0,500,12,1," ms");
   f(Rel,"Release",5,3000,100,1," ms",150);
   menu(prism::Grid,"Sync","Manual|1/2|1/2 T|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32|1/32 T|1/64|1/64 T",9);
  }
  return l;
 }
 Rack():AudioProcessor(BusesProperties().withInput("Main",AudioChannelSet::stereo(),true).withInput("Sidechain",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"PrismaState",layout()){
  for(int i=0;i<Total;i++){auto key="ox"+Str(i);if((pars[i]=state.getParameter(key)))raw[i]=state.getRawParameterValue(key);}
 }
 float val(int i)const{return raw[i]?raw[i]->load():0;}
 prisma::Desvio desvio;Suave suave;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);suave.prepara(sr);for(auto&d:ducks)d=Duck{};frame=0;clockPos=0;fs=sr;fresh=true;write=0;currentPhase=-1;delay.assign(8192,Pair{});latency=samples(sr);setLatencySamples(latency.load());for(auto&s:st)s=Stage{};}
 void releaseResources()override{}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{
  auto x=b.getMainInputChannelSet();return (x==AudioChannelSet::stereo()||x==AudioChannelSet::mono())&&x==b.getMainOutputChannelSet()&&b.getChannelSet(true,1).size()<=2;
 }
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>& buf,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,buf);prisma::Desvio::Passagem passa_(desvio,buf,getLatencySamples());
  ScopedNoDenormals lock;
  auto main=getBusBuffer(buf,true,0),sc=getBusBuffer(buf,true,1);int nc=sc.getNumChannels();wired=nc>0;
  Values v{};for(int i=0;i<Total;i++){
   v[i]=val(i);
   if(IS_EQ&&i<Wet&&i%Count==On&&!v[i]&&st[i/Count].enabled<=.0001&&listen.load()!=i/Count)i+=Count-1;
  }
  int pm=int(v[PhaseMode]);
  if(pm!=currentPhase){
   currentPhase=pm;linear->reset();natural=Natural{};for(auto&s:st)s=Stage{};
   std::fill(delay.begin(),delay.end(),Pair{});write=0;
  }
  double bpm=IS_EQ?120:v[Manual];if(!v[Clock])if(auto*h=getPlayHead())if(auto pos=h->getPosition())if(auto t=pos->getBpm())bpm=*t;
  tempo=std::clamp(bpm,1.,999.);int solo=listen.load();
  constexpr int orders[][3]={{0,1,2},{1,0,2},{2,0,1},{2,1,0},{0,2,1},{1,2,0}};
  int ids[N],cnt=0;double rate=fs.load(),smoothing=1-std::exp((IS_EQ?-2200.:-250.)/rate);
  for(int j=0;j<N;j++){
   int i=j;
   if((v[RouteSC]!=1&&(IS_EQ||i==int(v[Order]))&&(v[i*Count+On]||st[i].enabled>.0001))||solo==i){
    st[i].nova=v[Voicing]>.5f;st[i].setup(&v[i*Count],i,rate*(pm==1?2:1),tempo,IS_EQ&&v[Ext+i]>0,IS_EQ&&v[Exact]>0);ids[cnt++]=i;
   }else {gr[i]=meter[i]=0;if(st[i].ready)st[i]=Stage{};st[i].joining=true;}
  }
  double vol=amp(v[Output]),wet=v[Wet]*.01,peak=0;
  if(fresh){mix=wet;volume=vol;fresh=false;}
  int ahead=phaseDelay(pm);
  if(ahead!=latency){latency=ahead;triggerAsyncUpdate();}
  int view=page.load()-1;int cursor=head.load(),route=int(v[RouteSC]),aud=monitor.load();
  bool run[2]{};
  for(int u=0;u<2;u++){
   int base=SC0+u*Count;
   run[u]=(route&&(v[base+On]||ducks[u].fade>.0001))||aud==u;
   if(run[u])ducks[u].setup(&v[base],rate,tempo);
   else if(ducks[u].key.ready)ducks[u]=Duck{};
  }
  for(int t=0;t<buf.getNumSamples();t++){
   Pair dry{main.getSample(0,t),main.getSample(main.getNumChannels()-1,t)},x=dry,ext;
   Pair present=dry;
   if(!IS_EQ){
    delay[write]=dry;int read=write-ahead;if(read<0)read+=int(delay.size());
    x=dry=delay[read];if(++write==int(delay.size()))write=0;
   }
   if(nc)ext={sc.getSample(0,t),sc.getSample(nc-1,t)};
   auto cascade=[&](Pair y,Pair key,int sub){
    Pair input=y;
    for(int j=0;j<cnt;j++){int i=ids[j];y=st[i].tick(y,key,i,sub,input,true,pm==2);}return y;
   };
   if(pm){
    delay[write]=dry;dry=delay[(write+8192-ahead)&8191];write=(write+1)&8191;
   }
   if(pm==1){
    natural.in.push(x);natural.key.push(ext);
    Pair a=natural.in.past(32),b=natural.in.odd(natural.h);
    Pair u=cascade(a,natural.key.past(32),0),w=cascade(b,natural.key.odd(natural.h),1);
    Pair delta=natural.down({u.l-a.l,u.r-a.r},{w.l-b.l,w.r-b.r});
    x={dry.l+delta.l,dry.r+delta.r};
   }else if(pm==2){
    cascade(x,ext,t%2);x=linear->tick(x,st);
   }else x=cascade(x,ext,t%2);
   if(v[Smooth]>.5f||suave.viva)x=suave.tick(x,v[Smooth]>.5f,v[SmoothDepth]*.01,v[SmoothSharp]*.01);
   mix+=smoothing*(wet-mix);volume+=smoothing*(vol-volume);
   for(int c=0;c<2;c++){
    x[c]=volume*(dry[c]+mix*(x[c]-dry[c]));
    if(route==1)x[c]=dry[c];
   }
   Pair before=x;
   for(int u=0;u<2;u++)if(run[u]){
    auto z=ducks[u].tick(x,v[SC0+u*Count+Source]?ext:present,t%8);
    if(route)x=z;
   }
   if(!IS_EQ){
    for(int i=0;i<3;i++){
     const Stage& item=i?ducks[i-1].key:st[int(v[Order])];
     auto* z=accum[i];
     z[0]=std::max(z[0],float(item.audition.peak()));
     z[1]=std::max(z[1],float(x.peak()));
     z[2]=std::max(z[2],float(std::max(item.e[0].gr,item.e[1].gr)));
    }
    if(++frame>=int(rate/240+.5)){
     int h=clockPos.load();
     for(int i=0;i<3;i++)for(int k=0;k<3;k++){trace[i][k][h]=accum[i][k];accum[i][k]=0;}
     clockPos=(h+1)%1200;frame=0;
    }
   }
   for(int c=0;c<2;c++){
    if(v[Delta]&&route!=1)x[c]=dry[c]-x[c];
    if(aud>=0)x[c]=aud==2?before[c]-x[c]:ducks[aud].key.audition[c];
    if(solo>=0)x[c]=st[solo].audition[c];
    if(c<main.getNumChannels())main.setSample(c,t,float(x[c]));
   }
   peak=std::max(peak,x.peak());ring[0][cursor]=float((dry.l+dry.r)*.5);ring[1][cursor]=float((ext.l+ext.r)*.5);
   if(view>=0&&view<2){
    int index=SC0+view*Count;auto key=v[index+Source]?ext:present;
    int pick=int(v[index+Pick]);ring[2][cursor]=float(pick>=3?key[pick-3]:pick==2?(key.l-key.r)*.5:(key.l+key.r)*.5);
   }cursor=(cursor+1)&8191;
  }
  for(int u=0;u<2;u++){
   auto& d=ducks[u];
   reduction[u]=std::max(float(route?d.key.change*d.fade:0),reduction[u].load()*.91f);
   detector[u]=std::max(float(d.key.level),detector[u].load()*.91f);
  }
  head=cursor;out=std::max(float(peak),out.load()*.95f);
  // pico por canal da saida principal, so para o medidor L/R do painel
  for(int c=0;c<2;c++){const int k=std::min(c,main.getNumChannels()-1);if(k>=0)lrPk[c]=std::max(lrPk[c].load(),main.getMagnitude(k,0,main.getNumSamples()));}
  for(int j=0;j<cnt;j++){int i=ids[j];gr[i]=std::max(float(st[i].change),gr[i].load()*(IS_EQ?0.f:.94f));meter[i]=std::max(float(st[i].level),meter[i].load()*.93f);}
 }
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return (latency.load()==4096?6144.:latency.load()==64?128.:0.)/fs.load();}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock&m)override{auto xml=state.copyState().createXml();copyXmlToBinary(*xml,m);}
 void setStateInformation(const void*d,int n)override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName(state.state.getType())){
  // Projeto salvo antes da 2.2 nao traz Voicing (e, antes da 1.6, nem Analog HF): fica com o som dele.
  auto falta=[&](int k){for(auto* f:xml->getChildIterator())if(f->getStringAttribute("id")=="ox"+Str(k))return false;return true;};const bool sem[]={falta(Exact),falta(Voicing)};
  state.replaceState(ValueTree::fromXml(*xml));for(int k=0;k<2;k++)if(sem[k])pars[Exact+k]->setValueNotifyingHost(0);}}
 bool hasEditor()const override{return true;} AudioProcessorEditor* createEditor()override;
};
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Rack;}
#define prism prismLogo
#include "brand.h"
#undef prism
#include "painel.h"
#include "analog.h"
#include "Panel.h"
