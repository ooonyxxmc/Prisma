// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <complex>
#include "Engine.h"
#include "brand.h"
#include "painel.h"
#include "State.h"
using namespace juce;using namespace ox;using R=Rectangle<int>;
bool isDrive(int i){return (i>=First&&i<Inst&&(i-First)%Stride==Drive)||i==Inst+Push||i==Master+Push;}
float displayValue(int i,float x){return isDrive(i)?100.f*x/spec[i].hi:x;}
float rawValue(int i,float x){return isDrive(i)?x*spec[i].hi*.01f:x;}
String fmt(int i,float x){
 if(i>=Match)return x>.5f?"On":"Off";
 if(isDrive(i))return String(displayValue(i,x),1)+"%";
 int a=int(x);
 if(i==Type)return modes[a];if(i==Master+Kind)return kinds[a];if(i==Inst||i==Master)return speeds[a];
 if(i==Bands)return String(a);if(i>=Split&&i<First)return String(a)+" Hz";
 if(i>=First&&i<Inst){int k=(i-First)%Stride;
 if(k==Style)return styles[a];if(k==On)return a?"On":"Off";if(k==Freq)return String(a)+" Hz";}
 if(i==Master+Recovery)return String(a)+" ms";
 return spec[i].step<1?String(x,1)+" dB":String(a)+"%";
}
struct OxProcessor: AudioProcessor{
 // Trocar de modulo: o motor reserva aquece 10 ms com o modulo novo e cruza 20 ms com o atual. So nessa hora ha dois motores rodando.
 Engine pair[2];std::atomic<Engine*> live{&pair[0]};AudioParameterFloat* par[Count];std::vector<float> scratch[4];int type=-1,old=0,warm=0;float cross=1,rate=48000;
 OxProcessor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
 for(int i=0;i<Count;i++){auto s=spec[i];auto name=String(s.name);
 if(i>=First&&i<Inst)name="V"+String(1+(i-First)/Stride)+" "+name;
 if(i>=Split&&i<First)name+=" "+String(1+i-Split);
 if(i>=Inst&&i<Match)name=(i>=Master?"M ":"I ")+name;
 auto range=NormalisableRange<float>(s.lo,s.hi,isDrive(i)?0.f:s.step);if(i>=Split&&i<First)range.setSkewForCentre(900);
 addParameter(par[i]=new AudioParameterFloat(ParameterID("oxsat"+String(i),1),name,range,s.def,AudioParameterFloatAttributes().withStringFromValueFunction([i](float f,int){return fmt(i,f);}).withValueFromStringFunction([i](const String& t){const auto& q=spec[i];if(!isDrive(i)&&q.step>0){const int n=int(std::lround((q.hi-q.lo)/q.step))+1;for(int k=0;k<n&&k<4096;k++){const float v=std::min(q.hi,q.lo+float(k)*q.step);if(fmt(i,v).trim().equalsIgnoreCase(t.trim()))return v;}}return rawValue(i,t.replaceCharacter(44,46).getFloatValue());})));
 }}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 1;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));}void changeProgramName(int,const String&)override{}
 void prepareToPlay(double sr,int block)override{for(auto& e:pair)e.init(float(sr));live=&pair[0];rate=float(sr);type=-1;cross=1;warm=0;for(auto& s:scratch)s.assign(size_t(std::max(block,512)),0.f);setLatencySamples(24);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);
 ScopedNoDenormals guard;float v[Count];for(int i=0;i<Count;i++)v[i]=par[i]->get();
 if(isNonRealtime()||v[Type]!=0)live.load()->solo=-1;
 if(!b.getNumChannels())return;
 float* l=b.getWritePointer(0);float* r=b.getNumChannels()>1?b.getWritePointer(1):nullptr;const int n=b.getNumSamples();
 if(type<0)type=int(v[Type]);
 if(int(v[Type])!=type&&cross>=1&&!scratch[0].empty()){old=type;type=int(v[Type]);Engine& next=live==&pair[0]?pair[1]:pair[0];next.init(rate);warm=int(.01f*rate);cross=0;}
 if(cross>=1){live.load()->process(l,r,n,v);return;}
 Engine& next=live==&pair[0]?pair[1]:pair[0];float held[Count];std::copy(v,v+Count,held);held[Type]=float(old);const float step=1/(.02f*rate);
 for(int at=0;at<n;){const int k=std::min(n-at,int(scratch[0].size()));float *a=scratch[0].data(),*ar=scratch[1].data(),*c=scratch[2].data(),*cr=scratch[3].data();
  std::copy_n(l+at,k,a);std::copy_n(l+at,k,c);if(r){std::copy_n(r+at,k,ar);std::copy_n(r+at,k,cr);}
  live.load()->process(a,r?ar:nullptr,k,held);next.process(c,r?cr:nullptr,k,v);
  for(int i=0;i<k;i++){float w=0;if(warm>0)--warm;else{w=.5f-.5f*std::cos(3.1415927f*cross);cross=std::min(1.f,cross+step);}l[at+i]=a[i]+w*(c[i]-a[i]);if(r)r[at+i]=ar[i]+w*(cr[i]-ar[i]);}
  at+=k;}
 if(cross>=1){next.solo=int(live.load()->solo);live=&next;}}
 void getStateInformation(MemoryBlock& b)override{onyxstate::save(b,JucePlugin_PluginCode,par,BaseCount,Count);}
 void setStateInformation(const void* d,int n)override{onyxstate::load(d,n,JucePlugin_PluginCode,par,BaseCount,Count);}
 bool hasEditor()const override{return true;}AudioProcessorEditor*createEditor() override;
};
inline int V(int j,int k){return First+j*Stride+k;}
// Presets por finalidade: sugestoes de partida, a confirmar na escuta. Partem do padrao de fabrica.
const std::vector<prisma::ui::Preset>& presetList(){static const std::vector<prisma::ui::Preset> l={
 {"Produção","Voz quente","Warm Tube no corpo da voz, volume igual",{{Type,0},{V(0,Drive),5},{V(1,Style),6},{V(1,Drive),11},{Match,1}}},
 {"Produção","Voz com ar","brilho suave no agudo, sem aspereza",{{Type,0},{Air,35},{V(2,Style),9},{V(2,Drive),6},{Match,1}}},
 {"Produção","808","fita a 15 IPS com grave levantado",{{Type,1},{Inst+Speed,1},{Inst+Push,10},{Inst+Tape,60},{Inst+Bias,12},{Inst+Bass,1},{Inst+Roll,-1}}},
 {"Produção","Bateria","fita a 30 IPS, ataque preservado",{{Type,1},{Inst+Speed,2},{Inst+Push,7},{Inst+Tape,42},{Inst+Bias,-5},{Inst+Bass,.4f},{Inst+Roll,0}}},
 {"Produção","Teclas","fita lenta e macia",{{Type,1},{Inst+Speed,0},{Inst+Push,4},{Inst+Tape,36},{Inst+Bias,14},{Inst+Bass,0},{Inst+Roll,-1.5f}}},
 {"Produção","Fita gasta","7.5 IPS saturada e agudo caído (lo-fi)",{{Type,1},{Inst+Speed,0},{Inst+Push,14},{Inst+Tape,85},{Inst+Bias,20},{Inst+Bass,1.5f},{Inst+Roll,-4}}},
 {"Mixagem","Voz sutil","cor leve, 60% do sinal processado",{{Type,0},{Mix,60},{V(0,Drive),3},{V(1,Drive),5},{V(2,Drive),3},{Match,1}}},
 {"Mixagem","Baixo quente","Warm Tube no grave, médio quase limpo",{{Type,0},{V(0,Style),6},{V(0,Drive),9},{V(1,Style),4},{V(1,Drive),3},{V(2,Drive),2},{Match,1}}},
 {"Mixagem","Grupo de instrumentos","fita a 30 IPS, cor discreta",{{Type,1},{Inst+Speed,2},{Inst+Push,5},{Inst+Tape,30},{Inst+Bias,0},{Inst+Bass,.3f},{Inst+Roll,0},{Match,1}}},
 {"Masterização","Master transparente","30 IPS, pouca cola, volume igual",{{Type,2},{Master+Speed,2},{Master+Push,3},{Master+Tape,15},{Master+Glue,10},{Master+Kind,2},{Master+Harm,10},{Match,1}}},
 {"Masterização","Master analógico","15 IPS, harmônicos pares e cola média",{{Type,2},{Master+Speed,1},{Master+Push,5},{Master+Tape,28},{Master+Glue,25},{Master+Kind,0},{Master+Harm,22},{Match,1}}},
 {"Masterização","Master com cola","mais cola e recuperação rápida",{{Type,2},{Master+Speed,1},{Master+Push,4},{Master+Tape,23},{Master+Glue,40},{Master+Recovery,120},{Master+Harm,18},{Match,1}}},
};return l;}
// Explicacao de cada parametro (primeira linha: titulo).
String explain(int i){
 auto u=[](const char*s){return String::fromUTF8(s);};
 if(i>=First&&i<Inst){const int k=(i-First)%Stride,j=(i-First)/Stride;const String b=u("  ·  banda ")+String(j+1);
  switch(k){
  case Style:return u("Estilo")+b+u("\nO tipo de cor: fita, válvula ou saturação. Warm Tube é a válvula quente aprovada.");
  case Drive:return u("Drive")+b+u("\nQuanto a banda satura. Mais drive: mais harmônicos e compressão natural.");
  case Dyn:return u("Dinâmica")+b+u("\nPositivo: os trechos fortes saturam menos (picos mais limpos). Negativo: os trechos fracos saturam menos, e a cor aparece quando o sinal cresce.");
  case Blend:return u("Mix da banda")+b+u("\nProporção do sinal saturado nesta banda.");
  case Level:return u("Volume da banda")+b+u("\nGanho da banda depois da saturação.");
  case Pan:return u("Pan da banda")+b+u("\nPosição estéreo desta banda.");
  case On:return u("Banda ativa")+b+u("\nDesligada, a banda passa sem cor.");
  default:return u("Parâmetro antigo")+b+u("\nUsado só por projetos antigos; Reset voz desliga.");}}
 const bool m=i>=Master;const int k=i-(m?Master:Inst);
 if(i>=Inst&&i<Match)switch(k){
  case Speed:return u("Velocidade da fita\n7.5 IPS: mais grave e mais cor. 30 IPS: mais limpo e com agudo aberto.");
  case Push:return u("Drive\nQuanto o sinal empurra a fita: mais drive, mais saturação.");
  case Tape:return u("Fita\nQuantidade de saturação de fita (harmônicos ímpares, compressão suave).");
  case Bias:return u("Bias\nEquilíbrio dos harmônicos pares: muda o calor e o corpo da fita.");
  case Bass:return u("Grave\nRealce de grave da cabeça de fita, em dB.");
  case Roll:return u("Agudo\nCorte ou realce do agudo depois da fita, em dB.");
  case Glue:return u("Cola\nCompressão suave de master. O medidor GLUE mostra quanto reduz.");
  case Recovery:return u("Recuperação\nTempo de volta da cola, em ms. Menor: mais solto e pulsante.");
  case Kind:return u("Cor dos harmônicos\nEven: pares (quente). Odd: ímpares (presença). Blend: os dois.");
  case Harm:return u("Harmônicos\nQuantidade extra de harmônicos na cor escolhida.");}
 switch(i){
  case In:return u("Entrada\nGanho antes da saturação: mais entrada, mais cor.");
  case Mix:return u("Mix geral\nProporção entre o sinal original e o processado.");
  case Out:return u("Saída\nGanho final, depois de tudo.");
  case Air:return u("Air\nBrilho no agudo, que se reduz sozinho nos picos de agudo para não ficar áspero.");
  case Match:return u("Volume igual\nCompensa o volume para comparar só a cor, sem o efeito de 'mais alto parece melhor'.");
  case Soft:return u("Drive suave\nO começo do drive satura até 8 dB menos; no máximo nada muda.");
  case Type:return u("Módulo\nVoz (multibanda), Instrumentos (fita) ou Master (fita, cola e harmônicos).");
  case Bands:return u("Bandas\nQuantas regiões de frequência o modo Voz usa (1 a 6).");}
 if(i>=Split&&i<First)return u("Corte ")+String(i-Split+1)+u("\nFrequência que separa duas bandas no modo Voz.");
 return String(spec[i].name)+"\n";}
