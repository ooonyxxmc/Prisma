#define TAPE 0
#define DELAY 1
// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "brand.h"
#include "painel.h"
#include "desvio.h"
#include "State.h"
#include "texto.h"
using namespace juce;
using namespace ox;
using R=Rectangle<int>;
#if TAPE
constexpr auto title="TAPE";
constexpr int order[]={Drive,Amount,Glue,Release,Guard,Harm,Body,Shine,Air,In,Mix,Out};
constexpr const char* keys[]={"Drive","Tape","Glue","Recovery","Protect","Harmonics","Body","Presence","Air","Input","Mix","Output"};
constexpr const char* names[]={"Voz limpa","Voz quente","808","Bateria","Mix bus","Master leve"};
constexpr int cols=6,rows=2;
#elif DELAY
constexpr auto title="DELAY";
constexpr int order[]={Mid,Low,High,Drive,Comp,Mix,Out};
constexpr const char* keys[]={"Feedback","Low cut","High cut","Drive","Duck","Dry/Wet","Output"};
constexpr int cols=7,rows=1;
#else
constexpr auto title="REVERB";
constexpr int order[]={Amount,Low,Mid,High,Comp,Duck,Width,In,Drive,Phaser,Rate,Mix,Out};
constexpr const char* keys[]={"Amount","Low","Mid","High","Comp","Duck","Width","Input","Dist","Phaser","Rate","Mix","Output"};
constexpr int cols=7,rows=2;
#endif
#if !TAPE
constexpr const char* names[]={"Principal","Ad-libs","Melisma","Backings","Rap Room","Atmosfera"};
#endif
constexpr int num=sizeof(order)/sizeof(int),H=353+rows*134;
String fmt(int i,float f){
 int a=int(f);if(i==Type)return modes[a];if(i==Size)return scales[a];
#if TAPE
 if(i==Kind)return kinds[a];if(i==Release)return String(a)+" ms";
#else
 if(i==Voicing)return a?"2.2":"Legacy";
 if(i==Pre)return divisions[a];
#if DELAY
 if(i==Decay||i==Life)return divisions[a];
 if(i==Sync)return a?"BPM":"MS";if(i==Link)return a?"On":"Off";
 if(i==Offset)return String(f,1)+" ms";if(i==ox::Time||i==Amount||i==Release)return String(a)+" ms";
 if(i==Low||i==High)return String(a)+" Hz";
#else
 if(i==Decay)return tails[a];
 if(i>=Low&&i<=High)return String(f*.24f,1)+" dB";
#endif
 if(i==Manual)return String(f,1);
 if(i==Rate)return String(f,2)+" Hz";
#endif
 return String(f,spec[i].step<1?1:0)+((i==In||i==Out
#if TAPE
 ||i==Body||i==Drive
#endif
 )?" dB":"%");
}
struct OxProcessor : AudioProcessor {
 int larguraJanela=0;Engine engine; AudioParameterFloat* par[Count]; std::atomic<float> tempo{0},inPeak{0},outPeak{0};
 static void peakOf(AudioBuffer<float>& b,std::atomic<float>& a){const float m=b.getMagnitude(0,b.getNumSamples());if(m>a.load(std::memory_order_relaxed))a.store(m,std::memory_order_relaxed);}
 OxProcessor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
 for(int i=0;i<Count;i++){auto s=spec[i];
 auto show=[i](float f,int){return fmt(i,f);};
 addParameter(par[i]=new AudioParameterFloat(ParameterID("onyx"+String(i),1),s.name,NormalisableRange<float>(s.lo,s.hi,s.step),s.def,AudioParameterFloatAttributes().withStringFromValueFunction(show).withValueFromStringFunction(prisma::textoParaValor(s.lo,s.hi,s.step,show))));
 }}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;} bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return TAPE?.1:DELAY?120:17;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;} int getCurrentProgram()override{return 0;} void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));} void changeProgramName(int,const String&)override{}
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);engine.init(float(sr));if(TAPE)setLatencySamples(24);tempo=0;}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);},true);}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);prisma::Desvio::Passagem passa_(desvio,b,getLatencySamples());
 ScopedNoDenormals guard;float t=0;if(auto* h=getPlayHead())if(auto pos=h->getPosition())if(auto bpm=pos->getBpm())if(*bpm>0&&std::isfinite(*bpm))t=float(*bpm);
 tempo.store(t);float v[Count];for(int i=0;i<Count;i++)v[i]=par[i]->get();
 #if !TAPE
 if(t<=0)t=v[Manual];
 #endif
 // Medidores: so leitura do buffer antes e depois do motor (o audio nao muda).
 if(b.getNumChannels()){peakOf(b,inPeak);engine.process(b.getWritePointer(0),b.getNumChannels()>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v,t>0?t:120.f);peakOf(b,outPeak);}
 }
 void getStateInformation(MemoryBlock& b)override{onyxstate::save(b,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 void setStateInformation(const void* d,int n)override{onyxstate::load(d,n,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 bool hasEditor()const override{return true;} AudioProcessorEditor* createEditor() override;
};
struct Panel:AudioProcessorEditor,private Timer{
 OxProcessor& fx;int drag=-1,edit=-1;float start=0;TextEditor field;
 // v10.2: paleta do tema (mint = acento Violeta, gold = Lavanda; onlit = texto sobre tecla acesa)
 Colour bg=prisma::tema::vazio,panel=prisma::tema::chassi,ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco,dark=prisma::tema::vazio,onlit=prisma::tema::texto;
 float val(int i)const{return fx.par[i]->get();}
 Panel(OxProcessor& p):AudioProcessorEditor(p),fx(p){setSize(960,H);startTimerHz(16);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(9,"0123456789.,-/ mstMST");field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};}
 ~Panel()override{finish(false);}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
 if(!isShowing())return;
#endif
 inDb=std::max(prisma::ui::toDb(fx.inPeak.exchange(0)),inDb-1.5f);outDb=std::max(prisma::ui::toDb(fx.outPeak.exchange(0)),outDb-1.5f);if(ritmo.pede(prisma::ui::estado(*this,{inDb,outDb}),fx.atividade.recente()))repaint();}
 void put(int id,float x){auto*q=fx.par[id];q->beginChangeGesture();q->setValueNotifyingHost(q->convertTo0to1(jlimit(spec[id].lo,spec[id].hi,x)));q->endChangeGesture();}
 void change(int i,float x){
#if DELAY
 if(i==Mid)put(Life,0);
 if((i==Low||i==High)&&val(Link)>0){int j=i==Low?High:Low;float ratio=x/val(i);ratio=jlimit(std::max(spec[i].lo/val(i),spec[j].lo/val(j)),std::min(spec[i].hi/val(i),spec[j].hi/val(j)),ratio);x=val(i)*ratio;put(j,val(j)*ratio);}
#endif
 put(i,x);}
 void preset(int n){
 float v[Count];for(int i=0;i<Count;i++)v[i]=legacy(i);v[Voicing]=1;
#if TAPE
 const int a[][10]={{0,1,2,5,35,18,80,26,0,85},{0,0,0,7,43,27,83,45,9,78},{1,1,2,10,52,18,42,62,0,83},{1,2,1,7,36,30,62,32,3,78},{2,1,2,4,24,18,83,16,3,85},{2,2,0,3,17,11,88,14,0,85}};
 int ids[]={Type,Size,Kind,Drive,Amount,Glue,Guard,Harm,Air,Mix};for(int j=0;j<10;j++)v[ids[j]]=a[n][j];
 v[Release]=n==2?185:n==3?80:n>=4?220:130;v[Body]=n>=4?0:.5;
#elif DELAY
 const int a[][8]={{1,2,6,8,14,44,15,16},{5,1,5,6,14,28,0,32},{0,2,4,6,10,48,0,13},{2,0,6,7,12,26,25,23},{3,2,4,4,8,25,12,15},{5,0,8,10,16,24,0,36},{1,2,6,6,0,20,10,14},{0,1,6,6,12,30,0,14},{2,0,8,7,12,35,8,15},{0,0,6,6,0,0,0,8},{0,2,4,4,8,50,0,5}};
 int ids[]={Type,Size,Pre,Decay,Life,Comp,Drive,Mix};for(int j=0;j<8;j++)v[ids[j]]=a[n][j];
 if(val(Mix)>=100.f)v[Mix]=100.f;
 if(n==4){v[Sync]=0;v[ox::Time]=93;v[High]=4600;}
 if(n==6){v[Sync]=0;v[ox::Time]=110;v[Mid]=12;v[High]=5000;}
 if(n==9){v[Sync]=0;v[ox::Time]=12;v[Amount]=22;v[Mid]=0;}
 if(n==10)v[High]=6000;
#else
 const int a[][8]={{3,1,4,9,14,40,108,0},{4,2,6,11,32,35,148,23},{2,1,5,7,16,48,116,4},{0,2,3,9,24,23,140,12},{1,0,2,5,12,36,92,0},{4,2,7,12,38,29,150,28},{1,0,0,5,12,0,100,0},{2,1,3,7,14,0,110,0},{3,0,2,6,18,0,100,0},{5,0,0,3,6,0,100,0},{1,1,1,4,5,20,105,0},{0,1,2,7,6,25,110,0}};
 int ids[]={Type,Size,Pre,Decay,Mix,Duck,Width,Phaser};for(int j=0;j<8;j++)v[ids[j]]=a[n][j];
 if(n==1||n==5){v[Depth]=50;v[Diffuse]=94;v[High]=-10;}if(n==4){v[Early]=64;v[Comp]=28;}if(n==3)v[Damping]=60;
#endif
 for(int i=0;i<Count;i++)if(i!=In&&i!=Out
#if !TAPE
 &&i!=Manual
#endif
 )put(i,v[i]);}
 // v15: dicas, presets por finalidade, A/B e medidores de entrada e saida.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold inHold,outHold;float inDb=-120,outDb=-120;
 struct Entry{int group;const char* name;const char* note;int code;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Principal","Tape no centro em 1/8",0},{0,"Ad-libs","Cloud em ping pong",1},{0,"Melisma","Clean curto em 1/16",2},
  {0,"Backings","Even estéreo com drive",3},{0,"Rap Room","slap Odd de 93 ms",4},{0,"Atmosfera","Cloud estéreo em 1/4",5},
  {1,"Slapback","Tape de 110 ms, uma repetição curta",6},{1,"Ping pong 1/8","Clean alternando os lados",7},{1,"Eco estéreo","Even 1/4 e 1/4T",8},
  {2,"Haas sutil","12 e 22 ms sem repetição, abre o estéreo",9},{2,"Ambiência no tempo","1/16 no centro, 5% com duck",10},
 };return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(String::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,String::fromUTF8(l[k].name)+String::fromUTF8("  —  ")+String::fromUTF8(l[k].note),true,presets.current==String::fromUTF8(l[k].name));m.addSubMenu(String::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,String::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,String::fromUTF8("Padrão de fábrica"));if(val(Voicing)<.5f)m.addItem(9003,String::fromUTF8("Projeto antigo: usar o som 2.2"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=Component::SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001)presets.revert(fx);
  else if(r==9003){presets.undo=prisma::ui::snapshot(fx);put(Voicing,1);}
  else if(r==9002)presets.pick(fx,nullptr);
  else{presets.undo=prisma::ui::snapshot(fx);const auto& e=entries()[size_t(r-1)];preset(e.code);presets.current=String::fromUTF8(e.name);}
  repaint();}
 String explain(int id){
  auto u=[](const char*t){return String::fromUTF8(t);};String t;
  switch(id){
   case Type:t=u("Voice\nClean, Tape, Even, Odd, Radio ou Cloud: a cor das repetições.");break;case Size:t=u("Routing\nStereo (lados independentes), Ping Pong ou Center.");break;
   case Pre:t=u("Left Time\nDivisão do compasso (modo BPM).");break;case Decay:t=u("Right Time\nDivisão do compasso (modo BPM).");break;
   case ox::Time:t=u("Left Time\nEm ms (modo MS). Clique no número para digitar.");break;case Amount:t=u("Right Time\nEm ms (modo MS). Clique no número para digitar.");break;
   case Life:t=u("Decay\nTempo até as repetições caírem 60 dB. Manual: o feedback em % manda.");break;
   case Mid:t=u("Feedback\nQuanto cada repetição volta. Com Decay no tempo, ele é calculado sozinho.");break;
   case Low:t=u("Low cut\nTira grave das repetições.");break;case High:t=u("High cut\nTira agudo das repetições: mais escuro, mais fita.");break;
   case Comp:t=u("Duck\nAbaixa o eco enquanto a voz canta e solta nas pausas.");break;case Sync:t=u("MS / BPM\nTempos livres em ms ou divisões do compasso.");break;
   case Link:t=u("Link\nLow cut e High cut andam juntos, mantendo a proporção.");break;
   case In:t=u("Input\nGanho antes do efeito.");break;case Out:t=u("Output\nGanho final, depois do efeito.");break;
   case Mix:t=u("Mix\nProporção entre o sinal original e o efeito.");break;case Manual:t=u("Manual BPM\nUsado quando o host não envia tempo.");break;
   case Voicing:t=u("Voicing\n2.2: com High cut no máximo, o eco não perde agudo. Legacy é o som dos projetos salvos antes da 2.2.");break;
   case Drive:t=u("Drive\nSaturação no caminho do efeito.");break;
   default:t=String(spec[id].name)+"\n";}
  return t;}
 String hintAt(Point<int> q){
  auto u=[](const char*t){return String::fromUTF8(t);};
  if(presetBox().contains(q))return u("Presets\nPontos de partida por finalidade: produção (os seis de voz), mixagem e masterização. \"Desfazer preset\" volta ao som anterior.");
  for(int k=0;k<2;k++)if(abBox(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(meterBox().contains(q))return u("Medidores\nPico de entrada (IN) e de saída (OUT) em dBFS, com retenção de 1,5 s. Vermelho: acima de -0,5 dB.");
  for(int j=0;j<9;j++)if(choice(j).contains(q))return explain(index(j))+u("\nClique: escolhe ")+fmt(index(j),pick(j))+".";
#if !TAPE
  if(bpmBox().contains(q))return u("Tempo\nBPM do host. Sem host, clique no número para digitar o BPM manual.")
#if DELAY
   +u(" MS / BPM: tempos livres em ms ou divisões do compasso.")
#endif
   ;
  for(int i=0;i<cells();i++)if(cell(i).contains(q))return explain(param(i))+u("\nClique no número: digita (ou escreva 1/8, 1/8T)  ·  - e +: um passo  ·  centro: lista");
  if(linkBox().contains(q))return explain(Link)+"\n"+prisma::ui::usage(false);
#endif
  for(int k=0;k<num;k++)if(knob(k).contains(q))return explain(order[k])+"\n"+prisma::ui::usage();
  return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 #include "PainelEco.h"
};
AudioProcessorEditor* OxProcessor::createEditor(){return new prisma::ui::Janela(*this,new Panel(*this),larguraJanela);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
