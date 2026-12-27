// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
// Prisma De-Esser: faixa do detector com duas alcas, Threshold, deesser::Range, Split/Wide, Listen e Delta. Motor em Engine.h.
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#define prism prismLogo
#include "brand.h"
#undef prism
#include "painel.h"
#include "desvio.h"
#include "texto.h"
#include "State.h"
#include "DetectorView.h"
using namespace juce;
using namespace deesser;
using R=Rectangle<int>;
constexpr int W=960,H=452;
String fmt(int i,float f){
 if(i==Mode)return f>.5f?"Wide":"Split";
 if(i==Listen||i==Delta)return f>.5f?"On":"Off";
 if(i==Voicing)return f>.5f?"2.2":"Legacy";
 if(i==Voice)return f>.5f?"Allround":"Vocal";
 if(i==LowExt)return String(f,2)+" oct";
 if(i==Low||i==High)return String(int(std::lround(f)))+" Hz";
 return String(f,1)+" dB";
}
struct OxProcessor:AudioProcessor{
 sibilant::Tap tap;
 Engine engine;AudioParameterFloat* par[Count];std::atomic<float> peak[2]{{0},{0}};int larguraJanela=0;
 OxProcessor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
  for(int i=0;i<Count;i++){auto s=spec[i];auto show=[i](float f,int){return fmt(i,f);};
   addParameter(par[i]=new AudioParameterFloat(ParameterID("onyx"+String(i),1),s.name,NormalisableRange<float>(s.lo,s.hi,s.step,i==Low||i==High?.3f:1.f),s.def,AudioParameterFloatAttributes().withStringFromValueFunction(show).withValueFromStringFunction(prisma::textoParaValor(s.lo,s.hi,s.step,show))));}}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String::fromUTF8("Padrão");}void changeProgramName(int,const String&)override{}
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);tap.rate=sr;engine.init(sr);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);prisma::Desvio::Passagem passa_(desvio,b,getLatencySamples());
  ScopedNoDenormals guard;float v[Count];for(int i=0;i<Count;i++)v[i]=par[i]->get();
  const int nc=b.getNumChannels();if(!nc)return;
  tap.feed(b.getReadPointer(0),b.getReadPointer(nc>1?1:0),b.getNumSamples());
  engine.process(b.getWritePointer(0),nc>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v);
  for(int c=0;c<std::min(nc,2);c++){const float m=b.getMagnitude(c,0,b.getNumSamples());if(m>peak[c].load(std::memory_order_relaxed))peak[c].store(m,std::memory_order_relaxed);}
  if(nc==1&&b.getMagnitude(0,0,b.getNumSamples())>peak[1].load())peak[1].store(peak[0].load());
 }
 void getStateInformation(MemoryBlock& b)override{onyxstate::save(b,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 void setStateInformation(const void* d,int n)override{onyxstate::load(d,n,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
struct Panel:AudioProcessorEditor,private Timer{
 sibilant::Spectrum spectrum;
 OxProcessor& fx;int drag=-1,edit=-1;float start=0,startOther=0;TextEditor field;
 Colour panel=prisma::tema::chassi,ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco,dark=prisma::tema::vazio,onlit=prisma::tema::texto;
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold hold[2];float lv[2]={-120,-120},gr=0;
 float val(int i)const{return fx.par[i]->get();}
 float low()const{return lowReal(val(Low),val(LowExt));}
 Panel(OxProcessor& p):AudioProcessorEditor(p),fx(p){fx.tap.request();setSize(W,H);startTimerHz(16);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(7,"0123456789.,-+");field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};}
 ~Panel()override{finish(false);}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
  if(!isShowing())return;
#endif
  for(int c=0;c<2;c++)lv[c]=std::max(prisma::ui::toDb(fx.peak[c].exchange(0)),lv[c]-1.5f);
  spectrum.update(fx.tap);
  gr=std::max(fx.engine.grNow.load(std::memory_order_relaxed),gr*.8f);if(gr<.01f)gr=0;
  if(ritmo.pede(prisma::ui::estado(*this,{lv[0],lv[1],gr,float(fx.engine.head.load())}),fx.atividade.recente()))repaint();}
 void put(int id,float x){auto*q=fx.par[id];q->beginChangeGesture();q->setValueNotifyingHost(q->convertTo0to1(jlimit(spec[id].lo,spec[id].hi,x)));q->endChangeGesture();}
 // A faixa fica com pelo menos meia oitava: Low empurra High para cima; High nao desce abaixo dela.
 void change(int i,float x){
  if(i==Low){x=jlimit(20.f,spec[Low].hi,x);const float h=float(faixaAlta(x,0));if(val(High)<h)put(High,h);
   const float ext=x<spec[Low].lo?std::log2(spec[Low].lo/x):0.f;if(ext>0||val(LowExt)>0)put(LowExt,ext);}
  if(i==High)x=std::max(x,float(faixaAlta(low(),0)));
  put(i,x);}
 void finish(bool accept){int i=edit;if(i<0)return;edit=-1;auto s=field.getText().replaceCharacter(',','.');field.setVisible(false);if(accept&&s.containsAnyOf("0123456789"))change(i,s.getFloatValue());}
 void number(int i,R r){edit=i;field.setBounds(r);field.setText(i==Low?String(int(std::lround(low()))):i==High?String(int(std::lround(val(i)))):String(val(i),1));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 // Geometria: knobs a esquerda, historico grande com o Threshold, espectro com a faixa embaixo e medidores a direita.
 static constexpr int KX=126,KR=56;
 R knobBox(int i)const{return {KX-KR,(i==Threshold?154:344)-KR,2*KR,2*KR};}
 R valueBox(int i)const{
  if(i==Low||i==High)return {i==Low?546:704,221,100,24};
  return {KX-62,i==Threshold?212:402,124,30};}
 R nameBox(int i)const{return {KX-80,i==Threshold?70:260,160,26};}
 R historyBox()const{return {250,70,574,138};}
 R historyPlot()const{return {294,82,518,114};}
 R bandBox()const{return {250,212,574,172};}
 R bandPlot()const{return {294,248,518,112};}
 R meterFrame()const{return {830,70,114,314};}
 R grMeter()const{return {844,104,24,240};}
 R outMeter(int c)const{return {888+24*c,104,18,240};}
 R buttonBox(int i)const{return i==Mode?R(250,392,236,40):i==Listen?R(516,392,206,40):R(738,392,206,40);}
 R voiceBox(int k)const{return {k?416:344,218,k?86:68,26};} // Vocal, Allround
 R presetBox()const{return {562,9,232,38};}
 R abBox(int k)const{return {818+55*k,9,44,38};}
 // Log frequency axis; parameter limits remain in Engine.h.
 float freqAt(float x)const{auto p=bandPlot();return 20.f*std::pow(1000.f,jlimit(0.f,1.f,(x-p.getX())/p.getWidth()));}
 int freqX(float f)const{auto p=bandPlot();return p.getX()+int(std::lround(p.getWidth()*std::log(jlimit(20.f,20000.f,f)/20.f)/std::log(1000.f)));}
 float hiShown()const{return float(faixaAlta(low(),val(High)));}
 float detectorHigh()const{
  const auto sr=fx.getSampleRate();
  return sr>0?std::min(hiShown(),float(.45*sr)):hiShown();
 }
 R handle(int i)const{const auto p=bandPlot();const int x=freqX(i==Low?low():hiShown());return {x-7,p.getY(),14,p.getHeight()};}
 // Historico: nivel da faixa em dBFS, de -60 a 0
 float levelY(float db)const{const auto p=historyPlot();return p.getBottom()-p.getHeight()*jlimit(0.f,1.f,(db+60)/60);}
 float levelAt(float y)const{const auto p=historyPlot();return -60+60*jlimit(0.f,1.f,(p.getBottom()-y)/float(p.getHeight()));}
 bool onThreshold(Point<int> q)const{return historyPlot().expanded(0,6).contains(q)&&std::abs(q.y-levelY(val(Threshold)))<=6;}
 struct Entry{int group;const char* name;const char* note;float th,range,low,high,mode,todo;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Voz principal","Split, S e CH sem tirar o brilho",-36.f,6.f,6500.f,13000.f,0,0},{0,"Voz aguda","faixa mais alta, para voz feminina e falsete",-36.f,6.f,8000.f,15000.f,0,0},
  {0,"Ad-libs","Wide, mais firme, para ficar atrás",-42.f,9.f,6500.f,14000.f,1,0},{1,"Backings","Split leve",-34.f,4.f,7000.f,14000.f,0,0},
  {1,"Pratos","segura o chiado sem abafar",-30.f,5.f,9000.f,16000.f,0,1},{2,"Master suave","toque sutil no topo",-28.f,3.f,7500.f,15000.f,0,1}};return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(String::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,String::fromUTF8(l[k].name)+String::fromUTF8("  —  ")+String::fromUTF8(l[k].note),true,presets.current==String::fromUTF8(l[k].name));m.addSubMenu(String::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,String::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,String::fromUTF8("Padrão de fábrica"));if(val(Voicing)<.5f)m.addItem(9003,String::fromUTF8("Projeto antigo: usar o som 2.2"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=Component::SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001)presets.revert(fx);
  else if(r==9003){presets.undo=prisma::ui::snapshot(fx);put(Voicing,1);}
  else if(r==9002)presets.pick(fx,nullptr);
  else{presets.undo=prisma::ui::snapshot(fx);const auto& e=entries()[size_t(r-1)];put(Threshold,e.th);put(deesser::Range,e.range);put(High,e.high);put(Low,e.low);put(Mode,e.mode);put(Voice,e.todo);put(Voicing,1);put(Listen,0);put(Delta,0);presets.current=String::fromUTF8(e.name);}
  repaint();}
 String explain(int id)const{
  auto u=[](const char*t){return String::fromUTF8(t);};
  switch(id){
   case Threshold:return u("Threshold\nNível da faixa a partir do qual a redução começa. Mais baixo, reduz mais. Também dá para arrastar a linha no histórico.");
   case deesser::Range:return u("Range\nRedução máxima. Cresce aos poucos do Threshold até este valor.");
   case Low:return u("Low\nInício da faixa do detector, de 20 Hz a 16 kHz. Arraste a alça esquerda no gráfico.");
   case LowExt:return u("Low extend\nLeva o Low abaixo de 2 kHz, em oitavas, até 20 Hz. No painel, é a mesma alça do Low.");
   case High:return u("High\nValor ajustado de ")+fmt(High,val(High))+u(". Corte do detector em ")+fmt(High,detectorHigh())+u(", considerando a largura mínima e a taxa de amostragem.");
   case Mode:return u("Split / Wide\nSplit reduz os agudos com uma curva suave; Wide reduz o sinal inteiro, como um compressor.");
   case Voicing:return u("Voicing\n2.2 é a lei atual. Legacy é a dos projetos salvos antes da 2.2.");
   case Voice:return u("Vocal / Allround\nVocal só reage quando o agudo domina, como num S, e deixa a vogal passar. Allround reage a qualquer som da faixa: pratos, guitarra, mix.");
   case Listen:return u("Listen\nToca só a faixa entre Low e High, com ou sem redução: serve para achar o S.");
   case Delta:return u("Delta\nToca só o que o De-Esser está tirando agora. Sem redução, fica em silêncio.");
  }return {};}
 String hintAt(Point<int> q)const{
  auto u=[](const char*t){return String::fromUTF8(t);};
  if(presetBox().contains(q))return u("Presets\nPontos de partida por finalidade. \"Desfazer preset\" volta ao som anterior.");
  for(int k=0;k<2;k++)if(abBox(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  for(int k=0;k<2;k++)if(val(Voicing)>.5f&&voiceBox(k).contains(q))return explain(Voice);
  if(handle(Low).contains(q)||valueBox(Low).contains(q))return explain(Low);
  if(handle(High).contains(q)||valueBox(High).contains(q))return explain(High);
  if(bandBox().contains(q)&&!valueBox(Low).contains(q))return u("Faixa do detector\nArraste as alças para escolher a faixa; arraste o meio para mover as duas.");
  if(onThreshold(q))return explain(Threshold);
  if(grMeter().expanded(4).contains(q))return u("Redução\nQuanto o De-Esser está tirando agora, em dB.");
  for(int c=0;c<2;c++)if(outMeter(c).expanded(3).contains(q))return u("Medidores\nPico de saída L e R em dBFS, com retenção de 1,5 s.");
  for(int i:{Threshold,deesser::Range})if(nameBox(i).contains(q))return explain(i);
  if(historyBox().contains(q))return u("Histórico\nNível da faixa (linha) e redução (área de cima) nos últimos segundos. A linha dourada é o Threshold.");
  for(int i:{Mode,Listen,Delta})if(buttonBox(i).contains(q))return explain(i)+"\n"+u("Clique: liga ou desliga.");
  for(int i:{Threshold,deesser::Range})if(knobBox(i).contains(q)||valueBox(i).contains(q))return explain(i)+"\n"+prisma::ui::usage();
  return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void paint(Graphics& g)override{
  auto cronometro_=ritmo.mede();
  namespace A=prisma::analog;using Rect=Rectangle<float>;
  const Colour white(0xfffffaff),dim(0xffd4cbdc),lilac(0xfff2acff),purple(0xffcf59ff);
  auto label=[&](String s,R r,float h,Colour col,Justification j=Justification::centred){prisma::ui::rotulo(g,s,r,h,col,0,j,1);};
  auto rampa=[&](Rect r,Colour a,Colour b,float raio){g.setGradientFill(ColourGradient(a,0,r.getY(),b,0,r.getBottom(),false));g.fillRoundedRectangle(r,raio);};
  canvas(g,mint,W,H);
  prismLogo(g,mint,21,10,330,"PRISMA    DE-ESSER");
  prisma::ui::topo(g,presetBox(),presets.current,abBox(0),abBox(1),ab.onB);
  g.setColour(Colours::black.withAlpha(.5f));g.fillRect(235,78,1,350);g.setColour(Colours::white.withAlpha(.14f));g.fillRect(236,78,1,350);
  for(int i:{Threshold,deesser::Range})prisma::ui::peca(g,nameBox(i),i==Threshold?"THRESHOLD":"RANGE",float(KX),float(knobBox(i).getCentreY()),float(KR),fx.par[i]->convertTo0to1(val(i)),valueBox(i),fmt(i,val(i)),17);
  A::visor(g,historyBox().toFloat());A::visor(g,bandBox().toFloat());A::visor(g,meterFrame().toFloat());
  // Historico: nivel da faixa, reducao por cima e a linha do Threshold
  auto p=historyPlot();
  for(int d=0;d>=-60;d-=12){const int y=int(levelY(float(d)));g.setColour(Colour(0xff2f2435));g.drawHorizontalLine(y,float(p.getX()),float(p.getRight()));label(String(d),{258,jlimit(p.getY()-2,p.getBottom()-12,y-7),31,14},12,dim);}
  const int head=fx.engine.head.load(std::memory_order_acquire);
  {Path lvl,red;
  for(int k=0;k<HISTORY;++k){
   const int j=(head+1+k)%HISTORY;const float x=p.getX()+k*p.getWidth()/float(HISTORY-1),y=levelY(fx.engine.histLevel[j]),r=p.getY()+p.getHeight()*jlimit(0.f,1.f,fx.engine.histGr[j]/24.f);
   if(!k){lvl.startNewSubPath(x,y);red.startNewSubPath(x,float(p.getY()));}else lvl.lineTo(x,y);
   red.lineTo(x,r);}
  red.lineTo(float(p.getRight()),float(p.getY()));red.closeSubPath();
  Path area(lvl);area.lineTo(float(p.getRight()),float(p.getBottom()));area.lineTo(float(p.getX()),float(p.getBottom()));area.closeSubPath();
  g.setGradientFill(ColourGradient(purple.withAlpha(.75f),0,float(p.getY()),purple.withAlpha(.10f),0,float(p.getBottom()),false));g.fillPath(area);
  g.setColour(lilac);g.strokePath(lvl,PathStrokeType(1.4f));
  g.setColour(Colour(0xffffe2ff).withAlpha(.30f));g.fillPath(red);g.setColour(white);g.strokePath(red,PathStrokeType(1.2f));}
  const float ty=levelY(val(Threshold));
  g.setColour(gold);g.fillRect(float(p.getX()),ty-1,float(p.getWidth()),2.f);
  {const R tag(p.getX()+4,int(ty)+(ty<p.getCentreY()?4:-20),94,16);g.setColour(Colour(0xe0120c16));g.fillRoundedRectangle(tag.toFloat(),3);label("THRESHOLD",tag,12,gold);}
  // Espectro: a faixa entre as duas alcas e a que o detector escuta
  label("DETECTOR",{262,223,78,20},13,white,Justification::centredLeft);
  if(val(Voicing)>.5f)for(int k=0;k<2;k++)prisma::ui::tecla(g,voiceBox(k),k?"ALLROUND":"VOCAL",(val(Voice)>.5f)==(k==1),12);
  label("LOW",{508,223,34,20},13,dim);label("HIGH",{652,223,46,20},13,dim);
  for(int i:{Low,High}){A::rebaixo(g,valueBox(i).toFloat(),5);prisma::auditoria::superficie(g,valueBox(i).toFloat());label(fmt(i,i==Low?low():val(High)),valueBox(i),14,lilac);}
  p=bandPlot();
  for(int d=0;d>=-72;d-=24){
   const int y=p.getY()-d*p.getHeight()/72;
   g.setColour(Colour(0xff36243d));g.drawHorizontalLine(y,float(p.getX()),float(p.getRight()));
   label(String(d),{258,jlimit(p.getY()-2,p.getBottom()-12,y-7),31,14},12,dim);
  }
  for(int f:{20,50,100,200,500,1000,2000,5000,10000,20000}){
   const int x=freqX(float(f));g.setColour(Colour(0xff36243d));g.drawVerticalLine(x,float(p.getY()),float(p.getBottom()));
   label(f>=1000?String(f/1000)+"k":String(f),{jmin(x-16,p.getRight()-26),361,32,16},12,dim);}
  const int a=freqX(low()),b=jmax(a,freqX(detectorHigh()));
  rampa({float(a),float(p.getY()),float(b-a),float(p.getHeight())},Colour(0xff5c2174),Colour(0xff2a1039),0);
  {
   Graphics::ScopedSaveState clip(g);g.reduceClipRegion(p);
   Path line;const int end=sibilant::Tap::N/2;
   for(int dx=0;dx<=p.getWidth();dx++){
    const float k=freqAt(float(p.getX()+dx))/spectrum.hz;const int j=jlimit(1,end,int(k));
    float db=spectrum.bins[j];if(j<end&&k>=1)db+=(k-j)*(spectrum.bins[j+1]-db);
    const int next=jmin(end,int(freqAt(float(p.getX()+dx+1))/spectrum.hz));for(int m=j+1;m<=next;m++)db=jmax(db,spectrum.bins[m]);
    if(k>end)db=-120;
    const float y=p.getY()-p.getHeight()*jlimit(-72.f,0.f,db)/72;
    if(!dx)line.startNewSubPath(float(p.getX()),y);else line.lineTo(float(p.getX()+dx),y);}
   Path area(line);area.lineTo(float(p.getRight()),float(p.getBottom()));area.lineTo(float(p.getX()),float(p.getBottom()));area.closeSubPath();
   g.setGradientFill(ColourGradient(purple.withAlpha(.9f),0,float(p.getY()),purple.withAlpha(.12f),0,float(p.getBottom()),false));g.fillPath(area);
   g.setColour(lilac);g.strokePath(line,PathStrokeType(1.2f));
  }
  for(int i:{Low,High}){
   const auto h=handle(i);const int x=h.getCentreX(),y=h.getCentreY();
   for(int j=4;j>=1;--j){g.setColour(purple.withAlpha(.12f));g.fillRect(x-j,h.getY(),2*j,h.getHeight());}
   g.setColour(drag==i?gold:white);g.fillRect(x-1,h.getY(),2,h.getHeight());
   rampa({float(x-7),float(y-12),14,24},Colour(0xffffeeff),Colour(0xffc667ed),3);
   g.setColour(Colour(0xff55245e));for(int t:{-3,1})g.fillRect(x+t,y-7,2,14);}
  // Medidores: reducao de cima para baixo (0 a 24 dB), saida L e R de baixo para cima (-48 a 0 dBFS)
  for(int ch=-1;ch<2;++ch){
   const bool reduction=ch<0;const auto r=(reduction?grMeter():outMeter(ch)).toFloat();
   const float db=prisma::auditoria::medidor(r,reduction?gr:lv[ch],reduction);
   label(reduction?"GR":ch?"R":"L",{int(r.getCentreX())-12,82,24,18},14,reduction?lilac:white);
   for(int j=0;j<24;++j){
    const float amount=jlimit(0.f,1.f,(reduction?db:24+db*.5f)-j);
    const auto seg=r.withY(r.getY()+10*(reduction?j:23-j)).withHeight(8);
    g.setColour(Colour(0xff2c2434));g.fillRoundedRectangle(seg,1);
    if(amount>0){auto s=seg.withHeight(8*amount);if(!reduction)s=s.withBottomY(seg.getBottom());const bool alto=!reduction&&db>-.5f;
     rampa(s,Colour(reduction?0xfff6adff:alto?0xffff9588:0xfff5c4ff),Colour(reduction?0xffaf26df:alto?0xfff74363:0xffb64cf0),1);}}
   if(!reduction){hold[ch].update(lv[ch]);if(hold[ch].v>-48){g.setColour(white);g.fillRect(r.getX(),r.getY()-5*jmin(0.f,hold[ch].v),r.getWidth(),1.5f);}}}
  label(String(gr,1),{838,350,36,20},14,lilac);label("OUT",{884,350,46,20},13,dim);
  {const auto m=buttonBox(Mode);const bool wide=val(Mode)>.5f;prisma::ui::tecla(g,m.withWidth(115),"SPLIT",!wide);prisma::ui::tecla(g,m.withTrimmedLeft(121),"WIDE",wide);}
  prisma::ui::tecla(g,buttonBox(Listen),String::fromUTF8("LISTEN"),val(Listen)>.5f);prisma::ui::tecla(g,buttonBox(Delta),String::fromUTF8("DELTA"),val(Delta)>.5f);
  prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
 }
 int at(Point<int> q)const{for(int i:{Threshold,deesser::Range})if(knobBox(i).contains(q)&&!valueBox(i).contains(q))return i;return -1;}
 void mouseDown(const MouseEvent& e)override{
  finish(true);auto q=e.getPosition();hint.clear();
  if(e.mods.isPopupMenu()){
   for(int i:{Threshold,deesser::Range,Low,High})if((i<Low?knobBox(i).contains(q):handle(i).contains(q))||valueBox(i).contains(q)){const R r=valueBox(i);prisma::ui::controlMenu(this,fx.par[i],[this,i,r]{number(i,r);});return;}
   if(onThreshold(q)){const R r=valueBox(Threshold);prisma::ui::controlMenu(this,fx.par[Threshold],[this,r]{number(Threshold,r);});}return;}
  if(presetBox().contains(q)){presetMenu();return;}
  for(int k=0;k<2;k++)if(abBox(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
  for(int k=0;k<2;k++)if(val(Voicing)>.5f&&voiceBox(k).contains(q)){put(Voice,float(k));return;}
  if(buttonBox(Mode).contains(q)){put(Mode,q.x>=buttonBox(Mode).getCentreX()?1.f:0.f);return;}
  for(int i:{Listen,Delta})if(buttonBox(i).contains(q)){put(i,val(i)>.5f?0.f:1.f);if(val(i)>.5f)put(i==Listen?Delta:Listen,0);return;}
  for(int i:{Threshold,deesser::Range,Low,High})if(valueBox(i).contains(q)){number(i,valueBox(i));return;}
  for(int i:{Low,High})if(handle(i).contains(q)){if(e.getNumberOfClicks()==2){change(i,spec[i].def);return;}drag=i;return;}
  if(bandPlot().contains(q)){drag=100;start=low();startOther=hiShown();return;}
  if(onThreshold(q)){if(e.getNumberOfClicks()==2){change(Threshold,spec[Threshold].def);return;}drag=Threshold+200;return;}
  const int id=at(q);if(id<0)return;
  if(e.getNumberOfClicks()==2){change(id,spec[id].def);return;}
  drag=id;start=fx.par[id]->convertTo0to1(val(id));
 }
 void mouseDrag(const MouseEvent& e)override{if(drag<0)return;const auto q=e.position;
  if(drag==Low||drag==High){change(drag,freqAt(q.x));return;}
  if(drag==100){// move a faixa inteira, mantendo a largura em oitavas
   // Deslocamento logarítmico comum às duas alças, sem comprimir a faixa nos limites.
   const float k=std::pow(1000.f,float(e.getDistanceFromDragStartX())/bandPlot().getWidth());
   const float lower=std::min(1.f,std::max(20.f/start,spec[High].lo/startOther));
   const float upper=std::max(1.f,std::min(spec[Low].hi/start,spec[High].hi/startOther));
   const float factor=jlimit(lower,upper,k);
   if(factor==1.f && low()==start && hiShown()==startOther)return;
   put(High,startOther*factor);change(Low,start*factor);return;}
  if(drag==Threshold+200){put(Threshold,levelAt(q.y));return;}
  const float d=e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1100.f:235.f);
  change(drag,fx.par[drag]->convertFrom0to1(jlimit(0.f,1.f,start-d)));}
 void mouseUp(const MouseEvent&)override{drag=-1;}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{if(w.deltaY==0)return;const auto q=e.getPosition();const float s=w.deltaY>0?1.f:-1.f;
  for(int i:{Low,High})if(handle(i).contains(q)){change(i,(i==Low?low():hiShown())*std::pow(2.f,s*(e.mods.isShiftDown()?1.f/24:1.f/6)));return;}
  const int id=onThreshold(q)?int(Threshold):at(q);if(id>=0)change(id,val(id)+s*spec[id].step*(e.mods.isShiftDown()?1:5));}
};
AudioProcessorEditor* OxProcessor::createEditor(){return new prisma::ui::Janela(*this,new Panel(*this),larguraJanela);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