struct Panel: AudioProcessorEditor,private Timer{
 OxProcessor& fx;int band=1,drag=-1,edit=-1,mark=0;bool chip=false;float start=0;TextEditor field;
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold outHold,glueHold;Band shape;
 // v10.2: paleta do tema (mint = acento Violeta, gold = Lavanda; onlit = texto sobre tecla acesa)
 Colour bg=prisma::tema::vazio,panel=prisma::tema::chassi,ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco,dark=prisma::tema::vazio,onlit=prisma::tema::texto;
 float mag[242]={};
 float val(int i)const{return fx.par[i]->get();}int mode()const{return int(val(Type));}int count()const{return int(val(Bands));}int id()const{return First+std::min(band,count()-1)*Stride;}
 Panel(OxProcessor&p):AudioProcessorEditor(p),fx(p){setSize(1000,598);startTimerHz(16);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(9,"0123456789.,-");field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};}
 ~Panel()override{fx.live.load()->solo=-1;finish(false);if(drag>=0)fx.par[drag]->endChangeGesture();}
 void put(int i,float x){auto*p=fx.par[i];p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(jlimit(spec[i].lo,spec[i].hi,x)));p->endChangeGesture();}
 void finish(bool ok){int i=edit;if(i<0)return;edit=-1;String s=field.getText().replaceCharacter(',','.');field.setVisible(false);if(ok&&s.containsAnyOf("0123456789"))put(i,rawValue(i,s.getFloatValue()));}
 void number(int i,R r){edit=i;field.setBounds(r);field.setText(String(displayValue(i,val(i)),spec[i].step<1?1:0));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 int at(float f)const{return 24+int(952*logf(f/20)/logf(1000));}
 float hz(int x)const{return 20*powf(1000,(x-24)/952.f);}
 int edge(int j)const{return !j?24:j>=count()?976:at(val(Split+j-1));}
 void splitBand(int x){
 int n=count();if(n>=6)return;int j=0;while(j<n-1&&x>=edge(j+1))j++;
 if(x-edge(j)<30||edge(j+1)-x<30)return;
 for(int k=n-1;k>j;k--)put(Split+k,val(Split+k-1));
 for(int k=n;k>j;k--)for(int m=0;m<Stride;m++)put(First+k*Stride+m,val(First+(k-1)*Stride+m));
 put(First+(j+1)*Stride+Blend,100);put(Split+j,hz(x));put(Bands,n+1);band=j+1;mark=0;const int s=fx.live.load()->solo;if(s>j)fx.live.load()->solo=s+1;
 }
 void removeBand(){int n=count();if(n==1)return;
 for(int j=std::max(0,band-1);j<n-2;j++)put(Split+j,val(Split+j+1));
 for(int j=band;j<n-1;j++)for(int k=0;k<Stride;k++)put(First+j*Stride+k,val(First+(j+1)*Stride+k));
 put(Bands,n-1);const int s=fx.live.load()->solo;if(s==band)fx.live.load()->solo=-1;else if(s>band)fx.live.load()->solo=s-1;band=std::max(0,band-1);mark=0;}
 // Onde + Banda divide: o ponto clicado na regiao ou, sem ele, o meio. -1 quando nao cabe.
 int splitAt()const{const int a=edge(band),b=edge(band+1);if(count()>=6||b-a<60)return -1;return mark>=a+30&&mark<=b-30?mark:(a+b)/2;}
 R addChip()const{return {jlimit(28,654,(edge(band)+edge(band+1))/2-159),203,150,24};}R dropChip()const{return addChip().translated(156,0).withWidth(162);}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
 if(!isShowing())return;
#endif
band=std::min(band,count()-1);
 if(!mode()){
 std::complex<float> a[2048];int pos=fx.live.load()->cursor.load();
 for(int i=0,j=0;i<2048;i++){
 a[j]=fx.live.load()->scope[(pos+i)&2047].load()*(.5f-.5f*cosf(6.2831853f*i/2048));int bit=1024;while(bit&&(j&bit)){j^=bit;bit>>=1;}j^=bit;}
 for(int m=2;m<=2048;m*=2){auto z=std::polar(1.f,-6.2831853f/m);for(int j=0;j<2048;j+=m){std::complex<float>w=1;for(int k=0;k<m/2;k++){auto t=a[j+k+m/2]*w,u=a[j+k];a[j+k]=u+t;a[j+k+m/2]=u-t;w*=z;}}}
 for(int i=0;i<=238;i++){float f=hz(24+i*4)*2048/fx.live.load()->sampleRate.load();float peak=0;for(int j=std::max(1,int(f));j<=std::min(1023,int(f*1.03f)+1);j++)peak=std::max(peak,std::abs(a[j])/512);
 mag[i]=std::max(mag[i]*.87f,jlimit(0.f,1.f,1+Decibels::gainToDecibels(peak)/78));}
 }if(ritmo.pede(prisma::ui::estado(*this,{double(band),double(mode())}),fx.atividade.recente()))repaint();}
 int control(int k)const{
 int v[]={Drive,Dyn,Blend,Level,Pan};
 int ins[]={Push,Tape,Bias,Bass,Roll};
 int mas[]={Push,Tape,Bias,Bass,Roll,Glue,Recovery,Harm};
 return mode()==0?id()+v[k]:mode()==1?Inst+ins[k]:Master+mas[k];}
 int knobs()const{return mode()==2?8:5;}
 R knob(int k)const{if(!mode())return {k<2?30+126*k:416+184*(k-2),377,k<2?126:184,110};int w=952/knobs();return {24+w*k,359,w,126};}
 // Curva de transferencia da banda selecionada (modo Voz), ao lado de Drive e Dinamica.
 R curveBox()const{return {284,359,104,126};}
 R presetBox()const{return {364,18,136,39};}
 R abBox(int k)const{return {24+40*k,561,36,26};}
 R outMeter()const{return {712,561,262,28};}
 // Parametro sob o ponto (knobs, linha de baixo e chaves); -1 se nenhum. r recebe a area de digitacao.
 int paramAt(Point<int> q,R* r=nullptr){
  for(int k=0;k<knobs();k++)if(knob(k).contains(q)){if(r)*r=knob(k).reduced(9,0).withY(mode()?455:461).withHeight(30);return control(k);}
  for(int k=0;k<(mode()?3:4);k++)if(bottom(k).contains(q)){if(r)*r=bottom(k);return bottomID(k);}
  if(equalBox().contains(q))return Match;if(softBox().contains(q))return Soft;return -1;}
 String hintAt(Point<int> q){
  auto u=[](const char*s){return String::fromUTF8(s);};
  if(presetBox().contains(q))return u("Presets\nPontos de partida por finalidade: produção, mixagem e masterização. \"Desfazer preset\" volta ao som anterior.");
  for(int k=0;k<2;k++)if(abBox(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(outMeter().contains(q))return u("Saída\nPico do sinal de saída em dBFS, com retenção de 1,5 s. Vermelho: acima de -0,5 dB.");
  for(int i=0;i<3;i++)if(tab(i).contains(q))return i==0?u("Voz\nSaturação multibanda: até 6 bandas, cada uma com estilo, drive e dinâmica."):i==1?u("Instrumentos\nFita para 808, bateria e teclas: velocidade, drive, bias e tom."):u("Master\nFita, cola e harmônicos para o barramento master.");
  if(!mode()&&R(24,76,952,207).contains(q)){
   if(addChip().contains(q))return u("+ Banda\nDivide a região selecionada no ponto marcado (linha tracejada) ou no meio.");
   if(dropChip().contains(q))return u("- Banda\nRemove a banda selecionada; a vizinha assume a região.");
   for(int i=1;i<count();i++)if(abs(q.x-edge(i))<10)return u("Corte entre bandas\nArraste para mover a frequência. Os cortes não se cruzam.");
   int j=0;while(j<count()-1&&q.x>=edge(j+1))j++;
   return u("Banda ")+String(j+1)+u("  ·  ")+styles[int(val(V(j,Style)))]+u("\nClique para selecionar; duplo clique divide neste ponto. A barra fina mostra o nível que entra na banda.");}
  if(!mode()&&curveBox().contains(q))return u("Curva da banda\nComo a banda selecionada dobra o sinal com o estilo e o drive atuais. Reta: limpo; curvada: saturado.");
  for(int i=0;i<options();i++)if(option(i).contains(q)){
   if(!mode())return i==0?u("Estilo da banda\nEscolha entre fita, válvula e saturação."):i==1?u("Solo\nOuve só esta banda enquanto ajusta. Não vale no render offline."):i==2?u("Ativa / Bypass\nLiga ou desliga a cor desta banda."):u("Reset voz\nVolta todas as bandas e cortes ao padrão.");
   if(i<3)return explain(mode()==1?Inst:Master);
   return mode()==2?explain(Master+Kind):u("Ajuste rápido\nCarrega velocidade, drive, fita, bias e tom típicos de ")+(i==3?"808":i==4?"bateria":"teclas")+u(". Os mesmos estão em Presets › Produção.");}
  if(mode()&&R(240,140,520,100).contains(q))return u("Medidores\nOUT: pico da saída em dBFS. GLUE (Master): redução da cola em dB.");
  R r;const int i=paramAt(q,&r);
  if(i>=0)return explain(i)+"\n"+prisma::ui::usage(i!=Match&&i!=Soft);
  return {};}
 void mouseMove(const MouseEvent& e)override{hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void drawCurve(Graphics& g){
  const R box=curveBox();prisma::ui::card(g,box,6,0);
  const int j=std::min(band,count()-1),a=V(j,0);const int s=int(val(a+Style));
  shape.drive=dbgain(ease(val(a+Drive),spec[a+Drive].hi,val(Soft)));
  auto out=[&](float z){return shape.bend(s,z)+z;};
  float top=1e-6f;for(int k=0;k<=40;k++)top=std::max(top,std::abs(out(-1+k/20.f)));
  g.setColour(prisma::ui::dim);g.setFont(Font(11.f,Font::bold));prisma::ui::texto(g,"CURVA  "+String(j+1),box.withHeight(18).translated(0,3),Justification::centred,prisma::ui::dim);
  const auto in=box.reduced(10).withTrimmedTop(14).toFloat();
  g.setColour(prisma::ui::line);g.drawHorizontalLine(int(in.getCentreY()),in.getX(),in.getRight());g.drawVerticalLine(int(in.getCentreX()),in.getY(),in.getBottom());
  g.setColour(prisma::ui::muted.withAlpha(.6f));g.drawLine(in.getX(),in.getBottom(),in.getRight(),in.getY(),1.f);
  Path p;for(int k=0;k<=80;k++){const float z=-1+k/40.f,y=out(z)/top;const float px=in.getX()+(z+1)*.5f*in.getWidth(),py=in.getCentreY()-y*.5f*in.getHeight();if(!k)p.startNewSubPath(px,py);else p.lineTo(px,py);}
  g.setColour(mint.withAlpha(.25f));g.strokePath(p,PathStrokeType(5.f));g.setColour(mint);g.strokePath(p,PathStrokeType(1.8f));}
 R bottom(int i){return {26+190*i,504,180,48};}
 int bottomID(int j){int ids[]={In,Mix,Out,Air};return ids[j];}
 R equalBox(){return {786,504,188,23};}R softBox(){return {786,529,188,23};}
 R tab(int i){return {510+157*i,18,150,39};}
 R option(int i){if(!mode())return {25+i*239,299,233,39};return {25+i*157,299,150,39};}int options(){return mode()?6:4;}
 void paint(Graphics&g)override{auto cronometro_=ritmo.mede();
 canvas(g,mint,getWidth(),getHeight());
 auto box=[&](R r,Colour c,float rad=7){prisma::ui::boxAuto(g,r,c,rad,{mint,gold},panel,dark);};
 auto txt=[&](String s,R r,float h,Colour c){g.setColour(c);g.setFont(Font(h,Font::bold));prisma::ui::texto(g,s,r,Justification::centred,c,.78f);};
 prism(g,mint,21,17,330,"PRISMA    SATURATION / TAPE");
 {const R r=presetBox();box(r,panel);txt(presets.label(),r.withTrimmedRight(22).withTrimmedLeft(8),14,presets.current.isEmpty()?ink:mint);
  Path tri;const float x=float(r.getRight()-18),y=float(r.getCentreY());tri.addTriangle(x-5,y-3,x+5,y-3,x,y+3);g.setColour(grey);g.fillPath(tri);}
 for(int i=0;i<3;i++){box(tab(i),mode()==i?mint:panel);txt(modes[i],tab(i),16,mode()==i?onlit:grey);}
 box({24,76,952,207},prisma::tema::neutro(0xff101726));
 if(!mode()){
 for(int i=0;i<count();i++){int left=edge(i),w=edge(i+1)-left;
 if(w<=0)continue;
 box({left,76,w,207},i==band?mint.withAlpha(.14f):prisma::tema::ativo.withAlpha((juce::uint8)0x12),2);
 if(w>=74)txt(String(i+1)+"   "+styles[int(val(First+i*Stride+Style))],{left+3,83,w-6,23},14,i==band?mint:ink);
 else txt(String(i+1),{left,83,w,23},13,mint);
 if(w>38){const String valor=fmt(First+i*Stride+Drive,val(First+i*Stride+Drive)),nome="Drive  "+valor; // banda estreita: so o valor
  const Font fd(13,Font::bold);const String s=fd.getStringWidthFloat(nome)*.9f<=float(w-6)?nome:valor;
  if(fd.getStringWidthFloat(s)*.9f<=float(w-6))txt(s,{left+3,107,w-6,18},13,gold);
  // nivel que entra na banda, de -48 a 0 dBFS
  const float a=jlimit(0.f,1.f,(prisma::ui::toDb(fx.live.load()->meters[i].load())+48)/48);
  g.setColour(prisma::tema::neutro(0xff070a10));g.fillRoundedRectangle(float(left+8),126.f,float(w-16),4.f,2.f);
  if(a>0){g.setColour(i==band?mint:gold.withAlpha(.75f));g.fillRoundedRectangle(float(left+8),126.f,(w-16)*a,4.f,2.f);}}}
 for(int f:{20,50,100,200,500,1000,2000,5000,10000,20000}){int x=at(f);g.setColour(prisma::tema::aro.withAlpha((juce::uint8)0x33));g.drawVerticalLine(x,131,254);const bool end=f==20||f==20000;txt((end?String(20):f>=1000?String(f/1000)+"k":String(f))+(end?f==20?" Hz":" kHz":""),end?R(f==20?26:930,255,44,20):R(x-18,255,36,20),12,end?ink:grey);}
 if(edge(1)>=130)txt(pt("inclui 0–20 Hz"),{28,235,96,17},11,grey);
 Path path;path.startNewSubPath(24,251);for(int i=0;i<=238;i++)path.lineTo(24+i*4,251-mag[i]*119);
 g.setColour(mint);g.strokePath(path,PathStrokeType(1.6f));path.lineTo(976,251);path.closeSubPath();g.setColour(mint.withAlpha(.16f));g.fillPath(path);
 for(int i=1;i<count();i++){int x=edge(i);g.setColour(gold);g.drawVerticalLine(x,77,281);box({x-6,162,12,34},gold,5);}
 {// rotulos das divisoes: dentro da moldura e sem sobrepor. Apertados, ficam curtos ("8.5k"); sem espaco, ficam os da
  // banda escolhida e os que cabem. So desenho: o clique continua pela posicao da divisao.
  const int n=count()-1;std::vector<R> rs;
  auto monta=[&](int lw){rs.clear();for(int i=1;i<=n;i++)rs.push_back(R(jlimit(26,974-lw,edge(i)-lw/2),132,lw,24));};
  auto cruza=[&]{for(size_t i=1;i<rs.size();i++)if(rs[i].getX()<rs[i-1].getRight()+2)return true;return false;};
  monta(72);const bool curto=cruza();if(curto)monta(44);
  std::vector<R> feitos;auto livre=[&](R r){for(auto& q:feitos)if(r.getX()<q.getRight()+2&&q.getX()<r.getRight()+2)return false;return true;};
  auto rotulo=[&](int i){const R r=rs[size_t(i-1)];if(!livre(r))return;feitos.push_back(r);const float f=val(Split+i-1);
   box(r,dark);txt(curto?(f>=1000?String(f/1000.f,f>=10000?0:1)+"k":String(int(f))):fmt(Split+i-1,f),r,13,gold);};
  for(int i=1;i<=n;i++)if(i==band||i==band+1)rotulo(i);
  for(int i=1;i<=n;i++)if(i!=band&&i!=band+1)rotulo(i);}
 String opts[]={String(styles[int(val(id()))])+"  +","Solo",val(id()+On)?"Ativa":"Bypass","Reset voz"};
 for(int i=0;i<4;i++){bool sel=i==0||i==1&&fx.live.load()->solo==band||i==2&&val(id()+On);box(option(i),sel?i==1?gold:mint:panel);txt(opts[i],option(i),14,sel?onlit:ink);}
 const int cut=splitAt();if(cut>0){g.setColour(mint.withAlpha(.55f));for(int y=131;y<200;y+=9)g.fillRect(cut,y,1,5);}
 const bool more=cut>0,less=count()>1;
 for(auto r:{addChip(),dropChip()}){box(r,dark,5);g.setColour((r==addChip()?more:less)?mint:panel);g.drawRoundedRectangle(r.toFloat().reduced(.5f),5,1);}
 txt(more?"+ Banda em "+fmt(Split,hz(cut)):count()>=6?pt("+ Banda (máximo 6)"):pt("+ Banda (sem espaço)"),addChip(),13,more?ink:grey);
 txt(less?"- Banda (vai para "+String(band?band:2)+")":String("- Banda"),dropChip(),13,less?ink:grey);
 }else{
 for(int i:{0,1})prisma::analog::bobina(g,137.f+726*i,179.f,82.f,-1.5707963f+i*.5f);
 txt(mode()==1?"TAPE    /    INSTRUMENTOS":"TAPE    /    MASTER",{260,100,480,35},21,gold);
 for(int i=0;i<mode();i++){float d=Decibels::gainToDecibels(i?1-fx.live.load()->reduction.load():fx.live.load()->peak.load(),-90.f);txt(i?"GLUE":"OUT",{240,149+i*48,70,22},14,ink);
  if(i)prisma::ui::meterBar(g,juce::Rectangle<float>(319,150+48.f,336,26),-d,glueHold.update(-d),gold,true,12);
  else prisma::ui::meterBar(g,juce::Rectangle<float>(319,150,336,26),d,outHold.v,mint,false,48);
  txt(i?(d>-.05f?String("0.0 dB"):String(-d,1)+" dB"):d<=-90?"--":String(d,1)+" dBFS",{663,147+i*48,94,24},15,!i&&d>-.5f?prisma::tema::erro:ink);}
 if(mode()==1)txt(String::fromUTF8("Velocidade   /   Saturação   /   Timbre"),{250,200,500,32},16,grey);
 for(int j=0;j<6;j++){bool active=j<3?int(val(mode()==1?Inst:Master))==j:mode()==2&&int(val(Master+Kind))==j-3;
 box(option(j),active?j<3?mint:gold:panel);
 const char* presets[]={"808","Bateria","Teclas"};
 txt(j<3?speeds[j]:mode()==2?kinds[j-3]:presets[j-3],option(j),15,active?onlit:ink);}
 }
 if(mode())box({24,351,952,140},panel);
 else{
 box({24,351,370,140},panel);box({406,351,570,140},panel);
 txt(String::fromUTF8("SATURAÇÃO"),{24,353,370,22},14,mint);
 txt("BANDA  "+String(std::min(band+1,count())),{406,353,570,22},14,gold);
 }
 for(int k=0;k<knobs();k++){
 int i=control(k);auto r=knob(k);float x=r.getCentreX(),y=mode()?421:430;auto col=!mode()?(k<2?mint:gold):(k==0||k==knobs()-1?gold:mint);
 txt(!mode()&&k==3?"VOLUME DA BANDA":String(spec[i].name).toUpperCase(),r.withHeight(20),14,ink);
 float angle=-2.38f+4.76f*fx.par[i]->convertTo0to1(val(i));
 auto arc=[&](float a,float b,Colour c){Path p;p.addCentredArc(x,y,mode()?33:29,mode()?33:29,0,a,b,true);g.setColour(c);g.strokePath(p,PathStrokeType(3.4f,PathStrokeType::curved,PathStrokeType::rounded));};
 (void)arc;(void)angle;const float rr=mode()?33.f:29.f;prisma::ui::knob(g,x,y,rr,rr-5,fx.par[i]->convertTo0to1(val(i)),col,spec[i].lo<0?.5f:0.f,3.6f);
 txt(fmt(i,val(i)),r.withY(mode()?458:465).withHeight(23),16,col);}
 if(!mode())drawCurve(g);
 for(int j=0;j<(mode()?3:4);j++){int i=bottomID(j);box(bottom(j),panel);txt((i==Mix?String("MIX GERAL"):String(spec[i].name).toUpperCase())+"    "+fmt(i,val(i)),bottom(j),16,j==3?mint:ink);}
 box(equalBox(),val(Match)>.5f?mint:panel);txt(String("VOLUME IGUAL    ")+(val(Match)>.5f?"On":"Off"),equalBox(),14,val(Match)>.5f?onlit:ink);
 box(softBox(),val(Soft)>.5f?mint:panel);txt(String("DRIVE SUAVE    ")+(val(Soft)>.5f?"On":"Off"),softBox(),14,val(Soft)>.5f?onlit:ink);
 bool hidden=false;if(!mode())for(int j=0;j<count();j++)hidden|=val(First+j*Stride+Feed)>0||val(First+j*Stride+Tilt)!=0;
 for(int k=0;k<2;k++){const bool lit=ab.onB==(k==1);box(abBox(k),lit?mint:panel,6);txt(k?"B":"A",abBox(k),14,lit?onlit:grey);}
 const R help(110,556,540,35);
 if(hidden)txt("Projeto antigo com Feedback ou Tone ativos   /   Reset voz desliga",help,13,gold);else
 txt(String::fromUTF8(mode()?"Passe o mouse para ver o que cada controle faz   /   Botão direito: digitar ou padrão":"Clique numa região para editar a banda   /   Arraste os cortes   /   Passe o mouse para ver dicas"),help,13,grey);
 {const float d=prisma::ui::toDb(fx.live.load()->peak.load());outHold.update(d);
  txt(String::fromUTF8("SAÍDA"),{652,559,56,15},11,grey);txt(prisma::ui::dbText(d),{652,573,56,16},13,d>-.5f?prisma::tema::erro:ink);
  prisma::ui::meterBar(g,outMeter().toFloat(),d,outHold.v,mint,false,48);}
 prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
 }
 void mouseDown(const MouseEvent&e)override{
 finish(true);auto q=e.getPosition();hint.clear();
 if(e.mods.isPopupMenu()){R r;const int i=paramAt(q,&r);if(i>=0)prisma::ui::controlMenu(this,fx.par[i],i==Match||i==Soft?std::function<void()>():[this,i,r]{number(i,r);});return;}
 if(presetBox().contains(q)){presets.menu(this,fx,presetList(),[this]{band=std::min(band,count()-1);mark=0;fx.live.load()->solo=-1;});return;}
 for(int k=0;k<2;k++)if(abBox(k).contains(q)){if(ab.onB!=(k==1)){ab.toggle(fx);band=std::min(band,count()-1);mark=0;}return;}
 for(int i=0;i<3;i++)if(tab(i).contains(q)){fx.live.load()->solo=-1;put(Type,i);return;}
 if(!mode()&&R(24,76,952,207).contains(q)){
 // O segundo clique de um duplo clique so vale como botao se o primeiro tambem foi: os botoes mudam de lugar com a selecao.
 const bool on=addChip().contains(q)||dropChip().contains(q);if(e.getNumberOfClicks()<2)chip=on;
 if(chip){if(!on)return;if(addChip().contains(q)){const int x=splitAt();if(x>0)splitBand(x);}else removeBand();return;}
 for(int i=1;i<count();i++)if(abs(q.x-edge(i))<10){drag=Split+i-1;fx.par[drag]->beginChangeGesture();return;}
 if(e.getNumberOfClicks()>1){splitBand(q.x);return;}
 band=0;while(band<count()-1&&q.x>=edge(band+1))band++;mark=q.x;if(fx.live.load()->solo>=0)fx.live.load()->solo=band;return;}
 for(int i=0;i<options();i++)if(option(i).contains(q)){
 if(mode()){
 if(i<3)put(mode()==1?Inst:Master,i);
 else if(mode()==2)put(Master+Kind,i-3);
 else{float preset[][6]={{1,10,60,12,1,-1},{2,7,42,-5,.4,0},{0,4,36,14,0,-1.5}};for(int j=0;j<6;j++)put(Inst+j,preset[i-3][j]);}
 return;}
 if(i==0){PopupMenu m;const char* heads[]={"Fita  ·  compressão suave e grave","Válvula  ·  harmônicos pares, calor","Saturação  ·  cor moderna e direta"};
 for(int k=0;k<11;k++){if(k==0||k==4||k==8)m.addSectionHeader(String::fromUTF8(heads[k<4?0:k<8?1:2]));m.addItem(k+1,styles[k],true,int(val(id()))==k);}
 m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[s=Component::SafePointer<Panel>(this),a=id()](int k){if(s&&k)s->put(a,k-1);});}
 if(i==1)fx.live.load()->solo=fx.live.load()->solo==band?-1:band;
 if(i==2)put(id()+On,1-val(id()+On));
 if(i==3){for(int k=Air;k<Inst;k++)put(k,spec[k].def);band=1;mark=0;fx.live.load()->solo=-1;}return;}
 if(equalBox().contains(q)){put(Match,1-val(Match));return;}if(softBox().contains(q)){put(Soft,1-val(Soft));return;}
 int i=-1;
 for(int k=0;k<knobs();k++)if(knob(k).contains(q)){i=control(k);if(q.y>=(mode()?456:463)){number(i,knob(k).reduced(9,0).withY(mode()?455:461).withHeight(30));return;}}
 for(int k=0;k<(mode()?3:4);k++)if(bottom(k).contains(q)){i=bottomID(k);if(q.x>bottom(k).getCentreX()){number(i,bottom(k));return;}}
 if(i<0)return;if(e.getNumberOfClicks()>1){put(i,spec[i].def);return;}
 drag=i;start=fx.par[i]->convertTo0to1(val(i));fx.par[i]->beginChangeGesture();}
 void mouseDrag(const MouseEvent&e)override{
 if(drag<0)return;float f=start-e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1150.f:225.f);
 if(drag>=Split&&drag<First){int j=drag-Split;int a=edge(j)+30,b=edge(j+2)-30;
 if(a>b)return;f=fx.par[drag]->convertTo0to1(hz(jlimit(a,b,e.getPosition().x)));}
 fx.par[drag]->setValueNotifyingHost(jlimit(0.f,1.f,f));}
 void mouseUp(const MouseEvent&)override{if(drag>=0)fx.par[drag]->endChangeGesture();drag=-1;}
};
AudioProcessorEditor*OxProcessor::createEditor(){return new Panel(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new OxProcessor();}
