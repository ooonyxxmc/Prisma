// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
// Prisma Tape: SoftTube, Ferric e Moma. Lei atual em Lei22.h; a dos projetos anteriores, em Engine.h.
#include <juce_audio_processors/juce_audio_processors.h>
#include "Lei22.h"
#define prism prismLogo // brand.h usa o nome do espaco de nomes de Filters.h
#include "brand.h"
#undef prism
#include "painel.h"
#include "desvio.h"
#include "texto.h"
#include "State.h"
using namespace juce;using namespace fita;using R=Rectangle<int>;
constexpr int W=1000,H=660;
constexpr const char* modelos[]={"SoftTube","Ferric","Moma"};constexpr const char* tipos[]={"A","B","C"};constexpr const char* ips[]={"7.5 IPS","15 IPS","30 IPS"};constexpr const char* modas[]={"Glue Even","Glue Odd","Mojo Even","Mojo Odd"};
String fmt(int i,float f){
 switch(i){case Model:return modelos[int(f)];case Kind:return tipos[int(f)];case Speed:return ips[int(f)];case Match:return f>.5f?"On":"Off";case Rec:return String(int(f))+" ms";
  case Voicing:return f>.5f?"2.2":"Legacy";case Classe:return f>.5f?"Class":"Mod";case Side:return f<.5f?String("Off"):String(int(f))+" Hz";case Moda:return modas[int(f)];case Noise:return f>.5f?"On":"Off";case Run:return f>.5f?"Run":"Stop";
  case Color:return f==0?String("Blend"):f<0?"Even "+String(int(-f))+"%":"Odd "+String(int(f))+"%";default:return spec[i].step<1?(f>0?"+":"")+String(f,1)+" dB":String(int(f))+"%";}}
