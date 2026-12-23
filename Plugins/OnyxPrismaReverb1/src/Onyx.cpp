#define TAPE 0
#define DELAY 0
// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "brand.h"
#include "painel.h"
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
constexpr const char* keys[]={"Feedback","Low cut","High cut","Drive","Duck","Mix","Output"};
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
 if(i==Pre)return divisions[a];
#if DELAY
 if(i==Decay||i==Life)return divisions[a];
 if(i==Sync)return a?"BPM":"MS";if(i==Link)return a?"On":"Off";
 if(i==ox::Time||i==Amount||i==Release||i==Offset)return String(a)+" ms";
 if(i==Low||i==High)return String(a)+" Hz";
#else
 if(i==Decay)return tails[a];
 if(i>=Low&&i<=High)return String(f*.24f,1)+" dB";
#endif
 if(i==Return||i==Clean||i==Dense)return a?"On":"Off";if(i==LowHz)return a?"300 Hz":"60 Hz";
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
 Engine engine; AudioParameterFloat* par[Count]; std::atomic<float> tempo{0},inPeak{0},outPeak{0};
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
 void prepareToPlay(double sr,int)override{engine.init(float(sr));if(TAPE)setLatencySamples(24);tempo=0;}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);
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
 Panel(OxProcessor& p):AudioProcessorEditor(p),fx(p){setSize(960,H);startTimerHz(16);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(9,"0123456789.,-");field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};}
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
 void finish(bool accept){int i=edit;if(i<0)return;edit=-1;auto s=field.getText().replaceCharacter(',','.');field.setVisible(false);if(accept&&s.containsAnyOf("0123456789")){float x=s.getFloatValue();
#if !TAPE && !DELAY
 if(i>=Low&&i<=High)x/=.24f;
#endif
 change(i,x);}}
 void number(int i,R r){edit=i;field.setBounds(r);float x=val(i);
#if !TAPE && !DELAY
 if(i>=Low&&i<=High)x*=.24f;
#endif
 field.setText(String(x,spec[i].step<.1f?2:1));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 void preset(int n){
 float v[Count];for(int i=0;i<Count;i++)v[i]=spec[i].def;
#if TAPE
 const int a[][10]={{0,1,2,5,35,18,80,26,0,85},{0,0,0,7,43,27,83,45,9,78},{1,1,2,10,52,18,42,62,0,83},{1,2,1,7,36,30,62,32,3,78},{2,1,2,4,24,18,83,16,3,85},{2,2,0,3,17,11,88,14,0,85}};
 int ids[]={Type,Size,Kind,Drive,Amount,Glue,Guard,Harm,Air,Mix};for(int j=0;j<10;j++)v[ids[j]]=a[n][j];
 v[Release]=n==2?185:n==3?80:n>=4?220:130;v[Body]=n>=4?0:.5;
#elif DELAY
 const int a[][8]={{1,2,6,8,14,44,15,16},{5,1,5,6,14,28,0,32},{0,2,4,6,10,48,0,13},{2,0,6,7,12,26,25,23},{3,2,4,4,8,25,12,15},{5,0,8,10,16,24,0,36},{1,2,6,6,0,20,10,14},{0,1,6,6,12,30,0,14},{2,0,8,7,12,35,8,15},{0,0,6,6,0,0,0,8},{0,2,4,4,8,50,0,5}};
 int ids[]={Type,Size,Pre,Decay,Life,Comp,Drive,Mix};for(int j=0;j<8;j++)v[ids[j]]=a[n][j];
 if(n==4){v[Sync]=0;v[ox::Time]=93;v[High]=4600;}
 if(n==6){v[Sync]=0;v[ox::Time]=110;v[Mid]=12;v[High]=5000;}
 if(n==9){v[Sync]=0;v[ox::Time]=12;v[Amount]=22;v[Mid]=0;}
 if(n==10)v[High]=6000;
#else
 const int a[][8]={{3,1,4,9,14,40,108,0},{4,2,6,11,32,35,148,23},{2,1,5,7,16,48,116,4},{0,2,3,9,24,23,140,12},{1,0,2,5,12,36,92,0},{4,2,7,12,38,29,150,28},{1,0,0,5,12,0,100,0},{2,1,3,7,14,0,110,0},{3,0,2,6,18,0,100,0},{5,0,0,3,6,0,100,0},{1,1,1,4,5,20,105,0},{0,1,2,7,6,25,110,0}};
 int ids[]={Type,Size,Pre,Decay,Mix,Duck,Width,Phaser};for(int j=0;j<8;j++)v[ids[j]]=a[n][j];
 if(n==1||n==5){v[Depth]=50;v[Diffuse]=94;v[High]=-10;}if(n==4){v[Early]=64;v[Comp]=28;}if(n==3)v[Damping]=60;
#endif
 // A curva do Low em uso fica: projeto antigo segue nos -4,8 dB em 60 Hz de sempre; instancia nova, em 300 Hz.
 if(val(LowHz)<.5f)v[Low]=-20;v[LowHz]=val(LowHz);v[Clean]=val(Clean);v[Dense]=val(Dense);
 for(int i=0;i<Count;i++)if(i!=In&&i!=Out
#if !TAPE
 &&i!=Manual&&i!=Return
#endif
 )put(i,v[i]);}
 R knob(int k){int w=910/cols;return {25+k%cols*w,298+134*(k/cols),w,132};}
 R top(int j){return {292+108*j,17,104,34};}
 R choice(int i){
#if TAPE
 return {24+(i/3)*310+(i%3)*99,70,96,36};
#else
 return {24+i*101+(i>=6?12:0),70,96,36};
#endif
 }
 int group(int i){
#if TAPE
 return i/3;
#else
 return i<6?0:1;
#endif
 }
 int pick(int i){return group(i)==0?i:i%3;}
 int index(int i){
#if TAPE
 return group(i);
#else
 return group(i)?Size:Type;
#endif
 }
 R bpmBox(){return {804,124,130,150};}
 // v15: dicas, presets por finalidade, A/B e medidores de entrada e saida.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold inHold,outHold;float inDb=-120,outDb=-120;
 R presetBox(){return {292,17,210,34};}
 R abBox(int k){return {510+44*k,17,40,34};}
 R meterBox(){return {604,15,332,40};}
 struct Entry{int group;const char* name;const char* note;int code;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Principal","Plate médio para a voz principal",0},{0,"Ad-libs","Space grande, mais mix e phaser",1},{0,"Melisma","Chamber para notas longas",2},
  {0,"Backings","Hall grande e aberto",3},{0,"Rap Room","Room pequena e seca",4},{0,"Atmosfera","Space grande com mix alto",5},
  {1,"Bateria em sala","Room pequena, cauda de 1/4",6},{1,"Instrumentos em câmara","Chamber média, cauda de 1/2",7},{1,"Caixa com plate","Plate pequeno, 18% de mix",8},
  {2,"Cola de mix","Ambience curta, 6% de mix",9},{2,"Espaço sutil","Room média, 5% de mix com duck",10},{2,"Profundidade","Hall médio discreto",11},
 };return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(String::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,String::fromUTF8(l[k].name)+String::fromUTF8("  —  ")+String::fromUTF8(l[k].note),true,presets.current==String::fromUTF8(l[k].name));m.addSubMenu(String::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,String::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,String::fromUTF8("Padrão de fábrica"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=Component::SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001)presets.revert(fx);
  else if(r==9002)presets.pick(fx,nullptr);
  else{presets.undo=prisma::ui::snapshot(fx);const auto& e=entries()[size_t(r-1)];preset(e.code);presets.current=String::fromUTF8(e.name);}
  repaint();}
 String explain(int id){
  auto u=[](const char*t){return String::fromUTF8(t);};String t;
  switch(id){
   case Type:t=u("Tipo\nHall, Room, Chamber, Plate, Space ou Ambience.");break;case Size:t=u("Tamanho\nSmall, Medium ou Large: muda a densidade e a sensação de espaço.");break;
   case Pre:t=u("Pre-delay\nEspera antes da cauda, em divisão do tempo. Separa a voz do reverb.");break;case Decay:t=u("Decay\nDuração da cauda em divisão do tempo, até -60 dB.");break;
   case ox::Time:t=u("Escala do decay\nAjuste fino da duração em relação à divisão escolhida.");break;
   case Amount:t=u("Amount\nQuanto da cauda entra. Abaixo de 100 também passa a voz direta.");break;
   case Low:t=u("Low\nGrave da cauda, em dB. Use LOW 300 Hz para limpar sem afinar a voz.");break;case Mid:t=u("Mid\nMédios da cauda, em dB.");break;case High:t=u("High\nAgudo da cauda, em dB.");break;
   case Comp:t=u("Comp\nCompressão da cauda: deixa o reverb mais constante.");break;case Duck:t=u("Duck\nAbaixa o reverb enquanto a voz canta e solta nas pausas.");break;
   case Width:t=u("Width\nLargura estéreo da cauda: 0 mono, 100 normal, acima disso mais largo.");break;
   case Phaser:t=u("Phaser\nMovimento na cauda.");break;case Rate:t=u("Rate\nVelocidade do phaser.");break;
   case Return:t=u("Retorno\nPara canal de envio: só a cauda sai, sem a voz direta.");break;case Dense:t=u("Denso\nCauda mais cheia e contínua.");break;
   case LowHz:t=u("Low em 60 ou 300 Hz\nOnde age o controle Low.");break;
   case In:t=u("Entrada\nGanho antes do efeito.");break;case Out:t=u("Saída\nGanho final, depois do efeito.");break;
   case Mix:t=u("Mix\nProporção entre o sinal original e o efeito.");break;case Manual:t=u("BPM manual\nUsado quando o host não envia tempo.");break;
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
  for(int i=0;i<cells();i++)if(cell(i).contains(q))return explain(param(i))+u("\n- e +: um passo  ·  centro: lista  ·  roda do mouse: passo");
  if(R(808,525,122,30).contains(q))return explain(Return)+"\n"+prisma::ui::usage(false);
  if(R(808,487,122,30).contains(q))return explain(Dense)+"\n"+prisma::ui::usage(false);
#endif
  for(int k=0;k<num;k++)if(knob(k).contains(q))return explain(order[k])+"\n"+prisma::ui::usage();
  return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
#if !TAPE
 bool center(){return DELAY&&int(val(Size))==2;}
 R cell(int i){int w=center()?380:252;return {25+w*i,124,w-8,150};}
 int cells(){return DELAY&&!center()?3:2;}
 int param(int i){
#if DELAY
 if(i==cells()-1)return Life;
 return val(Sync)>0?Pre+i:ox::Time+i;
#else
 return Pre+i;
#endif
 }
#endif
 void paint(Graphics& g)override{auto cronometro_=ritmo.mede();
 canvas(g,mint,getWidth(),getHeight());
 auto box=[&](R r,Colour c,float rad=7){prisma::ui::boxAuto(g,r,c,rad,{mint,gold},panel,dark);};
 auto label=[&](String s,R r,float h,Colour c){g.setColour(c);g.setFont(Font(h,Font::bold));prisma::ui::texto(g,s,r,Justification::centred,c);};
 prism(g,mint,21,15,260,"PRISMA    REVERB");
 {const R r=presetBox();box(r,panel);label(presets.current.isEmpty()?String("PRESETS"):presets.current,r.withTrimmedRight(20),14,presets.current.isEmpty()?ink:mint);
  Path tri;const float x=float(r.getRight()-16),y=float(r.getCentreY());tri.addTriangle(x-5,y-3,x+5,y-3,x,y+3);g.setColour(grey);g.fillPath(tri);}
 for(int k=0;k<2;k++){const bool lit=ab.onB==(k==1);box(abBox(k),lit?mint:panel,6);label(k?"B":"A",abBox(k),14,lit?onlit:grey);}
 {const R m=meterBox();box(m,dark);
  for(int k=0;k<2;k++){const float d=k?outDb:inDb;auto& h=k?outHold:inHold;h.update(d);
   label(k?"OUT":"IN",{m.getX()+6,m.getY()+3+k*18,34,16},11,grey);
   prisma::ui::meterBar(g,juce::Rectangle<float>(m.getX()+42.f,m.getY()+5.f+k*18,222,12),d,h.v,k?gold:mint,false,48,false);
   label(prisma::ui::dbText(d),{m.getRight()-64,m.getY()+3+k*18,60,16},12,d>-.5f?prisma::tema::erro:ink);}}
 for(int j=0;j<9;j++){auto r=choice(j);int i=index(j);bool active=int(val(i))==pick(j);box(r,active?(group(j)==1?gold:mint):panel);label(fmt(i,pick(j)),r,14,active?onlit:grey);}
#if TAPE
 box({24,124,912,150},prisma::tema::neutro(0xff251f1b));
 for(int i:{0,1}){
 float x=110+740*i;g.setColour(dark);g.fillEllipse(x-62,137,124,124);g.setColour(mint);g.drawEllipse(x-58,141,116,116,2);g.drawEllipse(x-18,181,36,36,3);
 for(int j=0;j<6;j++){float a=j*1.0472f+i*.4f;g.setColour(prisma::tema::neutro(0xff544439));g.fillEllipse(x-13+39*cosf(a),186+39*sinf(a),26,26);}
 g.setColour(gold);g.fillEllipse(x-7,192,14,14);}
 for(int j=0;j<2;j++){float d=Decibels::gainToDecibels(j?1-fx.engine.reduction.load():fx.engine.peak.load(),-90.f);
 label(j?"GLUE   /   GR":"OUTPUT",{196,144+55*j,110,25},14,ink);label(d<=-90?"--":String(d,1)+" dB",{660,144+55*j,100,25},16,d>0?prisma::tema::erro:gold);
 for(int i=0;i<45;i++){bool on=j?(-d>i*.2f):(d>i-45);box({313+8*i,149+55*j,5,17},on?(j?gold:mint):prisma::tema::neutro(0xff504238),1);}}
 label("4x   OVERSAMPLING      /      STEREO LINK",{280,239,410,19},12,grey);
#else
 float bpm=fx.tempo.load(),b=bpm>0?bpm:val(Manual);box(bpmBox(),panel);label(bpm>0?"HOST BPM":"BPM MANUAL",{804,142,130,20},13,grey);label(String(b,1),{804,165,130,44},31,ink);
#if DELAY
 for(int k=0;k<2;k++){bool sel=int(val(Sync))==k;R r(812+k*58,224,55,30);box(r,sel?mint:dark);label(k?"BPM":"MS",r,14,sel?onlit:grey);}
 float left=secs(b,val(Sync)?int(val(Pre)):0,val(ox::Time)),right=center()?left:secs(b,val(Sync)?int(val(Decay)):0,val(Amount)),life=lifeTime(b,int(val(Life)));
#else
 label(bpm>0?"SYNC":"BPM",{804,217,130,30},14,mint);
#endif
 for(int i=0;i<cells();i++){
 auto r=cell(i);int id=param(i);prisma::analog::visor(g,r.toFloat(),10);prisma::analog::cantos(g,r.toFloat());int x=r.getCentreX();
#if DELAY
 String name=id==Life?"DECAY  /  -60 dB":center()?"CENTER":i?"RIGHT":"LEFT";
 String reading=id==Life?(life?String(life,3)+" s":String(val(Mid),0)+" %"):String(1000*(i?right:left),1)+" ms";
#else
 String name=i?"DECAY":"PRE-DELAY";const float asked=i?60/b*beats[int(val(Decay))]*val(ox::Time)*.01f:60/b*pred[int(val(Pre))];
 if(i?asked>16:asked>.5f)name+="  /  NO LIMITE";String reading=i?String(rt(b,int(val(Decay)),val(ox::Time)),3)+" s":String(1000*preSec(b,int(val(Pre))),1)+" ms";
#endif
 label(name,{x-105,140,210,22},14,grey);label(reading,{x-111,164,222,45},32,i==cells()-1?mint:gold);
 prisma::analog::chip(g,{float(x-89),218.f,178.f,38.f},false,false);label(fmt(id,val(id)),{x-55,218,110,38},17,ink);label("-",{x-89,218,36,38},22,mint);label("+",{x+53,218,36,38},22,mint);
 }
#if !DELAY
 {// Envelope: pre-delay e queda ate -60 dB, so leitura (sem area de clique).
 const R area(529,124,267,150);prisma::ui::card(g,area,7,0);label("ENVELOPE",{529,132,267,20},13,grey);
 const float pre=preSec(b,int(val(Pre))),dec=std::max(.05f,rt(b,int(val(Decay)),val(ox::Time))),total=pre+dec*1.15f;
 const float x0=545,x1=780,y0=160,y1=246;auto px=[&](float t){return x0+(x1-x0)*t/total;};
 g.setColour(prisma::tema::neutro(0xff26324a));for(int k=1;k<4;k++)g.drawHorizontalLine(int(y0+(y1-y0)*k/4),x0,x1);
 Path env;env.startNewSubPath(x0,y1);env.lineTo(px(pre),y1);
 for(int k=0;k<=80;k++){float t=dec*1.15f*k/80;env.lineTo(px(pre+t),y1-(y1-y0)*std::pow(10.f,-3*t/dec));}
 env.lineTo(x1,y1);Path fill(env);fill.closeSubPath();
 g.setGradientFill(ColourGradient(mint.withAlpha(.32f),0,y0,mint.withAlpha(.02f),0,y1,false));g.fillPath(fill);
 g.setColour(mint);g.strokePath(env,PathStrokeType(1.8f));
 g.setColour(gold);g.fillRect(px(pre)-1,y0-4,2.f,y1-y0+4);g.setColour(mint.withAlpha(.7f));g.fillRect(px(pre+dec)-1,y0+30,2.f,y1-y0-30);
 label(String(1000*pre,1)+" ms",{jlimit(area.getX()+2,area.getRight()-70,int(px(pre))-34),248,68,18},12,gold);label("-60 dB  "+String(dec,2)+" s",{jlimit(area.getX()+2,area.getRight()-102,int(std::min(px(pre+dec),x1-44))-50),248,100,18},12,mint); // os dois rotulos ficam dentro do visor
 }
#endif
#endif
 box({24,290,912,134*rows+8},panel);
 for(int k=0;k<num;k++){
 int id=order[k];auto r=knob(k);float x=r.getCentreX(),y=r.getY()+63;
 auto col=(id==Mix||id==Drive||id==Out)?gold:mint;
 label(id==Low?"LOW   "+fmt(LowHz,val(LowHz)):String(keys[k]).toUpperCase(),r.withHeight(21),14,ink);
 float norm=fx.par[id]->convertTo0to1(val(id));String value=fmt(id,val(id));bool reverse=false;
#if DELAY
 reverse=id==Low;
 if(id==Mid&&life>0){float percent=100*feedback(left,life,0);norm=percent/92;value=String(percent,1)+"%";if(!center()&&left!=right)value=String(percent,0)+" / "+String(100*feedback(right,life,0),0)+"%";}
#endif
 float angle=(-2.38f+4.76f*norm)*(reverse?-1:1);
 auto arc=[&](float a,float b,Colour c){Path p;p.addCentredArc(x,y,34,34,0,a,b,true);g.setColour(c);g.strokePath(p,PathStrokeType(3.4f,PathStrokeType::curved,PathStrokeType::rounded));};
 (void)arc;(void)angle;prisma::ui::knob(g,x,y,34,27,reverse?1-norm:norm,col,reverse?1.f:spec[id].lo<0?.5f:0.f,3.6f);
 label(value,r.withY(r.getY()+100).withHeight(25),16,col);
 }
#if DELAY
 box({257,345,56,30},val(Link)?mint:dark);label("LINK",{257,345,56,30},12,val(Link)?onlit:grey);
#elif !TAPE
 box({808,525,122,30},val(Return)>0?mint:dark);label("RETORNO",{808,525,122,30},13,val(Return)>0?onlit:grey);
 box({808,487,122,30},val(Dense)>0?mint:dark);label("DENSO",{808,487,122,30},13,val(Dense)>0?onlit:grey);label("WIDTH",{805,433,128,22},13,grey);label(val(Width)>100?"WIDE":val(Width)==0?"MONO":val(Width)<100?"NARROW":"STEREO",{805,455,128,24},16,mint);
#endif
 const bool leak=val(Return)<=0&&val(Amount)<100&&val(Mix)>=100;
 if(leak)label("Amount abaixo de 100 mistura a voz direta. Ligue RETORNO para usar em canal de envio.",{20,H-43,920,29},14,gold);
 else label(String::fromUTF8("Passe o mouse para ver o que cada controle faz    /    Clique no valor ou botão direito para digitar    /    Duplo clique restaura"),{20,H-43,920,29},14,grey);
 prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
 }
 void mouseDown(const MouseEvent&e)override{
 finish(true);auto q=e.getPosition();hint.clear();
 if(e.mods.isPopupMenu()){for(int k=0;k<num;k++)if(knob(k).contains(q)){const int id=order[k];const R r=knob(k).reduced(14,0).withY(knob(k).getY()+96).withHeight(31);prisma::ui::controlMenu(this,fx.par[id],[this,id,r]{number(id,r);});return;}return;}
 if(presetBox().contains(q)){presetMenu();return;}
 for(int k=0;k<2;k++)if(abBox(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
 for(int j=0;j<9;j++)if(choice(j).contains(q)){
#if TAPE
 if(j<3){preset(j==0?0:j==1?3:5);return;}
#endif
 put(index(j),pick(j));return;}
 int id=-1;
#if !TAPE
#if DELAY
 if(R(257,345,56,30).contains(q)){put(Link,1-val(Link));return;}
 if(bpmBox().contains(q)&&q.y>=215){put(Sync,q.x>=869?1:0);return;}
#endif
 if(R(808,525,122,30).contains(q)){put(Return,1-val(Return));return;} if(R(808,487,122,30).contains(q)){put(Dense,1-val(Dense));return;}
 if(!fx.tempo.load()&&bpmBox().contains(q)){number(Manual,{814,163,110,41});return;}
 for(int i=0;i<cells();i++)if(cell(i).contains(q)){
 id=param(i);int x=cell(i).getCentreX();
 if(q.y>=215&&abs(q.x-x)>=51){put(id,val(id)+(q.x>x?1:-1));return;}
#if DELAY
 if(id==ox::Time||id==Amount){number(id,{x-70,169,140,36});return;}
#endif
 if(q.y>=215){
 PopupMenu menu;for(int k=int(spec[id].lo);k<=spec[id].hi;k++)menu.addItem(k+1,fmt(id,k),true,int(val(id))==k);
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe=Component::SafePointer<Panel>(this),id](int k){if(safe&&k)safe->put(id,k-1);});return;}
 }
#endif
 for(int k=0;k<num;k++)if(knob(k).contains(q)){id=order[k];if(q.y-knob(k).getY()>=99){number(id,knob(k).reduced(14,0).withY(knob(k).getY()+96).withHeight(31));return;}}
 if(id<0)return;
 if(e.getNumberOfClicks()==2){if(id==Low)put(LowHz,spec[LowHz].def);if(id==Drive)put(Clean,spec[Clean].def);change(id,spec[id].def);return;}
#if DELAY
 if(id==Mid&&val(Life)>0){float b=fx.tempo.load();if(b<=0)b=val(Manual);put(Mid,100*feedback(secs(b,val(Sync)?int(val(Pre)):0,val(ox::Time)),lifeTime(b,int(val(Life))),0));put(Life,0);}
#endif
 drag=id;start=fx.par[id]->convertTo0to1(val(id));
 }
 void mouseDrag(const MouseEvent&e)override{if(drag<0)return;float d=e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1100.f:235.f);
#if DELAY
 if(drag==Low)d=-d;
#endif
 change(drag,fx.par[drag]->convertFrom0to1(jlimit(0.f,1.f,start-d)));}
 void mouseUp(const MouseEvent&)override{drag=-1;}
 void mouseWheelMove(const MouseEvent&e,const MouseWheelDetails&w)override{
 auto q=e.getPosition();int id=-1;
#if !TAPE
 for(int i=0;i<cells();i++)if(cell(i).contains(q))id=param(i);
#endif
 for(int i=0;i<num;i++)if(knob(i).contains(q))id=order[i];
 if(id>=0&&w.deltaY!=0)change(id,val(id)+(w.deltaY>0?1:-1)*spec[id].step);
 }
};
AudioProcessorEditor* OxProcessor::createEditor(){return new Panel(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
