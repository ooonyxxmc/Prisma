// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "desvio.h"
#include "Engine.h"
using namespace juce;
using namespace prism;
using Str=String;
const char* stages[]={"FET 76","OPTO 2A","CLEAN"};
double fc(int i){constexpr double defaults[]={55,110,240,500,1200,2500,6200,12000};return i<8?defaults[i]:30*pow(600.,(i-8)/15.);}
struct Rack:AudioProcessor,private AsyncUpdater{
 std::vector<Pair> delay;int write=0;
 std::atomic<int> latency{0};
 void handleAsyncUpdate()override{setLatencySamples(latency.load());}
 int samples(double sr){return int(std::round(sr*.001*val(Ahead)));}
 ~Rack()override{cancelPendingUpdate();}
 AudioProcessorValueTreeState state;
 std::array<RangedAudioParameter*,Total> pars{};
 std::array<std::atomic<float>*,Total> raw{};
 Duck ducks[2];std::atomic<float> reduction[2]{},detector[2]{};std::atomic<int> monitor{-1},page{0};
 Stage st[N];std::atomic<float> gr[N]{},meter[N]{},tempo{120},fs{48000},out{0},top[2]{},held[2]{},topIn[2]{};
 std::atomic<int> listen{-1},head{0};std::atomic<float> ring[3][8192]{};
 // 5 seconds, 240 peak bins per second. Audio thread publishes complete bins.
 std::atomic<float> trace[3][3][1200]{};std::atomic<int> clockPos{0};
 float accum[3][3]{};int frame=0;
 std::atomic<bool> wired{false};
 double mix=1,volume=1,cross=1,memo[2]{};int model=-1,gone=0;bool fresh=true,seed=false;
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
   if(!fet&&!opt)f(Ratio,"Ratio",1,40,3,.1,":1",4);
   // FET: 0,8 ms de fabrica (era 0,25). Com 6 dB de reducao media o ataque do bumbo passa de -2,4 a 0,0 dB; so instancia nova.
   f(Atk,"Attack",fet?.02:.1,fet?.8:200,fet?.8:opt?10:15,fet?.001:.1," ms",fet?.2:12);
   f(Rel,"Release",fet?50:5,fet?1100:3000,opt?60:125,1," ms",180);
   f(Knee,"Knee",0,30,opt?12:fet?2:24,.1," dB");
   f(prism::Range,"Range",IS_EQ?-24:0,IS_EQ?24:60,IS_EQ?0:60,.1," dB");
   f(Hold,"Hold",0,500,0,1," ms");
   menu(Source,"Source","Internal|External");if(IS_EQ)menu(Free,"SC filter","Band|Free");
   if(IS_EQ){f(Low,"SC low cut",20,20000,70,1," Hz",632);f(High,"SC high cut",20,20000,16000,1," Hz",632);}
   f(Trim,"SC trim",-24,24,0,.1," dB");menu(Pick,"Trigger","Stereo|Mid|Side|Left|Right");
   f(Link,"Stereo link",0,100,100,1,"%");menu(Mode,"Detector","Peak|RMS",opt);
   if(!IS_EQ)menu(prism::Grid,"Release sync","Manual|1/2|1/2 T|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32|1/32 T|1/64|1/64 T");
   if(!IS_EQ)f(prism::Colour,"Colour",0,100,0,1,"%"); // era 32 no FET e 40 no Opto; projetos antigos guardam o valor deles
   if(!IS_EQ){menu(Makeup,"Auto makeup","Manual|Auto");if(i==2)menu(Action,"Action","Compress|Expand|Upward|Gate");}
   f(Parallel,"Blend",0,100,100,1,"%");menu(AutoR,"Adaptive","Fixed|Auto",!IS_EQ&&i==2);
  }
  base=0;prefix="";f(Wet,IS_EQ?"Mix":"Dry/Wet",0,100,100,1,"%");f(Output,"Output",-24,12,0,.1," dB");
  if(!IS_EQ){menu(Clock,"Tempo","Host|Manual");f(Manual,"BPM",30,300,120,.1," BPM");}
  if(!IS_EQ)menu(Order,"Model","FET 76|Opto 2A|Clean",2);
  if(!IS_EQ)f(Ahead,"Lookahead",0,10,0,.1," ms");
  menu(Delta,"Monitor","Normal|Delta");
  if(IS_EQ)return l;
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
   f(Thresh,"Threshold",-72,0,-26,.1," dB");f(prism::Range,"Range",0,24,24,.1," dB");
   f(Ratio,"Ratio",1,40,5,.1,":1",4);f(Knee,"Knee",0,24,4,.1," dB");
   f(Atk,"Attack",.1,200,.5,.1," ms",8);f(Hold,"Hold",0,500,12,1," ms");
   f(Rel,"Release",5,3000,100,1," ms",150);
   menu(prism::Grid,"Sync","Manual|1/2|1/2 T|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32|1/32 T|1/64|1/64 T",9);
  }
  base=Ext;prefix="";f(0,"Output extra",0,12,0,.1," dB");
  const char* who[]={"FET 76","Opto 2A","Clean","SC 1","SC 2"};for(int i=0;i<5;i++)menu(1+i,Str(who[i])+" Sync 1/128","Off|On");
  menu(6,"Voicing","Legacy|2.2",1);
  return l;
 }
 Rack():AudioProcessor(BusesProperties().withInput("Main",AudioChannelSet::stereo(),true).withInput("Sidechain",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"PrismaState",layout()){
  for(int i=0;i<Total;i++){auto key="ox"+Str(i);if((pars[i]=state.getParameter(key)))raw[i]=state.getRawParameterValue(key);}
 }
 float val(int i)const{return raw[i]?raw[i]->load():0;}
 // 1/64 com o dobro da velocidade: 1/128. Nos outros tempos o parametro nao age.
 static bool fine(const float*v,int base){return !IS_EQ&&v[base+prism::Grid]>=11&&v[fineOf(base)]>0;}
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);for(int c=0;c<2;c++)top[c]=held[c]=0;for(auto&d:ducks)d=Duck{};frame=0;clockPos=0;fs=sr;fresh=true;model=-1;cross=1;seed=false;memo[0]=memo[1]=0;write=0;delay.assign(int(sr*.011)+4,Pair{});latency=samples(sr);setLatencySamples(latency.load());for(auto&s:st)s=Stage{};}
 void releaseResources()override{}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{
  auto x=b.getMainInputChannelSet();return (x==AudioChannelSet::stereo()||x==AudioChannelSet::mono())&&x==b.getMainOutputChannelSet()&&b.getChannelSet(true,1).size()<=2;
 }
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>& buf,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,buf);prisma::Desvio::Passagem passa_(desvio,buf,getLatencySamples());
  ScopedNoDenormals lock;
  auto main=getBusBuffer(buf,true,0),sc=getBusBuffer(buf,true,1);int nc=sc.getNumChannels();wired=nc>0;
  // pico da entrada principal, antes do processamento: so para o medidor IN do painel
  for(int c=0;c<2;c++){const int k=std::min(c,main.getNumChannels()-1);if(k>=0)topIn[c]=std::max(topIn[c].load(),main.getMagnitude(k,0,main.getNumSamples()));}
  Values v{};for(int i=0;i<Total;i++){
   v[i]=val(i);
   if(IS_EQ&&i<Wet&&i%Count==On&&!v[i]&&st[i/Count].enabled<=.0001&&listen.load()!=i/Count)i+=Count-1;
  }
  double bpm=IS_EQ?120:v[Manual];if(!v[Clock])if(auto*h=getPlayHead())if(auto pos=h->getPosition())if(auto t=pos->getBpm())bpm=*t;
  tempo=std::clamp(bpm,1.,999.);int solo=listen.load();
  constexpr int orders[][3]={{0,1,2},{1,0,2},{2,0,1},{2,1,0},{0,2,1},{1,2,0}};
  // Comp: trocar de modelo herda o envelope e cruza os dois modelos em 20 ms; uma troca nova espera a anterior terminar.
  if(!IS_EQ){const int m=int(v[Order]);if(model<0)model=m;if(m!=model&&cross>=1){gone=model;model=m;cross=0;seed=true;}}
  int ids[N],cnt=0;double rate=fs.load(),smoothing=1-std::exp((IS_EQ?-2200.:-250.)/rate);
  for(int j=0;j<N;j++){
   int i=j;
   if((v[RouteSC]!=1&&(IS_EQ||i==model||(i==gone&&cross<1))&&(v[i*Count+On]||st[i].enabled>.0001))||solo==i){
    st[i].nova=!IS_EQ&&v[Voicing]>.5f;st[i].setup(&v[i*Count],i,rate,tempo*(fine(v.data(),i*Count)?2:1));if(!IS_EQ&&seed&&i==model&&st[gone].ready)for(int j=0;j<2;j++){
     // O OPTO entrega .55*gr+.45*tail; os outros, gr. O modelo novo parte da reducao que o antigo entregava, nos dois termos.
     // A memoria lenta do OPTO vem da que foi acompanhada enquanto ele estava fora; gr completa a reducao entregue.
     Env x=st[gone].e[j];const double out=delivered(x,st[gone].p,gone);x.gr=out;
     if(i==1&&!st[1].p[prism::Grid]){x.tail=memo[j];x.nova=st[i].nova;x.gr=std::max(0.,(out-(1-optoRapido(x.nova))*memo[j])/optoRapido(x.nova));}
     if(gone==1)memo[j]=st[gone].e[j].tail;st[i].e[j]=x;}ids[cnt++]=i;
   }else {gr[i]=meter[i]=0;if(st[i].ready)st[i]=Stage{};}
  }
  seed=false;const double crossStep=1/(.02*rate);
  // Fora do OPTO, acompanha a memoria lenta que ele teria: duas contas por amostra, sem efeito no som.
  const bool track=!IS_EQ&&model!=1;const double tUp=1-std::exp(-1000/(rate*(v[Voicing]>.5f?25:95))),tDown=track?tailFall(&v[Count],rate,tempo,v[Voicing]>.5f):0;
  double vol=amp(v[Output]+(IS_EQ?0:v[Ext])),wet=v[Wet]*.01,peak=0,side[2]{};
  if(fresh){mix=wet;volume=vol;fresh=false;}
  int ahead=samples(rate);
  if(ahead!=latency){latency=ahead;triggerAsyncUpdate();}
  int view=page.load()-1;int cursor=head.load(),route=int(v[RouteSC]),aud=monitor.load();
  bool run[2]{};
  for(int u=0;u<2;u++){
   int base=SC0+u*Count;
   run[u]=(route&&(v[base+On]||ducks[u].fade>.0001))||aud==u;
   if(run[u])ducks[u].setup(&v[base],rate,tempo*(fine(v.data(),base)?2:1));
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
   if(!IS_EQ&&cross<1){const Pair a=st[gone].tick(x,ext,gone,t%8,present,ahead>0),b=st[model].tick(x,ext,model,t%8,present,ahead>0);const double w=.5-.5*std::cos(3.14159265359*cross);x={a.l+w*(b.l-a.l),a.r+w*(b.r-a.r)};cross=std::min(1.,cross+crossStep);}
   else for(int j=0;j<cnt;j++){int i=ids[j];if(!IS_EQ&&i!=model)continue;x=st[i].tick(x,ext,i,t%(IS_EQ?2:8),present,IS_EQ||ahead>0);}
   if(track)for(int j=0;j<2;j++){const double g=delivered(st[model].e[j],st[model].p,model);memo[j]+=(g>memo[j]?tUp:tDown)*(g-memo[j]);}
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
     const Stage& item=i?ducks[i-1].key:st[model];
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
   for(int c=0;c<2;c++)side[c]=std::max(side[c],std::abs(x[c]));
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
  for(int c=0;c<2;c++){top[c]=std::max(float(side[c]),top[c].load());held[c]=std::max(float(side[c]),held[c].load());}
  head=cursor;out=std::max(float(peak),out.load()*.95f);
  for(int j=0;j<cnt;j++){int i=ids[j];gr[i]=std::max(float(st[i].change),gr[i].load()*(IS_EQ?0.f:.94f));meter[i]=std::max(float(st[i].level),meter[i].load()*.93f);}
 }
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock&m)override{auto xml=state.copyState().createXml();copyXmlToBinary(*xml,m);}
 void setStateInformation(const void*d,int n)override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName(state.state.getType())){
  // Projeto de antes da 2.2 nao traz Voicing: fica com o som dele.
  const Str id="ox"+Str(int(Voicing));bool tem=false;for(auto* f:xml->getChildIterator())tem=tem||f->getStringAttribute("id")==id;
  state.replaceState(ValueTree::fromXml(*xml));if(!tem)pars[Voicing]->setValueNotifyingHost(0);}}
 bool hasEditor()const override{return true;} AudioProcessorEditor* createEditor()override;
};
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Rack;}
#define prism prismLogo
#include "brand.h"
#undef prism
#include "painel.h"
#include "analog.h"
#include "Panel.h"