// Na lei 2.2 o High e a chave Cut / Flat / Boost da fita, aqui continua.
String mostra(int i,float f,bool nova){if(nova&&i==High)return std::abs(f)<.05f?String("Flat"):String(f<0?"Cut ":"Boost ")+String(int(std::lround(std::abs(f)/6*100)))+"%";return fmt(i,f);}
struct OxProcessor:AudioProcessor{
 Fita engine;bool nova()const{return par[Voicing]->get()>.5f;}AudioParameterFloat* par[Count]={};int larguraJanela=0;
 OxProcessor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
  for(int i=0;i<Count;i++){auto s=spec[i];auto show=[i,this](float f,int){return mostra(i,f,!par[Voicing]||nova());};
   addParameter(par[i]=new AudioParameterFloat(ParameterID("tape"+String(i),1),s.name,NormalisableRange<float>(s.lo,s.hi,s.step),s.def,AudioParameterFloatAttributes().withStringFromValueFunction(show).withValueFromStringFunction(prisma::textoParaValor(s.lo,s.hi,s.step,show))));}}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String::fromUTF8("Padrão");}void changeProgramName(int,const String&)override{}
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);engine.init(float(sr),bloco);setLatencySamples(24);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);prisma::Desvio::Passagem passa_(desvio,b,getLatencySamples());
  ScopedNoDenormals guard;float v[Count];for(int i=0;i<Count;i++)v[i]=par[i]->get();
  const int nc=b.getNumChannels();if(!nc)return;engine.process(b.getWritePointer(0),nc>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v);}
 void getStateInformation(MemoryBlock& b)override{onyxstate::save(b,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 void setStateInformation(const void* d,int n)override{onyxstate::load(d,n,JucePlugin_PluginCode,par,BaseCount,Count,legacy);}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
// Presets por finalidade: sugestoes de partida.
const std::vector<prisma::ui::Preset>& presetList(){static const std::vector<prisma::ui::Preset> l={
 {"Produção","Voz na fita","SoftTube B a 15 IPS",{{Model,0},{Kind,1},{Speed,1},{Amount,80},{Match,1}}},
 {"Produção","808 na fita","SoftTube A a 7.5 IPS, grave saturando",{{Model,0},{Kind,0},{Speed,0},{Amount,90},{Match,1}}},
 {"Produção","Bateria colada","Ferric com dinâmica e limitador",{{Model,1},{Dens,65},{Sat,60},{Lim,60},{Rec,120},{Side,90},{Match,1}}},
 {"Produção","Teclas gastas","SoftTube C com oscilação e agudo cortado",{{Model,0},{Kind,2},{Speed,0},{Amount,85},{High,-3},{Flutter,35},{Match,1}}},
 {"Produção","Voz quente","Mojo Even com pouca mistura",{{Model,2},{Harm,35},{Moda,2},{Mix,45}}},
 {"Mixagem","Grupo de voz","SoftTube A a 30 IPS, cor discreta",{{Model,0},{Kind,0},{Speed,2},{Amount,70},{Match,1}}},
 {"Mixagem","Grupo de instrumentos","Ferric leve",{{Model,1},{Dens,40},{Sat,30},{Side,60},{Match,1}}},
 {"Mixagem","Cola do grupo","Glue Odd, mistura parcial",{{Model,2},{Harm,20},{Moda,1},{Mix,40}}},
 {"Masterização","Master de fita","SoftTube A a 15 IPS",{{Model,0},{Kind,0},{Speed,1},{Amount,65},{Match,1}}},
 {"Masterização","Master encorpado","SoftTube B a 30 IPS",{{Model,0},{Kind,1},{Speed,2},{Amount,60},{Match,1}}},
 {"Masterização","Cola suave","Ferric com pouca dinâmica",{{Model,1},{Dens,30},{Sat,15},{Rec,300},{Side,100},{Match,1}}}};return l;}
String explain(int i){auto u=[](const char*s){return String::fromUTF8(s);};
 switch(i){
  case Model:return u("Model\nSoftTube: fita de estúdio. Ferric: fita usada como dinâmica. Moma: harmônicos em quatro cores.");
  case In:return u("Input\nQuanto sinal entra na fita. Mais entrada, mais cor.");
  case Mix:return u("Mix\nProporção entre o som original e o som da fita.");
  case Out:return u("Output\nVolume final, depois de tudo.");
  case Match:return u("Level Match\nIguala o volume da entrada e da saída, para comparar só a cor.");
  case Kind:return u("Color Type\nA: satura o grave primeiro. B: grave cheio, limpa até o pico. C: satura os médios e poupa o grave.");
  case Speed:return u("Tape Speed\n7.5 IPS: som mais fechado. 15 IPS: o padrão de estúdio. 30 IPS: topo mais aberto.");
  case Amount:return u("Amount\nQuanto a fita é empurrada. Até a metade é quase só a resposta da fita; perto do máximo satura de verdade.");
  case High:return u("High Freq Trim\nAgudo da fita: para a esquerda corta, no meio fica reto, para a direita realça.");
  case Flutter:return u("Flutter\nFita instável: a altura do som oscila. Em 0%, estável. Soma até 5 ms de atraso.");
  case Cross:return u("Crosstalk\nVazamento entre os canais esquerdo e direito, como nas cabeças de um gravador. Só se ouve em estéreo.");
  case Dens:return u("Dynamics\nCompressão da fita: sobe os trechos baixos e segura os altos. Deixa a voz mais presente e o grupo mais colado.");
  case Sat:return u("Saturation\nSatura o grave. Médios e agudos recebem bem menos e num caminho separado, para não embolar nem sujar a voz.");
  case Lim:return u("Limiter\nSegura os picos no fim, sem distorcer. Até cerca de 2,5 dB em 0 dBFS.");
  case Rec:return u("Recovery\nTempo que o Dynamics leva para soltar. Fast: acompanha cada nota. Slow: movimento mais liso.");
  case Harm:return u("Amount\nQuanto o som é empurrado para dentro da cor.");
  case Voicing:return u("Voicing\n2.2 é o som atual. Legacy é o som dos projetos salvos antes da 2.2.");
  case Classe:return u("Saturation Type\nMod: a saturação recua quando o grave fica forte. Class: satura sempre do mesmo jeito, com mais harmônicos.");
  case Side:return u("SC Filter\nTira o grave do detector do Dynamics: o bumbo e o 808 param de abaixar o resto. Em Off, o detector ouve tudo.");
  case Moda:return u("Mode\nGlue: aberto e colado. Mojo: escuro e grosso, corta o agudo. Even: harmônicos pares, quente. Odd: ímpares, mais firme.");
  case Noise:return u("Noise\nLiga o chiado da fita, em torno de -92 dBFS.");
  case Run:return u("Run / Stop\nStop para a fita: a altura cai e o som some em 0,3 s. Run volta a tocar.");
  case Color:return u("Color\nPara a esquerda, harmônicos pares (quente). Para a direita, ímpares (presença). No meio, os dois.");
  case Body:return u("Body\nCorpo: grave abaixo de 150 Hz, em dB.");
  case Tone:return u("Tone\nBrilho acima de 5 kHz, em dB.");}return {};}
struct Panel:AudioProcessorEditor,private Timer{
 OxProcessor& fx;int drag=-1,edit=-1;float start=0,gira=0,lv[4]={-120,-120,-120,-120},vu[2]={-60,-60},red=0,redL=0;bool mais=false;TextEditor field;
 Colour ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco;
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold hold[2],holdRed,holdLim;
 float val(int i)const{return fx.par[i]->get();}int mode()const{return int(val(Model));}bool nova()const{return fx.nova();}
 Panel(OxProcessor& p):AudioProcessorEditor(p),fx(p){setSize(W,H);startTimerHz(20);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(7,"0123456789.,-+");field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};}
 ~Panel()override{finish(false);if(drag>=0)fx.par[drag]->endChangeGesture();}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
  if(!isShowing())return;
#endif
  auto& n=fx.engine.nova;auto& a=fx.engine.antiga;const bool q=nova();
  for(int k=0;k<4;k++)lv[k]=std::max(prisma::ui::toDb((k<2?(q?n.entra[k]:a.entra[k]):(q?n.sai[k-2]:a.sai[k-2])).exchange(0)),lv[k]-1.5f);
  const bool vivo=fx.atividade.recente();
  for(int k=0;k<2;k++)vu[k]=vivo?std::max(-60.f,prisma::ui::toDb(n.vu[k].load())+18):std::max(-60.f,vu[k]-3); // 0 VU = -18 dBFS
  red=std::max(0.f,-prisma::ui::toDb((q?n.ganho:a.ganho).load()));redL=std::max(0.f,-prisma::ui::toDb(n.teto.load()));
  // As bobinas giram enquanto passa som, na velocidade da fita.
  if(vivo&&std::max(lv[0],lv[1])>-60&&(!q||val(Run)>.5f))gira=std::fmod(gira+(mode()==0?.05f*float(1<<int(val(Speed))):.1f),6.2831853f);
  if(ritmo.pede(prisma::ui::estado(*this,{lv[0],lv[1],lv[2],lv[3],vu[0],vu[1],red,redL,gira}),vivo))repaint();}
 void put(int i,float x){auto*q=fx.par[i];q->beginChangeGesture();q->setValueNotifyingHost(q->convertTo0to1(jlimit(spec[i].lo,spec[i].hi,x)));q->endChangeGesture();}
 float porUnidade(int i)const{return nova()&&i==High?.06f:1.f;} // High digitado em %, com sinal
 void finish(bool ok){int i=edit;if(i<0)return;edit=-1;auto s=field.getText().replaceCharacter(',','.');field.setVisible(false);if(ok&&s.containsAnyOf("0123456789"))put(i,s.getFloatValue()*porUnidade(i));}
 void number(int i,R r){edit=i;field.setBounds(r);const float k=porUnidade(i);field.setText(String(val(i)/k,k==1&&spec[i].step<1?1:0));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 // A tela e uma lista: knobs (id, nome, centro, raio, campo) e teclas (id, valor que grava ou alterna, texto). Desenho e clique leem a mesma lista.
 struct Peca{int id;const char* nome;int x,y,r;R campo()const{return R(r>60?156:128,28).withCentre({x,y+r+(r>60?34:r>45?22:18)});}R area()const{return R(x-r-34,y-r-34,2*r+68,2*r+68+(r>60?20:0));}R titulo()const{return R(x-105,y-r-(r>60?40:28),210,22);}};
 struct Tecla{R r;int id;float v;const char* s;}; // v < 0: liga e desliga
 std::vector<Peca> pecas()const{
  const int m=mode();
  if(!nova()){static const int c[3][4]={{Amount,High,Flutter,Cross},{Dens,Sat,Lim,Rec},{Harm,Color,Body,Tone}};static const char* s[3][4]={{"AMOUNT","HIGH","FLUTTER","CROSSTALK"},{"DENSITY","SATURATION","LIMITER","RECOVERY"},{"HARMONICS","COLOR","BODY","TONE"}};
   std::vector<Peca> v;for(int k=0;k<4;k++)v.push_back({c[m][k],s[m][k],146+236*k,419,48});v.push_back({In,"INPUT",136,572,43});v.push_back({Mix,"MIX",360,572,43});v.push_back({Out,"OUTPUT",584,572,43});return v;}
  if(m==1)return {{In,"INPUT",146,414,46},{Dens,"DYNAMICS",382,414,46},{Rec,"RECOVERY",618,414,46},{Side,"SC FILTER",854,414,46},{Sat,"SATURATION",146,572,43},{Lim,"LIMITER",382,572,43},{Mix,"MIX",618,572,43},{Out,"OUTPUT",854,572,43}};
  if(mais&&m==0)return {{In,"INPUT",146,414,46},{High,"HIGH FREQ TRIM",382,414,46},{Cross,"CROSSTALK",618,414,46},{Flutter,"FLUTTER",854,414,46},{Out,"OUTPUT",146,572,43},{Mix,"DRY / WET",382,572,43}};
  if(mais)return {{In,"INPUT",300,490,70},{Out,"OUTPUT",700,490,70}};
  if(m==0)return {{Amount,"AMOUNT",220,490,82}};
  return {{Harm,"AMOUNT",190,490,82},{Mix,"MIX",810,490,82}};}
 std::vector<Tecla> teclas()const{
  const int m=mode();std::vector<Tecla> v;for(int k=0;k<3;k++)v.push_back({{24+134*k,296,128,36},Model,float(k),modelos[k]});
  if(!nova()){if(m==0)for(int k=0;k<6;k++)v.push_back({{440+90*k,296,86,36},k<3?Kind:Speed,float(k%3),k<3?tipoLongo[k]:ips[k-3]});if(m==2)for(int k=0;k<3;k++)v.push_back({{620+120*k,296,116,36},Color,100.f*(k-1),k==0?"Even":k==1?"Blend":"Odd"});
   v.push_back({{716,556,254,36},Match,-1,"LEVEL MATCH"});v.push_back({{716,602,254,36},Voicing,1,"UPDATE TO 2.2"});return v;}
  v.push_back({{716,296,124,36},Match,-1,"Level Match"});
  if(m==1){v.push_back({{452,296,118,36},Classe,0,"Mod"});v.push_back({{576,296,118,36},Classe,1,"Class"});}
  if(m==0&&!mais)for(int k=0;k<3;k++){v.push_back({{430+178*k,408,160,46},Kind,float(k),tipoLongo[k]});v.push_back({{430+178*k,532,160,46},Speed,float(k),ips[k]});}
  if(m==0&&mais){v.push_back({{560,552,170,40},Noise,-1,"NOISE"});v.push_back({{764,552,86,40},Run,1,"RUN"});v.push_back({{856,552,86,40},Run,0,"STOP"});}
  if(m==2&&!mais)for(int k=0;k<4;k++)v.push_back({{336+168*(k%2),424+76*(k/2),160,58},Moda,float(k),modas[k]});
  return v;}
 static constexpr const char* tipoLongo[3]={"Type A","Type B","Type C"};
 bool temMais()const{return nova()&&mode()!=1;}R maisBox()const{return {852,296,124,36};}
 R presetBox()const{return {330,12,220,34};}R abBox(int k)const{return {562+48*k,12,42,34};}R meterBox()const{return {664,8,312,42};}R visor()const{return {262,76,476,206};}
 R vuBox(int k)const{return mode()==0?R(262+242*k,76,234,206):R(262,76,234,206);}
 bool curvaNoVisor()const{return !nova()||mode()==2;}
 int paramAt(Point<int> q,R* r=nullptr)const{for(auto& k:pecas())if(k.campo().contains(q)||k.area().contains(q)){if(r)*r=k.campo();return k.id;}for(auto& k:teclas())if(k.r.contains(q))return k.id;return -1;}
 bool ehTecla(int i)const{return i==Match||i==Kind||i==Speed||i==Model||i>=Voicing&&i!=Side;}
 String hintAt(Point<int> q)const{auto u=[](const char*s){return String::fromUTF8(s);};
  if(presetBox().contains(q))return u("Presets\nPontos de partida por finalidade. \"Desfazer preset\" volta ao som anterior.");
  for(int k=0;k<2;k++)if(abBox(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(meterBox().contains(q))return u("Medidores\nPico de entrada e de saída em dBFS, com retenção de 1,5 s.");
  if(temMais()&&maisBox().contains(q))return u("More\nMostra os controles menos usados: entrada, saída e, no SoftTube, agudo, vazamento, oscilação, chiado e parada da fita.");
  if(visor().contains(q))return curvaNoVisor()?u("Curva da fita\nEntrada na horizontal, saída na vertical. Reta: limpo. Curvada: saturado."):mode()==1?u("VU e ação\nVU da saída (0 VU = -18 dBFS) e, ao lado, quanto o Dynamics e o Limiter seguram agora, em dB."):u("VU\nNível médio da saída em cada canal. 0 VU = -18 dBFS.");
  const int i=paramAt(q);if(i>=0){for(auto& k:teclas())if(k.r.contains(q))return explain(i)+"\n"+prisma::ui::usage(false);return explain(i)+"\n"+prisma::ui::usage(true);}return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void paint(Graphics& g)override{auto cronometro_=ritmo.mede();
  namespace A=prisma::analog;canvas(g,mint,W,H);
  auto txt=[&](const String& s,R r,float h,Colour c){prisma::ui::rotulo(g,s,r,h,c);};
  prismLogo(g,mint,21,10,290,"PRISMA    TAPE");prisma::ui::topo(g,presetBox(),presets.current,abBox(0),abBox(1),ab.onB);
  A::chip(g,meterBox().toFloat(),false,false);
  for(int k=0;k<2;k++){const float d=std::max(lv[2*k],lv[2*k+1]);hold[k].update(d);const int y=12+17*k;txt(k?"OUT":"IN",{670,y,36,16},11,grey);
   prisma::ui::meterBar(g,Rectangle<float>(710,y+2.f,204,12),d,hold[k].v,mint,false,48,false);txt(prisma::ui::dbText(d),{918,y,52,16},12,d>-.5f?prisma::tema::erro:ink);}
  A::bobina(g,140,179,98,gira);A::bobina(g,860,179,98,gira+.5f);
  const int m=mode();
  if(curvaNoVisor())pintaCurva(g);
  else if(m==0)for(int k=0;k<2;k++)A::vu(g,vuBox(k).toFloat(),vu[k],k?"R":"L");
  else{A::vu(g,vuBox(0).toFloat(),std::max(vu[0],vu[1]),"OUT");A::visor(g,{504.f,76.f,234.f,206.f});holdRed.update(red);holdLim.update(redL);
   for(int k=0;k<2;k++){const int y=100+88*k;const float d=k?redL:red;txt(k?"LIMITER":"DYNAMICS",{522,y,120,20},13,gold);txt(String(d,1)+" dB",{642,y,80,20},14,ink);prisma::ui::meterBar(g,Rectangle<float>(524,y+28.f,194,34),d,(k?holdLim:holdRed).v,gold,true,12);}}
  A::bandeja(g,{16.f,340.f,968.f,314.f},12,false);
  if(nova()&&m==0&&!mais){txt("COLOR TYPE",{430,374,516,22},15,ink);txt("TAPE SPEED",{430,498,516,22},15,ink);txt("STUDIO",{608,582,160,20},13,gold);}
  if(nova()&&m==2&&!mais)txt("MODE",{336,390,328,22},15,ink);
  for(auto& k:teclas())prisma::ui::tecla(g,k.r,k.s,k.v<0?val(k.id)>.5f:val(k.id)==k.v,k.r.getHeight()>50?16.f:k.id==Model?15.f:13.f);
  if(temMais())prisma::ui::tecla(g,maisBox(),mais?"Back":"More",mais,13);
  for(auto& k:pecas())prisma::ui::peca(g,k.titulo(),k.nome,float(k.x),float(k.y),float(k.r),fx.par[k.id]->convertTo0to1(val(k.id)),k.campo(),nova()&&k.id==Rec?(val(Rec)<=60?String("Fast"):val(Rec)>=560?String("Slow"):fmt(Rec,val(Rec))):mostra(k.id,val(k.id),nova()),k.r>60?16.f:14.f);
  prisma::ui::drawHint(g,hint,getLocalBounds(),mint);}
 void pintaCurva(Graphics& g){
  auto txt=[&](const String& s,R r,float h,Colour c){prisma::ui::rotulo(g,s,r,h,c);};
  prisma::analog::visor(g,visor().toFloat());const auto p0=raw();const Lei a=lei(p0.data());const Ajuste b=ajuste(p0.data());const Curva& cv=curva(corDe(p0.data()));const bool q=nova();
  const Rectangle<float> in(330,94,180,170);const float ent=dbgain(val(In));auto f=[&](float z){z*=ent;return q?z+cv.residuo(z*b.g)/b.g:a.topo(z+a.cor(z));};
  float top=1e-6f;for(int k=0;k<=40;k++)top=std::max(top,std::abs(f(-1+k/20.f)));
  g.setColour(prisma::ui::line);g.drawHorizontalLine(int(in.getCentreY()),in.getX(),in.getRight());g.drawVerticalLine(int(in.getCentreX()),in.getY(),in.getBottom());
  g.setColour(prisma::ui::muted.withAlpha(.6f));g.drawLine(in.getX(),in.getBottom(),in.getRight(),in.getY(),1.f);
  Path p;for(int k=0;k<=120;k++){const float z=-1+k/60.f,x=in.getX()+(z+1)*.5f*in.getWidth(),y=in.getCentreY()-f(z)/top*.5f*in.getHeight();if(!k)p.startNewSubPath(x,y);else p.lineTo(x,y);}
  g.setColour(mint.withAlpha(.25f));g.strokePath(p,PathStrokeType(5.f));g.setColour(mint);g.strokePath(p,PathStrokeType(1.8f));
  const int m=mode();static const int dono[]={Amount,Dens,Harm};
  txt(String(modelos[m]).toUpperCase(),{530,98,196,30},22,gold);
  txt(q?String(modas[int(val(Moda))]):m==0?"Type "+String(tipos[int(val(Kind))])+"   /   "+ips[int(val(Speed))]:m==1?String("Legacy"):fmt(Color,val(Color)),{530,130,196,22},14,grey);
  if(m==1){holdRed.update(red);txt("GR",{530,176,30,28},13,ink);prisma::ui::meterBar(g,Rectangle<float>(564,176,118,28),red,holdRed.v,gold,true,12);txt(String(red,1),{686,176,44,28},13,ink);}
  else{txt(fmt(dono[m],val(dono[m])),{530,176,196,40},28,mint.brighter(.45f));txt("AMOUNT",{530,216,196,20},12,grey);}}
 std::array<float,Count> raw()const{std::array<float,Count> p;for(int i=0;i<Count;i++)p[size_t(i)]=val(i);return p;}
 void mouseDown(const MouseEvent& e)override{
  finish(true);const auto q=e.getPosition();hint.clear();
  if(e.mods.isPopupMenu()){R r;const int i=paramAt(q,&r);if(i>=0)prisma::ui::controlMenu(this,fx.par[i],ehTecla(i)?std::function<void()>():[this,i,r]{number(i,r);});return;}
  if(presetBox().contains(q)){presets.menu(this,fx,presetList(),[]{});return;}
  for(int k=0;k<2;k++)if(abBox(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
  if(temMais()&&maisBox().contains(q)){mais=!mais;repaint();return;}
  for(auto& k:teclas())if(k.r.contains(q)){const int id=k.id;put(id,k.v<0?1-val(id):k.v);if(id==Model)mais=false;repaint();return;}
  for(auto& k:pecas())if(k.campo().contains(q)){number(k.id,k.campo());return;}
  const int i=paramAt(q);if(i<0)return;if(e.getNumberOfClicks()>1){put(i,spec[i].def);return;}
  drag=i;start=fx.par[i]->convertTo0to1(val(i));fx.par[i]->beginChangeGesture();}
 void mouseDrag(const MouseEvent& e)override{if(drag>=0)fx.par[drag]->setValueNotifyingHost(prisma::ui::arraste(e,start,false,225.f));}
 void mouseUp(const MouseEvent&)override{if(drag>=0)fx.par[drag]->endChangeGesture();drag=-1;}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{const int i=paramAt(e.getPosition());if(i>=0&&!ehTecla(i)&&w.deltaY!=0)put(i,val(i)+(w.deltaY>0?1:-1)*spec[i].step*(e.mods.isShiftDown()?1:5));}
};
AudioProcessorEditor* OxProcessor::createEditor(){return new prisma::ui::Janela(*this,new Panel(*this),larguraJanela);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
