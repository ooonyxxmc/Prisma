// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
// Prisma De-Esser: faixa do detector com duas alcas, Threshold, deesser::Range, Split/Wide, Listen e Delta. Motor em Engine.h.
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#define prism prismLogo
#include "brand.h"
#undef prism
#include "painel.h"
#include "texto.h"
#include "State.h"
#include "DeEsserPlate.h"
#include "DetectorView.h"
using namespace juce;
using namespace deesser;
using R=Rectangle<int>;
constexpr int W=960,H=452;
String fmt(int i,float f){
 if(i==Mode)return f>.5f?"Wide":"Split";
 if(i==Listen||i==Delta)return f>.5f?"On":"Off";
 if(i==Low||i==High)return String(int(std::lround(f)))+" Hz";
 return String(f,1)+" dB";
}
struct OxProcessor:AudioProcessor{
 sibilant::Tap tap;
 Engine engine;AudioParameterFloat* par[Count];std::atomic<float> peak[2]{{0},{0}};
 OxProcessor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
  for(int i=0;i<Count;i++){auto s=spec[i];auto show=[i](float f,int){return fmt(i,f);};
   addParameter(par[i]=new AudioParameterFloat(ParameterID("onyx"+String(i),1),s.name,NormalisableRange<float>(s.lo,s.hi,s.step,i==Low||i==High?.3f:1.f),s.def,AudioParameterFloatAttributes().withStringFromValueFunction(show).withValueFromStringFunction(prisma::textoParaValor(s.lo,s.hi,s.step,show))));}}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String::fromUTF8("Padrão");}void changeProgramName(int,const String&)override{}
 void prepareToPlay(double sr,int)override{tap.rate=sr;engine.init(sr);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);
  ScopedNoDenormals guard;float v[Count];for(int i=0;i<Count;i++)v[i]=par[i]->get();
  const int nc=b.getNumChannels();if(!nc)return;
  tap.feed(b.getReadPointer(0),b.getReadPointer(nc>1?1:0),b.getNumSamples());
  engine.process(b.getWritePointer(0),nc>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v);
  for(int c=0;c<std::min(nc,2);c++){const float m=b.getMagnitude(c,0,b.getNumSamples());if(m>peak[c].load(std::memory_order_relaxed))peak[c].store(m,std::memory_order_relaxed);}
  if(nc==1&&b.getMagnitude(0,0,b.getNumSamples())>peak[1].load())peak[1].store(peak[0].load());
 }
 void getStateInformation(MemoryBlock& b)override{onyxstate::save(b,JucePlugin_PluginCode,par,BaseCount,Count);}
 void setStateInformation(const void* d,int n)override{onyxstate::load(d,n,JucePlugin_PluginCode,par,BaseCount,Count);}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
