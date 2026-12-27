// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
// Prisma Air: Mid Air e High Air, Link e Output (Trim no codigo). Motor em Engine.h (abordagem dinamica, escolhida em Tests/ferramentas/comparar_air.cpp).
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#define prism prismLogo
#include "brand.h"
#undef prism
#include "painel.h"
#include "desvio.h"
#include "texto.h"
#include "State.h"
using namespace juce;
using namespace air;
using R=Rectangle<int>;
constexpr int W=960,H=430;
String fmt(int i,float f){
 if(i==Link)return f>0?"On":"Off";
 if(i==Voicing)return f>.5f?"2.2":"Legacy";
 return (f>0?"+":"")+String(f,1)+" dB";
}
// Na lei 2.2 os dois botoes sao quantidade, de 0 a 100%: o ganho depende do nivel do som.
String mostra(int i,float f,bool nova){return nova&&(i==MidAir||i==HighAir)?String(int(std::lround(f/spec[i].hi*100)))+"%":fmt(i,f);}
struct OxProcessor:AudioProcessor{
 Engine engine;AudioParameterFloat* par[Count]={};std::atomic<float> peak[2]{{0},{0}};int larguraJanela=0;
 OxProcessor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
  for(int i=0;i<Count;i++){auto s=spec[i];auto show=[i,this](float f,int){return mostra(i,f,!par[Voicing]||par[Voicing]->get()>.5f);};
   addParameter(par[i]=new AudioParameterFloat(ParameterID("onyx"+String(i),1),s.name,NormalisableRange<float>(s.lo,s.hi,s.step),s.def,AudioParameterFloatAttributes().withStringFromValueFunction(show).withValueFromStringFunction(prisma::textoParaValor(s.lo,s.hi,s.step,show))));}}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String::fromUTF8("Padrão");}void changeProgramName(int,const String&)override{}
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);engine.init(sr);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);prisma::Desvio::Passagem passa_(desvio,b,getLatencySamples());
  ScopedNoDenormals guard;float v[Count];for(int i=0;i<Count;i++)v[i]=par[i]->get();
  const int nc=b.getNumChannels();if(!nc)return;
  engine.process(b.getWritePointer(0),nc>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v);
  for(int c=0;c<std::min(nc,2);c++){const float m=b.getMagnitude(c,0,b.getNumSamples());if(m>peak[c].load(std::memory_order_relaxed))peak[c].store(m,std::memory_order_relaxed);}
  if(nc==1&&b.getMagnitude(0,0,b.getNumSamples())>peak[1].load())peak[1].store(peak[0].load());
 }
 void getStateInformation(MemoryBlock& b)override{onyxstate::save(b,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 void setStateInformation(const void* d,int n)override{onyxstate::load(d,n,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
struct Panel:AudioProcessorEditor,private Timer{
 OxProcessor& fx;int drag=-1,edit=-1;float start=0,startOther=0;TextEditor field;
 Colour panel=prisma::tema::chassi,ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco,dark=prisma::tema::vazio,onlit=prisma::tema::texto;
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold hold[2];float lv[2]={-120,-120};
 float val(int i)const{return fx.par[i]->get();}
 Panel(OxProcessor& p):AudioProcessorEditor(p),fx(p){setSize(W,H);startTimerHz(16);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(7,"0123456789.,-+");field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};}
 ~Panel()override{finish(false);}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
  if(!isShowing())return;
#endif
  for(int c=0;c<2;c++)lv[c]=std::max(prisma::ui::toDb(fx.peak[c].exchange(0)),lv[c]-1.5f);if(ritmo.pede(prisma::ui::estado(*this,{lv[0],lv[1]}),fx.atividade.recente()))repaint();}
 void put(int id,float x){auto*q=fx.par[id];q->beginChangeGesture();q->setValueNotifyingHost(q->convertTo0to1(jlimit(spec[id].lo,spec[id].hi,x)));q->endChangeGesture();}
 // Link: Mid Air e High Air andam juntos pela mesma diferenca, dentro da faixa dos dois.
 void change(int i,float x){
  if((i==MidAir||i==HighAir)&&val(Link)>0){const int j=i==MidAir?HighAir:MidAir;float d=x-val(i);d=jlimit(std::max(spec[i].lo-val(i),spec[j].lo-val(j)),std::min(spec[i].hi-val(i),spec[j].hi-val(j)),d);put(j,val(j)+d);x=val(i)+d;}
  put(i,x);}
 void finish(bool accept){int i=edit;if(i<0)return;edit=-1;auto s=field.getText().replaceCharacter(',','.');field.setVisible(false);const float k=porcento(i)?spec[i].hi*.01f:1.f;if(accept&&s.containsAnyOf("0123456789"))change(i,s.getFloatValue()*k);}
 bool porcento(int i)const{return i<=HighAir&&val(Voicing)>.5f;}
 void number(int i,R r){edit=i;field.setBounds(r);field.setText(porcento(i)?String(int(std::lround(val(i)/spec[i].hi*100))):String(val(i),1));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 // Geometria
 R knobBox(int i)const{return i==MidAir?R(47,108,236,236):i==HighAir?R(549,108,236,236):R(812,166,120,120);}
 R valueBox(int i)const{return i==Trim?R(812,306,120,36):R(knobBox(i).getCentreX()-70,360,140,36);}
 R linkBox()const{return {344,360,180,36};}
 R meterBox()const{return {349,81,170,271};}
 R presetBox()const{return {562,9,232,38};}
 R abBox(int k)const{return {818+55*k,9,44,38};}
 struct Entry{int group;const char* name;const char* note;float mid,high,trim;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Voz principal","brilho de presença, Link ligado",2.2f,2.4f,-1.f},{0,"Ad-libs","mais ar no topo, para ficar atrás",1.f,3.6f,-1.5f},
  {0,"Voz escura","abre um microfone abafado",4.2f,3.6f,-1.5f},{1,"Backings","só o topo, sem disputar a principal",0.f,2.4f,-1.f},
  {1,"Violão e pratos","presença leve",1.4f,1.4f,-1.f},{2,"Ar no master","toque sutil",.5f,.6f,-.6f}};return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(String::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,String::fromUTF8(l[k].name)+String::fromUTF8("  —  ")+String::fromUTF8(l[k].note),true,presets.current==String::fromUTF8(l[k].name));m.addSubMenu(String::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,String::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,String::fromUTF8("Padrão de fábrica"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=Component::SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001)presets.revert(fx);
  else if(r==9002)presets.pick(fx,nullptr);
  else{presets.undo=prisma::ui::snapshot(fx);const auto& e=entries()[size_t(r-1)];put(MidAir,e.mid);put(HighAir,e.high);put(Trim,e.trim);presets.current=String::fromUTF8(e.name);}
  repaint();}
 String explain(int id)const{
  auto u=[](const char*t){return String::fromUTF8(t);};
  switch(id){
   case MidAir:return u("Mid Air\nPresença a partir de 3 kHz. Levanta mais o que está baixo e quase não mexe no que já está forte.");
   case HighAir:return u("High Air\nAr a partir de 9 kHz. Levanta mais o que está baixo; S, CH e pratos fortes recuam sozinhos.");
   case Link:return u("Link\nMid Air e High Air andam juntos pela mesma diferença.");
   case Voicing:return u("Voicing\n2.2 abre o que está baixo e segura o que já é forte. Legacy é a lei dos projetos salvos antes da 2.2.");
   case Trim:return u("Output\nNível de saída, em dB. Use para comparar com o mesmo volume.");
  }return {};}
 String hintAt(Point<int> q)const{
  auto u=[](const char*t){return String::fromUTF8(t);};
  if(presetBox().contains(q))return u("Presets\nPontos de partida por finalidade. \"Desfazer preset\" volta ao som anterior.");
  for(int k=0;k<2;k++)if(abBox(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(meterBox().contains(q))return u("Medidores\nPico de saída L e R em dBFS, com retenção de 1,5 s.");
  if(linkBox().contains(q))return explain(Link)+"\n"+u("Clique: liga ou desliga.");
  for(int i:{MidAir,HighAir,Trim})if(knobBox(i).contains(q)||valueBox(i).contains(q))return explain(i)+"\n"+prisma::ui::usage();
  return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void paint(Graphics& g)override{
  auto cronometro_=ritmo.mede();
  namespace A=prisma::analog;using Rect=Rectangle<float>;
  const Colour print(0xff211c24),light(0xfffff8ff),violet(0xfff3b6ff);
  canvas(g,mint,W,H);
  // vincos entre as tres secoes, livres das escalas dos knobs
  for(float x:{326.f,541.f,789.f}){g.setColour(Colour(0xff8b8189));g.fillRect(x,86.f,1.f,308.f);g.setColour(Colour(0xfffffafd));g.fillRect(x+1,86.f,1.f,308.f);}
  auto label=[&](String text,R r,float size,Colour col,float spacing=0.f){
   g.setFont(Font(size,Font::bold).withExtraKerningFactor(spacing));
   g.setColour(col);prisma::ui::texto(g,text,r,Justification::centred,col);
  };
  prismLogo(g,mint,21,10,280,"PRISMA    AIR");
  A::chip(g,presetBox().toFloat(),false);
  label(presets.current.isEmpty()?String("PRESETS"):presets.current,presetBox().withTrimmedRight(20),15,light);
  Path triangle;triangle.addTriangle(767,25,779,25,773,31);g.fillPath(triangle);
  for(int k=0;k<2;k++){A::chip(g,abBox(k).toFloat(),ab.onB==(k==1));label(k?"B":"A",abBox(k),15,light);}
  prisma::auditoria::superficie(g,Rect(3,61,954,366));
  for(int i:{MidAir,HighAir,Trim}){
   const bool saida=i==Trim;const auto centre=knobBox(i).getCentre().toFloat();
   label(saida?"OUTPUT":i==MidAir?"MID AIR":"HIGH AIR",{int(centre.x)-75,saida?134:76,150,28},saida?18.f:23.f,print,.09f);
   A::knob(g,centre.x,centre.y,knobBox(i).getWidth()*.5f,fx.par[i]->convertTo0to1(val(i)));
   A::campo(g,valueBox(i).toFloat());label(mostra(i,val(i),val(Voicing)>.5f),valueBox(i).reduced(17,0),saida?16.f:20.f,violet);
  }
  for(int channel=0;channel<2;++channel){
   const int x=389+90*channel;hold[channel].update(lv[channel]);
   label(channel?"R":"L",{x-20,80,40,26},19,print);
   const Rect bar(float(x-12),121,24,192);A::rebaixo(g,bar.expanded(7,6),6);
   const float db=prisma::auditoria::medidor(bar,lv[channel],false);
   auto y=[&](float level){return bar.getBottom()-4*jlimit(0.f,48.f,level+48);};
   for(int j=0;j<24;j++){
    const Rect cell(bar.getX(),bar.getY()+8*j,24,6);g.setColour(Colour(0xff342c3b));g.fillRoundedRectangle(cell,1);
    if(cell.getBottom()>y(db)){
     Graphics::ScopedSaveState clip(g);g.reduceClipRegion(cell.withTop(jmax(cell.getY(),y(db))).getSmallestIntegerContainer());
     const bool alto=j==0 && db>-.5f;
     const bool aviso=j<3;
     g.setGradientFill(ColourGradient(Colour(alto?0xffffadbc:aviso?0xffffe6b3:0xffffaaff),0,cell.getY(),Colour(alto?0xffff3961:aviso?0xffeea545:0xffc43aff),0,cell.getBottom(),false));g.fillRoundedRectangle(cell,1);
    }
   }
   if(hold[channel].v>-48){g.setColour(hold[channel].v>=0?Colour(0xffff4867):light);g.fillRect(bar.getX(),jlimit(bar.getY(),bar.getBottom()-2,y(hold[channel].v)-1),24.f,2.f);}
   label(prisma::ui::dbText(lv[channel]),{x-32,322,64,22},15,print);
  }
  for(int d:{0,-6,-12,-18,-24,-36,-48})label(String(d),{414,111-d*4,40,20},15,print);
  label("dB",{418,322,32,22},14,print);
  A::chip(g,linkBox().toFloat(),false);label("LINK",{352,363,76,30},16,light,.06f);
  A::chave(g,{448.f,365.f,66.f,26.f},val(Link)>0);
  label(String::fromUTF8("Arraste para ajustar     /     Clique no valor para digitar     /     Duplo clique restaura"),{80,401,800,19},13,print);
  prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
 }
 int at(Point<int> q)const{for(int i:{MidAir,HighAir,Trim})if(knobBox(i).contains(q))return i;return -1;}
 void mouseDown(const MouseEvent& e)override{
  finish(true);auto q=e.getPosition();hint.clear();
  if(e.mods.isPopupMenu()){for(int i:{MidAir,HighAir,Trim})if(knobBox(i).contains(q)||valueBox(i).contains(q)){const R r=valueBox(i);prisma::ui::controlMenu(this,fx.par[i],[this,i,r]{number(i,r);});return;}return;}
  if(presetBox().contains(q)){presetMenu();return;}
  for(int k=0;k<2;k++)if(abBox(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
  if(linkBox().contains(q)){put(Link,val(Link)>0?0:1);return;}
  for(int i:{MidAir,HighAir,Trim})if(valueBox(i).contains(q)){number(i,valueBox(i));return;}
  const int id=at(q);if(id<0)return;
  if(e.getNumberOfClicks()==2){change(id,spec[id].def);return;}
  drag=id;start=fx.par[id]->convertTo0to1(val(id));
 }
 void mouseDrag(const MouseEvent& e)override{if(drag<0)return;const float d=e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1100.f:235.f);
  change(drag,fx.par[drag]->convertFrom0to1(jlimit(0.f,1.f,start-d)));}
 void mouseUp(const MouseEvent&)override{drag=-1;}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{const int id=at(e.getPosition());if(id>=0&&w.deltaY!=0)change(id,val(id)+(w.deltaY>0?1:-1)*spec[id].step*(e.mods.isShiftDown()?1:5));}
};
AudioProcessorEditor* OxProcessor::createEditor(){return new prisma::ui::Janela(*this,new Panel(*this),larguraJanela);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
