// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "desvio.h"
#include "Inton.h"
using namespace juce;
using namespace it;
using Str=String;
const char* nn[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
Str named(int k){return k<0?"--":Str(nn[k%12])+Str(k/12-1);}
constexpr int limits[][2]={{63,1170},{63,350},{100,370},{130,440},{130,700},{220,900},{240,1170},{80,900}};
struct Processor:AudioProcessor,private Timer{
 std::atomic<int> arm{-1},cc[128]{},pendingCC[Count]{};
 ~Processor()override{stopTimer();}
 void timerCallback()override{for(int i=0;i<Count;i++){int x=pendingCC[i].exchange(0);if(x)param[i]->setValueNotifyingHost((x-1)/127.f);}}
 AudioProcessorValueTreeState state;
 std::array<RangedAudioParameter*,Count> param{};
 std::array<std::atomic<float>*,Count> raw{};
 std::atomic<int> pressed{-1},active{-1},heard{-1},wanted{-1},write{0},learned{0};
 std::atomic<float> hz{0},shift{0},input{0},output{0},bpm{0},history[3][600]{};
 Engine engine;
 int notes[128]{},serial=0,midiKey=-1,bins=0;
 static AudioProcessorValueTreeState::ParameterLayout layout(){
  AudioProcessorValueTreeState::ParameterLayout l;
  auto menu=[&](int i,Str name,Str options,int def=0){
   l.add(std::make_unique<AudioParameterChoice>(ParameterID{"it"+Str(i),1},name,StringArray::fromTokens(options,"|",""),def));};
  auto f=[&](int i,Str label,float a,float b,float d,float inc,Str unit="",float mid=0){
   NormalisableRange<float> rng(a,b,inc);
   if(mid>a&&mid<b&&mid)rng.setSkewForCentre(mid);
   l.add(std::make_unique<AudioParameterFloat>(ParameterID{"it"+Str(i),1},label,rng,d,AudioParameterFloatAttributes().withStringFromValueFunction([=](float val,int){return Str(val,inc>=1?0:inc>=.1f?1:2)+unit;})));};
  menu(Style,"Mode","Correct Pitch|Hard Tune");
  menu(Key,"Key","C|C#|D|D#|E|F|F#|G|G#|A|A#|B");
  StringArray list;for(auto&x:scales)list.add(x.name);menu(Map,"Scale",list.joinIntoString("|"));
  menu(Voice,"Range","Wide|Bass|Baritone|Tenor|Alto|Mezzo|Soprano|All|Custom",7); // 2.1: instancia nova abre em All
  f(Low,"Min Hz",55,1200,63,1," Hz",250);f(High,"Max Hz",55,1200,1170,1," Hz",350);
  for(int j=0;j<2;j++){
   int k=j?SpeedFX:Speed;Str pre=j?"FX ":"Correct ";
   f(k,pre+"Speed",.1,800,j?.1:5,.1," ms",24); // 2.1: instancia nova abre em 5 / 40 ms (antes 15 / 120), mais perto da nota nas vozes reais
   f(k+1,pre+"Note Transition",.1,800,j?.1:40,.1," ms",85);
   f(k+2,pre+"Correction",0,100,100,.1,"%");
   f(k+3,pre+"Tolerance",0,40,j?0:12,1," ct");
   f(k+4,pre+"Tolerance time",0,300,j?0:38,1," ms",45);
   menu(k+5,pre+"Vibrato","Off|On",j?0:1);
   f(k+6,pre+"Vibrato depth",0,200,100,1,"%");
   menu(k+7,pre+"Formant","Off|On",1);
  }
  f(Ref,"A4",415.3f,466.16f,440,.01," Hz");f(Level,"Output",-24,12,0,.1," dB");
  menu(Enable,"Correction switch","Off|On",1);menu(Link,"Link timing","Off|On");
  menu(Group,"Group octaves","Single|All",1);menu(Listen,"Reference tone","Off|On");f(ToneVol,"Tone gain",-48,-6,-24,1," dB");
  menu(Target,"Target pitch","Off|On");menu(Learn,"MIDI Learn","Off|On");f(KeyOct,"Keyboard octave",1,5,3,1);
  for(int i=0;i<140;i++)menu(Keys+i,i<12?"Group "+Str(nn[i]):"Note "+named(i-12),"Scale|Allow|Block|Up|Down|Bypass");
  menu(Fine,"Formant fino","Off|On",1); // 2.1: Formant e Fino ligados e sem botao; projeto antigo mantem o que gravou
  // 1.5.0: Sync por banco, no fim (projetos antigos ficam em Off = ms livre).
  menu(SpeedSync,"Correct Speed sync",syncNames);menu(SlideSync,"Correct Note Transition sync",syncNames);
  menu(SpeedSyncFX,"FX Speed sync",syncNames);menu(SlideSyncFX,"FX Note Transition sync",syncNames);
  return l;
 }
 Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"Inton",layout()){
  for(int i=0;i<Count;i++){auto k="it"+Str(i);param[i]=state.getParameter(k);raw[i]=state.getRawParameterValue(k);}startTimerHz(50);
 }
 Settings snapshot()const{
  Settings p;for(int i=0;i<Count;i++)p.v[i]=raw[i]->load();
  int v=p.v[Voice];if(v<8){p.v[Low]=limits[v][0];p.v[High]=limits[v][1];}
  if(p.v[High]<p.v[Low])std::swap(p.v[High],p.v[Low]);
  return p;
 }
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);engine.init(sr);setLatencySamples(engine.shift.delay);bins=serial=0;midiKey=-1;std::fill_n(notes,128,0);write=0;for(auto& h:history)for(auto&x:h)x=-1;}
 void releaseResources()override{}
 bool isBusesLayoutSupported(const BusesLayout&b)const override{auto ch=b.getMainInputChannelSet();return (ch==AudioChannelSet::mono()||ch==AudioChannelSet::stereo())&&ch==b.getMainOutputChannelSet();}
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>&a,MidiBuffer&midi)override{prisma::ui::Atividade::Escuta escuta_(atividade,a);prisma::Desvio::Passagem passa_(desvio,a,getLatencySamples());
  ScopedNoDenormals guard;Settings p=snapshot();
  if(auto*h=getPlayHead())if(auto pos=h->getPosition())if(auto b=pos->getBpm()){p.tempo(*b);bpm=float(*b);}
  auto event=midi.cbegin();int channels=a.getNumChannels();float *x=a.getWritePointer(0),*y=channels==2?a.getWritePointer(1):nullptr;
  float in=0,out=0;int click=pressed.load();
  for(int i=0;i<a.getNumSamples();i++){
   while(event!=midi.cend()&&(*event).samplePosition<=i){
    auto e=*event;++event;
    if(e.numBytes<3)continue;
    int op=e.data[0]&240,k=e.data[1]&127;
    if(op==176&&k<120){
     int id=arm.exchange(-1);if(id>=0){for(auto&z:cc)if(z==id+1)z=0;cc[k]=id+1;}
     int j=cc[k]-1;if(j>=0)pendingCC[j]=1+(e.data[2]&127);
    }else if(op==144&&e.data[2]){
     notes[k]=++serial;midiKey=k;
     if(p.v[Learn])learned.fetch_or(1<<(k%12));
    }else if(op==128||op==144){
     notes[k]=0;midiKey=-1;
     for(int j=0;j<128;j++)if(notes[j]&&(midiKey<0||notes[j]>notes[midiKey]))midiKey=j;
    }else if(op==176&&(k==120||k==123)){midiKey=-1;std::fill_n(notes,128,0);}
   }
   int key=click>=0?click:midiKey;
   double l=x[i],r=y?y[i]:l;
   in=std::max(in,float(std::max(fabs(l),fabs(r))));
   engine.process(l,r,p,p.v[Target]?key:-1,p.v[Listen]?key:-1);
   x[i]=float(l);if(y)y[i]=float(r);
   out=std::max(out,float(std::max(fabs(l),fabs(r))));
   if(++bins>=int(engine.sr/120)){
    bins=0;int j=write.load();
    bool valid=engine.frequency>0;
    history[0][j]=valid?engine.note:-1;
    history[1][j]=valid?engine.note+12*log2(engine.ratio):-1;
    history[2][j]=valid&&engine.target>=0?engine.goal:-1;
    write=(j+1)%600;
   }
  }
  midi.clear();active=click>=0?click:midiKey;heard=engine.frequency>0?int(round(engine.note)):-1;wanted=engine.target;
  shift=1200*log2(engine.ratio);hz=engine.frequency;input=std::max(in,input.load()*.96f);output=std::max(out,output.load()*.96f);
 }
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return .03;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock&m)override{auto xml=state.copyState().createXml();for(int i=0;i<120;i++)if(cc[i])xml->setAttribute("cc"+Str(i),cc[i].load());copyXmlToBinary(*xml,m);}
 // Estado gravado antes de um parametro existir (ou antes do padrao mudar): vale o padrao antigo, nao o novo.
 static void antigo(XmlElement& xml){const std::pair<int,double> eram[]={{Voice,0},{Fine,0},{Speed,15},{Slide,120}};for(auto [i,x]:eram){const Str id="it"+Str(i);if(!xml.getChildByAttribute("id",id)){auto* c=xml.createNewChildElement("PARAM");c->setAttribute("id",id);c->setAttribute("value",x);}}}
 void setStateInformation(const void*d,int n)override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName(state.state.getType())){for(int i=0;i<120;i++)cc[i]=jlimit(0,int(Count),xml->getIntAttribute("cc"+Str(i),0));antigo(*xml);state.replaceState(ValueTree::fromXml(*xml));}}
 bool hasEditor()const override{return true;} AudioProcessorEditor* createEditor()override;
};
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
#include "brand.h"
#include "painel.h"
#include "Editor.h"