struct Panel:AudioProcessorEditor,private Timer{
 sibilant::Spectrum spectrum;
 OxProcessor& fx;int drag=-1,edit=-1;float start=0,startOther=0;TextEditor field;
 Colour panel=prisma::tema::chassi,ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco,dark=prisma::tema::vazio,onlit=prisma::tema::texto;
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold hold[2];float lv[2]={-120,-120},gr=0;
 float val(int i)const{return fx.par[i]->get();}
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
  if(i==Low){x=jlimit(spec[Low].lo,spec[Low].hi,x);const float h=float(faixaAlta(x,0));if(val(High)<h)put(High,h);}
  if(i==High)x=std::max(x,float(faixaAlta(val(Low),0)));
  put(i,x);}
 void finish(bool accept){int i=edit;if(i<0)return;edit=-1;auto s=field.getText().replaceCharacter(',','.');field.setVisible(false);if(accept&&s.containsAnyOf("0123456789"))change(i,s.getFloatValue());}
 void number(int i,R r){edit=i;field.setBounds(r);field.setText(i==Low||i==High?String(int(val(i))):String(val(i),1));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 // Geometria
 R bandBox()const{return {27,72,800,155};}
 R bandPlot()const{return {68,102,733,100};}
 R historyBox()const{return {27,228,800,79};}
 R historyPlot()const{return {68,235,733,60};}
 R grMeter()const{return {860,102,19,168};}
 R outMeter(int c)const{return {893+18*c,102,13,168};}
 R knobBox(int i)const{return {i==Threshold?94:323,340,98,80};}
 R valueBox(int i)const{
  if(i==Low||i==High)return {i==Low?525:698,75,106,22};
  return {i==Threshold?88:317,420,110,26};}
 R buttonBox(int i)const{return i==Mode?R(507,365,196,42):i==Listen?R(739,365,90,42):R(836,365,90,42);}
 R presetBox()const{return {562,9,218,36};}
 R abBox(int k)const{return {802+58*k,9,48,36};}
 // Log frequency axis; parameter limits remain in Engine.h.
 float freqAt(float x)const{auto p=bandPlot();return 20.f*std::pow(1000.f,jlimit(0.f,1.f,(x-p.getX())/p.getWidth()));}
 int freqX(float f)const{auto p=bandPlot();return p.getX()+int(std::lround(p.getWidth()*std::log(jlimit(20.f,20000.f,f)/20.f)/std::log(1000.f)));}
 float hiShown()const{return float(faixaAlta(val(Low),val(High)));}
 R handle(int i)const{const auto p=bandPlot();const int x=freqX(i==Low?val(Low):hiShown());return {x-7,p.getY(),14,p.getHeight()};}
 // Historico: nivel da faixa em dBFS, de -60 a 0
 float levelY(float db)const{const auto p=historyPlot();return p.getBottom()-p.getHeight()*jlimit(0.f,1.f,(db+60)/60);}
 float levelAt(float y)const{const auto p=historyPlot();return -60+60*jlimit(0.f,1.f,(p.getBottom()-y)/float(p.getHeight()));}
 bool onThreshold(Point<int> q)const{return historyPlot().expanded(0,6).contains(q)&&std::abs(q.y-levelY(val(Threshold)))<=6;}
 struct Entry{int group;const char* name;const char* note;float th,range,low,high,mode;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Voz principal","Split, S e CH sem tirar o brilho",-30.f,6.f,5000.f,10000.f,0},{0,"Voz aguda","faixa mais alta, para voz feminina e falsete",-30.f,6.f,6500.f,12500.f,0},
  {0,"Ad-libs","Wide, mais firme, para ficar atrás",-32.f,9.f,4500.f,11000.f,1},{1,"Backings","Split leve",-28.f,4.f,5500.f,12000.f,0},
  {1,"Pratos","segura o chiado sem abafar",-26.f,5.f,8000.f,16000.f,0},{2,"Master suave","toque sutil no topo",-22.f,3.f,6000.f,14000.f,0}};return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(String::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,String::fromUTF8(l[k].name)+String::fromUTF8("  —  ")+String::fromUTF8(l[k].note),true,presets.current==String::fromUTF8(l[k].name));m.addSubMenu(String::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,String::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,String::fromUTF8("Padrão de fábrica"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=Component::SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001)presets.revert(fx);
  else if(r==9002)presets.pick(fx,nullptr);
  else{presets.undo=prisma::ui::snapshot(fx);const auto& e=entries()[size_t(r-1)];put(Threshold,e.th);put(deesser::Range,e.range);put(High,e.high);put(Low,e.low);put(Mode,e.mode);put(Listen,0);put(Delta,0);presets.current=String::fromUTF8(e.name);}
  repaint();}
 String explain(int id)const{
  auto u=[](const char*t){return String::fromUTF8(t);};
  switch(id){
   case Threshold:return u("Threshold\nNível da faixa a partir do qual a redução começa. Também dá para arrastar a linha no histórico.");
   case deesser::Range:return u("Range\nRedução máxima. Mesmo com sibilância muito forte, não passa deste valor.");
   case Low:return u("Low\nInício da faixa do detector. Arraste a alça esquerda no gráfico.");
   case High:return u("High\nFim da faixa do detector, pelo menos meia oitava acima de Low. Arraste a alça direita.");
   case Mode:return u("Split / Wide\nSplit reduz só a faixa; Wide reduz o sinal inteiro, como um compressor.");
   case Listen:return u("Listen\nToca só a faixa escolhida, para achar o S.");
   case Delta:return u("Delta\nToca só o que está sendo tirado.");
  }return {};}
 String hintAt(Point<int> q)const{
  auto u=[](const char*t){return String::fromUTF8(t);};
  if(presetBox().contains(q))return u("Presets\nPontos de partida por finalidade. \"Desfazer preset\" volta ao som anterior.");
  for(int k=0;k<2;k++)if(abBox(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(handle(Low).contains(q)||valueBox(Low).contains(q))return explain(Low);
  if(handle(High).contains(q)||valueBox(High).contains(q))return explain(High);
  if(bandBox().contains(q))return u("Faixa do detector\nArraste as alças para escolher a faixa; arraste o meio para mover as duas.");
  if(onThreshold(q))return explain(Threshold);
  if(grMeter().expanded(4).contains(q))return u("Redução\nQuanto o De-Esser está tirando agora, em dB.");
  for(int c=0;c<2;c++)if(outMeter(c).expanded(3).contains(q))return u("Medidores\nPico de saída L e R em dBFS, com retenção de 1,5 s.");
  if(R(308,318,128,20).contains(q))return explain(deesser::Range);
  if(R(79,318,128,20).contains(q))return explain(Threshold);
  if(historyBox().contains(q))return u("Histórico\nNível da faixa (linha) e redução (área de cima) nos últimos segundos. A linha dourada é o Threshold.");
  for(int i:{Mode,Listen,Delta})if(buttonBox(i).contains(q))return explain(i)+"\n"+u("Clique: liga ou desliga.");
  for(int i:{Threshold,deesser::Range})if(knobBox(i).contains(q)||valueBox(i).contains(q))return explain(i)+"\n"+prisma::ui::usage();
  return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void paint(Graphics& g)override{
  auto cronometro_=ritmo.mede();
  using namespace sibilant;
  static const Plate plate;
  if(g.getInternalContext().getPhysicalPixelScaleFactor()<=1.f)g.drawImageAt(plate.normal,0,0);
  else g.drawImage(plate.image,Rect(0,0,W,H));
  const Colour white=c(0xfffaff),dim=c(0xd4cbdc),lilac=c(0xf2acff),purple=c(0xcf59ff);
  auto label=[&](String s,R r,float h,Colour col){
   g.setColour(col);g.setFont(Font(h,Font::bold));
   prisma::ui::texto(g,s,r,Justification::centred,col);
  };
  auto key=[&](R r,String text,bool lit){
   prisma::auditoria::controle(g,r.toFloat(),false,lit);
   recess(g,r.toFloat(),lit);
   if(lit){g.setColour(lilac);g.drawRoundedRectangle(r.toFloat().reduced(2),4,1.5f);}
   label(text,r,16,white);
  };
  prismLogo(g,mint,49,8,290,"PRISMA    DE-ESSER");
  key(presetBox(),presets.current.isEmpty()?String("PRESETS"):presets.current,false);
  Path arrow;arrow.addTriangle(756,24,766,24,761,30);g.fillPath(arrow);
  for(int i=0;i<2;i++)key(abBox(i),i?"B":"A",ab.onB==(i==1));
  prisma::auditoria::superficie(g,Rect(20,65,814,247));
  prisma::auditoria::superficie(g,Rect(844,65,96,247));
  label("SPECTRUM    /    IN",{46,75,126,21},13,white);
  label("LOW",{478,75,41,21},12,dim);
  for(int i:{Low,High}){
   auto b=valueBox(i);recess(g,b.toFloat());
   label(fmt(i,i==Low?val(i):hiShown()),b,14,lilac);
  }
  label("HIGH",{645,75,48,21},12,dim);
  auto p=bandPlot();
  for(int f:{20,50,100,200,500,1000,2000,5000,10000,15000,20000}){
   int x=freqX(float(f));g.setColour(c(0x42254b));g.drawVerticalLine(x,p.getY(),p.getBottom());
   label(f>=1000?String(f/1000)+"k":String(f),{x-16,204,32,18},12,dim);
  }
  for(int d=0;d<=60;d+=12){
   int y=p.getY()+d*p.getHeight()/60;
   g.setColour(c(0x38233f));g.drawHorizontalLine(y,p.getX(),p.getRight());
   label(String(-d),{32,y-7,31,14},12,dim);
  }
  const int a=freqX(val(Low)),b=freqX(hiShown());
  ramp(g,{float(a),float(p.getY()),float(b-a),float(p.getHeight())},0x4a195d,0x200c2e,0);
  {
   Graphics::ScopedSaveState clip(g);g.reduceClipRegion(p);
   Path line;
   for(int dx=0;dx<=p.getWidth();dx++){
    float k=freqAt(float(p.getX()+dx))/spectrum.hz;
    const int end=sibilant::Tap::N/2;
    int j=jlimit(1,end,int(k));
    float db=spectrum.bins[j];
    if(j<end&&k>=1)db+=(k-j)*(spectrum.bins[j+1]-db);
    int next=jmin(end,int(freqAt(float(p.getX()+dx+1))/spectrum.hz));
    for(int m=j+1;m<=next;m++)db=jmax(db,spectrum.bins[m]);
    if(k>end)db=-120;
    float y=p.getY()-p.getHeight()*jlimit(-60.f,0.f,db)/60;
    if(!dx)line.startNewSubPath(p.getX(),y);else line.lineTo(p.getX()+dx,y);
   }
   Path area(line);area.lineTo(p.getRight(),p.getBottom());area.lineTo(p.getX(),p.getBottom());area.closeSubPath();
   g.setGradientFill(ColourGradient(purple.withAlpha(.86f),0,p.getY(),purple.withAlpha(.06f),0,p.getBottom(),false));g.fillPath(area);
   g.setColour(purple.withAlpha(.27f));g.strokePath(line,PathStrokeType(4));
   g.setColour(lilac);g.strokePath(line,PathStrokeType(1.3f));
  }
  for(int i:{Low,High}){
   auto h=handle(i);int x=h.getCentreX(),y=h.getCentreY();
   for(int j=5;j>=1;--j){g.setColour(purple.withAlpha(.1f));g.fillRect(x-j,h.getY(),2*j,h.getHeight());}
   g.setColour(drag==i?gold:white);g.fillRect(x-1,h.getY(),2,h.getHeight());
   ramp(g,{float(x-7),float(y-12),14,24},0xffeeff,0xc667ed,3);
   g.setColour(c(0x55245e));for(int t:{-3,1})g.fillRect(x+t,y-7,2,14);
  }
  p=historyPlot();
  g.setColour(c(0x433448));g.fillRect(40,225,770,1);
  for(int d:{0,-30,-60}){
   int y=int(levelY(float(d)));g.setColour(c(0x342639));g.drawHorizontalLine(y,p.getX(),p.getRight());
   label(String(d),{32,y-7,31,14},11,dim);
  }
  const int head=fx.engine.head.load(std::memory_order_acquire);
  Path lvl,red;
  for(int k=0;k<HISTORY;++k){
   int j=(head+1+k)%HISTORY;float x=p.getX()+k*p.getWidth()/float(HISTORY-1);
   float y=levelY(fx.engine.histLevel[j]),r=p.getY()+p.getHeight()*jlimit(0.f,1.f,fx.engine.histGr[j]/24.f);
   if(!k){lvl.startNewSubPath(x,y);red.startNewSubPath(x,p.getY());}else lvl.lineTo(x,y);
   red.lineTo(x,r);
  }
  red.lineTo(p.getRight(),p.getY());red.closeSubPath();
  g.setColour(purple.withAlpha(.45f));g.fillPath(red);g.setColour(lilac);g.strokePath(lvl,PathStrokeType(1.5f));
  float ty=levelY(val(Threshold));
  g.setColour(gold);g.fillRect(float(p.getX()),ty-1,float(p.getWidth()),1.5f);
  R tag(708,int(ty)+(ty<258?3:-18),90,15);
  g.setColour(c(0x161019));g.fillRoundedRectangle(tag.toFloat(),3);label("THRESHOLD",tag,11,gold);
  for(int ch=-1;ch<2;++ch){
   bool reduction=ch<0;auto r=(reduction?grMeter():outMeter(ch)).toFloat();
   float db=prisma::auditoria::medidor(r,reduction?gr:lv[ch],reduction);
   label(reduction?"GR":ch?"R":"L",{int(r.getCentreX())-10,79,20,18},12,reduction?lilac:white);
   for(int j=0;j<24;++j){
    float amount=jlimit(0.f,1.f,(reduction?db:24+db*.5f)-j);
    auto seg=r.withY(r.getY()+7*(reduction?j:23-j)).withHeight(5.5f);
    g.setColour(c(0x302739));g.fillRect(seg);
    if(amount>0){auto s=seg.withHeight(5.5f*amount);if(!reduction)s=s.withBottomY(seg.getBottom());
     ramp(g,s,reduction?0xf6adff:db>-.5f?0xff9588:0xf5eaff,reduction?0xaf26df:db>-.5f?0xf74363:0x9783ca,0);}
   }
   if(!reduction){hold[ch].update(lv[ch]);if(hold[ch].v>-48){g.setColour(white);g.fillRect(r.getX(),r.getY()-3.5f*jmin(0.f,hold[ch].v),r.getWidth(),1.5f);}}
  }
  label(String(gr,1),{850,275,38,20},14,lilac);label("OUT",{890,275,40,20},12,dim);
  for(int i:{Threshold,deesser::Range}){
   int x=knobBox(i).getCentreX();
   label(i==Threshold?"THRESHOLD":"RANGE",{x-64,318,128,20},15,white);
   prisma::auditoria::controle(g,Rect(x-32,354,64,64),true);
   pointer(g,x,386,32,fx.par[i]->convertTo0to1(val(i)));
   auto r=valueBox(i);prisma::auditoria::superficie(g,r.toFloat());recess(g,r.toFloat());
   label(fmt(i,val(i)),r,15,lilac);
  }
  label("MODE",{507,329,196,22},14,dim);label("MONITOR",{739,329,187,22},14,dim);
  auto m=buttonBox(Mode);bool wide=val(Mode)>.5f;
  key(m.withWidth(96),"SPLIT",!wide);key(m.withTrimmedLeft(100),"WIDE",wide);
  for(int i:{Listen,Delta})key(buttonBox(i),i==Listen?"LISTEN":"DELTA",val(i)>.5f);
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
  if(buttonBox(Mode).contains(q)){put(Mode,q.x>=buttonBox(Mode).getCentreX()?1.f:0.f);return;}
  for(int i:{Listen,Delta})if(buttonBox(i).contains(q)){put(i,val(i)>.5f?0.f:1.f);if(val(i)>.5f)put(i==Listen?Delta:Listen,0);return;}
  for(int i:{Threshold,deesser::Range,Low,High})if(valueBox(i).contains(q)){number(i,valueBox(i));return;}
  for(int i:{Low,High})if(handle(i).contains(q)){if(e.getNumberOfClicks()==2){change(i,spec[i].def);return;}drag=i;return;}
  if(bandPlot().contains(q)){drag=100;start=val(Low);startOther=hiShown();return;}
  if(onThreshold(q)){if(e.getNumberOfClicks()==2){change(Threshold,spec[Threshold].def);return;}drag=Threshold+200;return;}
  const int id=at(q);if(id<0)return;
  if(e.getNumberOfClicks()==2){change(id,spec[id].def);return;}
  drag=id;start=fx.par[id]->convertTo0to1(val(id));
 }
 void mouseDrag(const MouseEvent& e)override{if(drag<0)return;const auto q=e.position;
  if(drag==Low||drag==High){change(drag,freqAt(q.x));return;}
  if(drag==100){// move a faixa inteira, mantendo a largura em oitavas
   const float k=freqAt(float(freqX(start)+e.getDistanceFromDragStartX()))/start;const float lo=jlimit(spec[Low].lo,std::min(spec[Low].hi,spec[High].hi*start/startOther),start*k);
   put(High,lo*startOther/start);put(Low,lo);return;}
  if(drag==Threshold+200){put(Threshold,levelAt(q.y));return;}
  const float d=e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1100.f:235.f);
  change(drag,fx.par[drag]->convertFrom0to1(jlimit(0.f,1.f,start-d)));}
 void mouseUp(const MouseEvent&)override{drag=-1;}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{if(w.deltaY==0)return;const auto q=e.getPosition();const float s=w.deltaY>0?1.f:-1.f;
  for(int i:{Low,High})if(handle(i).contains(q)){change(i,val(i)*std::pow(2.f,s*(e.mods.isShiftDown()?1.f/24:1.f/6)));return;}
  const int id=onThreshold(q)?int(Threshold):at(q);if(id>=0)change(id,val(id)+s*spec[id].step*(e.mods.isShiftDown()?1:5));}
};
AudioProcessorEditor* OxProcessor::createEditor(){return new Panel(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
