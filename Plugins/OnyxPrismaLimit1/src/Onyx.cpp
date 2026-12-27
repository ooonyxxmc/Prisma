// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "brand.h"
#include "painel.h"
#include "desvio.h"
#include "texto.h"
using namespace juce;
using namespace ox;
using Marks=std::array<String,49>;
static XmlElement markXML(const Marks& a){
 XmlElement root("OnyxLines");for(int i=0;i<=48;i++)if(a[i].isNotEmpty())root.setAttribute("d"+String(i),a[i]);return root;
}
static Marks readLines(const XmlElement& root){
 Marks a;for(int i=0;i<=48;i++)a[i]=root.getStringAttribute("d"+String(i)).substring(0,22);return a;
}
struct Processor:AudioProcessor{
 Engine engine;AudioParameterFloat* par[N]={};CriticalSection lock;Marks marks;
 Processor():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)){
 for(int i=0;i<N;i++){if(solo&&i!=Clip&&i!=Drive&&i!=Threshold&&i!=Curve&&i!=OS&&i!=Protect&&(i<NodeA||i>Route)&&i!=Voicing)continue;auto s=spec[i];
 auto fmt=[i](float f,int)->String{int a=int(f);if(i==Route)return routing[a];if(i==Dither)return depths[a];if(i==Curve)return curves[a];if(i==Style)return styles[a];if(i==OS)return String(1<<a)+"x";if(i==Voicing)return a?"2.2":"Legacy";if(i==TP||i==Clip||i==More||i==Pure)return a?"On":"Off";return spec[i].step<1?String(f,1):String(a);};
 addParameter(par[i]=new AudioParameterFloat(ParameterID("limit"+String(i),1),s.name,NormalisableRange<float>(s.min,s.max,s.step),s.init,AudioParameterFloatAttributes().withStringFromValueFunction(fmt).withValueFromStringFunction(prisma::textoParaValor(s.min,s.max,s.step,fmt))));
 }}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return .03;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;} int getCurrentProgram()override{return 0;} void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));} void changeProgramName(int,const String&)override{}
 prisma::Desvio desvio;
 void prepareToPlay(double sr,int bloco)override{desvio.prepara(sr,bloco);engine.init(float(sr));setLatencySamples(engine.latency);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlockBypassed(AudioBuffer<float>& b,MidiBuffer& m)override{desvio.desligado(b,getLatencySamples(),[&]{processBlock(b,m);});}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);prisma::Desvio::Passagem passa_(desvio,b,getLatencySamples());
 ScopedNoDenormals guard;float v[N];for(int i=0;i<N;i++)v[i]=par[i]?par[i]->get():spec[i].init;
 if(isNonRealtime()){engine.stopListening();}
 if(b.getNumChannels())engine.process(b.getWritePointer(0),b.getNumChannels()>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v);
 }
 Marks lines(){ScopedLock guard(lock);return marks;}
 void updateLines(Marks a){{ScopedLock guard(lock);marks=a;}updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));}
 void getStateInformation(MemoryBlock& b)override{auto root=markXML(lines());for(int i=0;i<N;i++)if(par[i])root.setAttribute("p"+String(i),double(par[i]->get()));copyXmlToBinary(root,b);}
 void setStateInformation(const void* d,int n)override{auto root=getXmlFromBinary(d,n);if(!root||!root->hasTagName("OnyxLines"))return;
 for(int i=0;i<N;i++){if(!par[i])continue;auto v=float(root->getDoubleAttribute("p"+String(i),legacy(i)));if(std::isfinite(v))par[i]->setValueNotifyingHost(par[i]->convertTo0to1(v));}
 ScopedLock guard(lock);marks=readLines(*root);}
 bool hasEditor()const override{return true;} AudioProcessorEditor* createEditor()override;
};
using Rect=Rectangle<int>;
struct Board:Component,private Timer{
 Processor& fx; Meter& meter;TextEditor editor;std::unique_ptr<FileChooser> chooser;
 int edit=-1,drag=-1,hover=-1,from=-1;float start=0;bool frozen=false,opened=solo,lineDrag=false;
 std::array<float,800> a{},b{},gr{};
 // v10.2: paleta do tema (mint = acento Violeta, gold = Lavanda, red = Coral; onlit = texto sobre tecla acesa)
 const Colour bg=prisma::tema::vazio,panel=prisma::tema::chassi,ink=prisma::tema::texto,grey=prisma::tema::legenda,mint=prisma::tema::ativo,gold=prisma::tema::foco,dark=prisma::tema::vazio,red=prisma::tema::erro,onlit=prisma::tema::texto;
 String status;int ticks=0;
 // v15: dicas, digitacao de valores, presets por finalidade e A/B.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;TextEditor entry;int entryId=-1;
 static Rect presetBtn(){return solo?Rect(560,11,212,36):Rect(640,13,160,38);}
 static Rect abBtn(int k){return solo?Rect(784+52*k,11,46,36):Rect(806+44*k,13,40,38);}
 static const std::vector<prisma::ui::Preset>& presetList(){static const std::vector<prisma::ui::Preset> l=solo?std::vector<prisma::ui::Preset>{
  {"Produção","808 quente","curva Warm, drive de 4 dB",{{Curve,2},{Drive,4},{Threshold,-1.5f},{Hardness,0},{Protect,75}}},
  {"Produção","Bateria com punch","curva Edge, teto em -5 dB",{{Curve,4},{Drive,3},{Threshold,-5},{Hardness,0},{Protect,60}}},
  {"Produção","Voz presente","curva Silk com 70% de mix",{{Curve,0},{Drive,2},{Hardness,0},{Protect,75},{Wet,70}}},
  {"Mixagem","Grupo de bateria","curva Classic, 80% de mix",{{Curve,1},{Drive,2},{Threshold,-1},{Hardness,70},{Protect,75},{Wet,80}}},
  {"Mixagem","Grave encorpado","curva Tape, drive leve",{{Curve,7},{Drive,2},{Hardness,0},{Protect,75}}},
  {"Mixagem","Clip paralelo","curva Hard forte, 35% de mix",{{Curve,5},{Drive,6},{Threshold,-8},{Hardness,0},{Protect,75},{Wet,35}}},
  {"Masterização","Master suave","Silk com drive de 1 dB, 4x",{{Curve,0},{Drive,1},{Hardness,0},{Protect,85},{OS,2}}},
  {"Masterização","Master alto","Tape com drive de 3 dB",{{Curve,7},{Drive,3},{Hardness,0},{Protect,75}}},
  {"Masterização","Só os transientes","Edge com drive de 1,5 dB, mais duro",{{Curve,4},{Drive,1.5f},{Hardness,20},{Protect,75}}}}
  :std::vector<prisma::ui::Preset>{
  {"Produção","Beat alto","Punch com soft clip ligado",{{Style,1},{Boost,6},{Ceil,-1},{Clip,1},{Drive,2},{Curve,7},{Hardness,0},{Protect,75}}},
  {"Produção","808 e grave","estilo Bass, release de 150 ms",{{Style,6},{Boost,3},{Ceil,-1},{Rel,150}}},
  {"Produção","Voz no beat","estilo Fast, release de 60 ms",{{Style,3},{Boost,3},{Ceil,-1},{Rel,60}}},
  {"Mixagem","Barramento de bateria","Punch com transiente realçado",{{Style,1},{Boost,3},{Rel,80},{Emphasis,30}}},
  {"Mixagem","Controle de picos","Clean, só segura os picos",{{Style,0},{Boost,2},{Ceil,-1},{Look,1.5f}}},
  {"Mixagem","Mix bus suave","Smooth com release longo",{{Style,2},{Boost,2},{Rel,200}}},
  {"Masterização","Streaming","Adaptive, teto de -1 dBTP; o Learn sugere o gain para o alvo de -14 LUFS",{{Style,5},{TargetLU,-14},{Ceil,-1},{TP,1},{Boost,4}}},
  {"Masterização","Master transparente","Clean e Pure; o Learn sugere o gain para o alvo de -12 LUFS",{{Style,0},{TargetLU,-12},{Ceil,-1},{Boost,5},{Pure,1}}},
  {"Masterização","Master alto","Dense com soft clip e More Volume; o Learn sugere o gain para o alvo de -9 LUFS",{{Style,4},{TargetLU,-9},{Ceil,-1},{Boost,8},{Clip,1},{Curve,7},{Hardness,0},{Protect,75},{More,1}}}};return l;}
 static String explain(int id){
  auto u=[](const char*t){return String::fromUTF8(t);};
  switch(id){
   case Boost:return u("Gain\nQuanto o sinal sobe antes do limiter, de 0 a 36 dB. Para baixar o nível, use o Output.");
   case Ceil:return u("Output (teto)\nNível máximo da saída. Com True Peak ligado, vale também para os picos entre amostras.");
   case Look:return u("Lookahead\nQuanto o limiter olha à frente para pegar o pico sem distorcer.");
   case Atk:return u("Attack\nVelocidade com que a redução entra.");
   case Rel:return u("Release\nTempo de volta da redução. Curto: mais alto e agitado. Longo: mais estável.");
   case Clip:return u("Soft Clip\nLiga o clipper. No Limit, ele age antes do limiter.");
   case Drive:return u("Drive\nGanho que entra no clipper: mais drive, mais clip.");
   case Threshold:return u("Threshold\nO teto do clip: nada passa daqui. A curva começa um pouco antes. Arraste a linha vermelha no medidor.");
   case TP:return u("True Peak\nSegura também os picos entre amostras (dBTP), como pedem as plataformas de streaming.");
   case OS:return u("Oversampling\n1x, 2x ou 4x. Mais alto: menos aliasing, mais CPU.");
   case Style:return u("Style\nClean, Punch, Smooth, Fast, Dense, Adaptive, Bass ou Open: o caráter do limiter.");
   case Curve:return u("Curve\nO formato da saturação no clipper.");
   case Protect:return u("Protect\nEm trechos fortes e longos, abaixa o ganho antes do clip em vez de clipar tudo: menos distorção.");
   case Up:return u("Upward\nSobe as partes baixas (abaixo de -18 dB) até este valor, sem mexer nos picos.");
   case Dither:return u("Dither\nRuído de arredondamento para exportar em 16, 20 ou 24 bits. Use só no último plugin.");
   case NodeA:case NodeB:case NodeC:return u("Custom\nArraste os pontos no gráfico CURVE para desenhar a saturação.");
   case Wet:return u("Mix\nProporção do sinal processado.");
   case Hardness:return u("Hardness\nEm 0% a curva começa cedo e arredonda; em 100% é corte reto no teto, igual em todas as curvas.");
   case Route:return u("Channels\nStereo, M + S, só Mid ou só Side.");
   case LinkA:return u("Peak Link\nQuanto os dois lados reduzem juntos nos picos.");
   case LinkR:return u("Release Link\nQuanto os dois lados voltam juntos.");
   case Emphasis:return u("Transient\nDeixa passar mais do ataque (kick, caixa) antes de limitar.");
   case Voicing:return u("Voicing\n2.2: o threshold é o teto e cada curva tem o seu som em qualquer ajuste. Legacy: a lei dos projetos salvos antes da 2.2.");
   case TargetLU:return u("Target\nO valor que o Learn usa para sugerir o gain. Sozinho não muda o som.");
   case More:return u("More Volume\nUm ganho lento segura o trecho sustentado e um rápido só os picos, para não abaixar o resto.");
   case Pure:return u("Pure\nSegura a redução por 10 ms depois do pico, para o grave não distorcer.");}
  return String(spec[id].name)+"\n";}
 Rect rectOf(int id)const{if((solo||opened)&&(id==Drive||id==Threshold||id==Protect))return card(id)+clipBounds().getPosition();return control(id);}
 // Clique parado no numero digita; arrastar a partir dele ajusta. Nas barras o numero e a parte de cima.
 int digita=-1;
 Rect campoDe(int id)const{
  if(id==Drive||id==Threshold)return solo||opened?campoClip(id)+clipBounds().getPosition():Rect();
  if(id==Boost||id==Ceil||id==Look||id==Atk||id==Rel)return control(id).withTop(control(id).getBottom()-34);
  if(deitada(id))return rectOf(id).withTrimmedBottom(21);
  return id==Up?control(id):Rect();}
 void typeValue(int id){finish(true);entryId=id;auto r=campoDe(id);if(r.isEmpty())r=rectOf(id).reduced(6,0);entry.setBounds(r.withSizeKeepingCentre(r.getWidth()-4,std::min(34,r.getHeight())));entry.setText(String(val(id),spec[id].step<1?1:0),false);entry.setVisible(true);if(isShowing()){entry.grabKeyboardFocus();entry.selectAll();}}
 void endEntry(bool ok){if(entryId<0)return;const int id=entryId;entryId=-1;const String t=entry.getText().replaceCharacter(',','.');entry.setVisible(false);if(ok&&t.containsAnyOf("0123456789"))put(id,std::clamp(t.getFloatValue(),piso(id),spec[id].max));}
 String hintAt(Point<int> q){
  auto u=[](const char*t){return String::fromUTF8(t);};
  if(presetBtn().contains(q))return u("Presets\nPontos de partida por finalidade: produção, mixagem e masterização. \"Desfazer preset\" volta ao som anterior. As linhas de nível não mudam.");
  for(int k=0;k<2;k++)if(abBtn(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(!solo){
   if(btn(0).contains(q))return u("Freeze\nPara o gráfico para olhar um trecho com calma. O áudio continua.");
   if(btn(1).contains(q))return u("Lines\nSalva ou abre as linhas com nome (Kick, Vocal...) para usar em outro projeto.");
   if(btn(3).contains(q))return u("Reset LUFS\nZera as medições de loudness e o pico máximo.");
   if(Rect(637,65,120,22).contains(q))return u("Delta\nOuve só o que o limiter está tirando.");
   for(int k=0;k<2;k++)if(Rect(901+k*103,826,98,59).contains(q))return u("A / Wet e B / Dry igualados\nOuve o processado ou o original no mesmo loudness, para julgar só o som.");
   if(Rect(182,895,185,59).contains(q))return u("Learn\nMede 5 s da saída processada e sugere o gain para o alvo de LUFS, até 6 dB por vez. O resultado depende do material: confira o LUFS-I e repita se faltar.");
   if(Rect(901,895,201,59).contains(q)&&meter.learn.load()==3)return u("Apply Gain\nUsa o gain sugerido pelo Learn.");
   if(Rect(18,704,208,114).contains(q))return u("Soft Clip\nAbre o clipper que vem antes do limiter: curva, drive e threshold.");
   if(Rect(901,61,201,GH).contains(q))return u("Loudness\nM: momentâneo (400 ms). S: curto (3 s). INTEGRATED: a faixa toda (LUFS-I). MAX: pico real em dBTP. LIMIT e CLIP: redução atual.");
   if(row(q)>=0)return u("Linhas de nível\nClique para marcar um nível com nome. Arraste uma linha para outro nível. Botão direito apaga a linha.");}
  const int id=hit(q);
  if(id>=100)return String(curves[id-100])+u("\nCurva do clip. Custom: arraste os três pontos no gráfico.");
  if(id==-2)return u("Fechar\nFecha o painel do Soft Clip.");
  if(id>=0&&id<N){const bool cont=spec[id].step<1||spec[id].max>3;return explain(id)+"\n"+(cont?prisma::ui::usage():prisma::ui::usage(false));}
  return {};}
 void presetsMenu(){presets.menu(this,fx,presetList());}
 Board(Processor& p):fx(p),meter(p.engine.meter){
 setSize(solo?354:1120,solo?752:970);addChildComponent(entry);entry.setJustification(Justification::centred);entry.setInputRestrictions(9,"0123456789.,-");entry.setFont(Font(16,Font::bold));entry.onReturnKey=[this]{endEntry(true);};entry.onEscapeKey=[this]{endEntry(false);};entry.onFocusLost=[this]{endEntry(true);};addChildComponent(editor);editor.setInputRestrictions(22);editor.setFont(Font(15,Font::bold));editor.setColour(TextEditor::backgroundColourId,panel);editor.setColour(TextEditor::textColourId,ink);editor.setColour(TextEditor::focusedOutlineColourId,gold);
 editor.onReturnKey=[this]{finish(true);};editor.onEscapeKey=[this]{finish(false);};editor.onFocusLost=[this]{finish(true);};presets.lookup=[this](int i)->AudioProcessorParameter*{return i>=0&&i<N?fx.par[i]:nullptr;};startTimerHz(24);}
 ~Board()override{endEntry(false);meter.delta=false;meter.audition=0;finish(true);if(drag>=0)fx.par[drag]->endChangeGesture();}
 float val(int id)const{return fx.par[id]->get();}
 // Gain so aumenta (24/12/2026): quem quer baixar usa o Output. O parametro continua de -24 a 36 dB para nao mudar projeto, automacao
 // nem normalizacao; so o painel para em 0. Projeto antigo com valor negativo abre igual e pode subir.
 float piso(int id)const{return id==Boost?0.f:spec[id].min;}
 float norma(int id)const{return jlimit(0.f,1.f,(val(id)-piso(id))/(spec[id].max-piso(id)));}
 void mexe(int id,float n){fx.par[id]->setValueNotifyingHost(fx.par[id]->convertTo0to1(piso(id)+jlimit(0.f,1.f,n)*(spec[id].max-piso(id))));}
 static bool deitada(int id){return id==Wet||id==Hardness||id==Protect||id==LinkA||id==LinkR||id==Emphasis||id==TargetLU;}
 void put(int id,float v){auto* p=fx.par[id];p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}
 void finish(bool save){if(edit<0)return;int i=edit;edit=-1;if(save){auto m=fx.lines();m[i]=editor.getText().trim();fx.updateLines(m);}editor.setVisible(false);}
 void begin(int i){finish(true);edit=i;editor.setBounds(opened?399:32,Y0-14+i*PX,205,28);editor.setText(fx.lines()[i],false);editor.setTextToShowWhenEmpty("Nome + Enter",grey);editor.setVisible(true);if(isShowing()){editor.grabKeyboardFocus();editor.selectAll();}}
 void info(String t){status=t;ticks=120;}
 void files(bool save){
 chooser=std::make_unique<FileChooser>(save?"Salvar linhas":"Abrir linhas",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Onyx-Lines.xml"),"*.xml",true);
 chooser->launchAsync((save?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,
 [ptr=Component::SafePointer<Board>(this),save](const FileChooser& q){
 if(!ptr)return;auto f=q.getResult();if(f==File())return;
 if(save){bool ok=f.withFileExtension("xml").replaceWithText(markXML(ptr->fx.lines()).toString());ptr->info(ok?"Linhas salvas":"Falha ao salvar");}
 else{auto root=f.getSize()<65536?parseXML(f):nullptr;if(root&&root->hasTagName("OnyxLines")){ptr->fx.updateLines(readLines(*root));ptr->info("Linhas carregadas");}else ptr->info("Arquivo invalido");}
 });}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
 if(!isShowing())return;
#endif
 if(ticks>0)--ticks;if(ritmo.pede(prisma::ui::estado(*this,fx,{double(ticks>0)}),fx.atividade.recente()))repaint();}
 // Limit: grafico de 61 a 643, bandeja dos controles principais de 654 a 818 e as duas linhas de barras embaixo.
 static constexpr int PX=11,Y0=99,Y1=Y0+48*PX;
 static Rect control(int id){
 switch(id){
 case Wet:case Hardness:case Route:return solo?Rect(24+(id-Wet)*192,448,184,56):Rect(18+(id-Wet)*123,826,117,59);
 case LinkA:case LinkR:case Emphasis:return {398+(id-LinkA)*164,826,155,59};
 case TargetLU:return {18,895,154,59};
 case Up:return {289,13,128,38};case Dither:return {179,13,101,38};case Boost:return {236,654,140,164};
 case Look:return {382,654,122,164};case Atk:return {508,654,122,164};case Rel:return {634,654,122,164};case Ceil:return {962,654,140,164};
 case Style:return {770,658,180,36};case TP:return {770,699,180,36};case More:return {770,740,180,36};case Pure:return {770,781,180,36};
 case Clip:return {168,658,58,40};case OS:return {897,13,102,38};default:return {};}}
 static Rect btn(int i){return i==3?Rect(1006,13,96,38):i==2?presetBtn():Rect(428+i*106,13,100,38);}
 static String number(float d){return d< -90?String("--"):String(d,1);}
 static float y(float x){return Y0-PX*std::clamp(db(x),-48.f,0.f);}
 #include "ClipPanel.h"
 void switches(Graphics& g){
 if(solo)return;
 auto box=[&](Rect r,Colour c){prisma::analog::chip(g,r.toFloat(),c==mint||c==gold);};
 auto text=[&](Rect r,String txt,float h,Colour c){g.setColour(c);g.setFont(Font(h,Font::bold));prisma::ui::texto(g,txt,r,Justification::centred,c);};
 auto pad=[&](Rect r,String name,String value,Colour c){box(r,panel);text(r.withHeight(26),name,13,grey);text(r.withTrimmedTop(18),value,20,c);};
 for(int i=Wet;i<=TargetLU;i++){
 if(i==Route){prisma::analog::chip(g,control(i).toFloat(),false);text(control(i).withHeight(28),"CHANNELS",13,grey);text(control(i).withTrimmedTop(22).withHeight(30),routing[int(val(i))],16,mint.brighter(.45f));continue;}
 const char* nomes[]={"MIX","HARD","","PEAK LINK","REL. LINK","TRANSIENT","TARGET"};
 barra(g,control(i),nomes[i-Wet],i==TargetLU?String(val(i),1)+" LU":String(int(val(i)))+"%",norma(i));}
 int state=meter.audition.load();for(int k=0;k<2;k++){
 Rect r(901+k*103,826,98,59);bool active=state==k+1;
 box(r,active?mint:panel);text(r.withHeight(26),k?"B    /    DRY":"A    /    WET",14,active?onlit:ink);
 text(r.withTrimmedTop(18),active?"MATCHED":"MATCH",13,active?onlit:grey);}
 int st=meter.learn.load();float read=meter.measured.load();
 Rect learn(182,895,185,59);box(learn,st==2?gold:prisma::tema::neutro(0xff163a36));
 text(learn,st==2?String(meter.seconds.load(),1)+"  /  5.0 s":"LEARN    /    5 s",17,st==2?onlit:mint);
 if(st==3&&read> -70){
 float proposed=estimate(read);
 pad({378,895,165,59},"MEASURED",String(read,1)+" LUFS",ink);
 pad({553,895,165,59},"GAIN NOW",String(val(Boost),1)+" dB",ink);
 pad({728,895,162,59},"SUGGESTED",String(proposed,1)+" dB",gold);
 box({901,895,201,59},mint);text({901,895,201,59},"APPLY GAIN",16,ink);
 }else{
 box({378,895,724,59},panel);
 text({378,895,724,59},st==2?pt("Medindo a saída processada..."):st==3?pt("Sinal insuficiente. Reproduza um trecho com áudio."):"Toque o trecho mais alto e clique em Learn para estimar o ganho.",16,grey);}
 }
 float estimate(float measured){return std::clamp(val(Boost)+std::clamp(val(TargetLU)-measured,-6.f,6.f),0.f,36.f);}
 void paint(Graphics& g)override{auto cronometro_=ritmo.mede();
 if(solo){canvas(g,mint,getWidth(),getHeight());drawClip(g);prisma::ui::topo(g,presetBtn(),presets.current,abBtn(0),abBtn(1),ab.onB);prisma::ui::drawHint(g,hint,getLocalBounds(),mint);return;}
 canvas(g,mint,getWidth(),getHeight());
 auto box=[&](Rect r,Colour c,float radius=7){if(radius>=7)prisma::analog::chip(g,r.toFloat(),c==mint||c==gold);else prisma::ui::boxAuto(g,r,c,radius,{mint,gold},panel,dark);};
 auto label=[&](String s,Rect r,float h,Colour c,bool bold=true,int align=Justification::centred){g.setColour(c);g.setFont(Font(h,bold?Font::bold:Font::plain));prisma::ui::texto(g,s,r,align,c);};
 prism(g,mint,21,14,150,"PRISMA  LIMIT");
 box(control(Dither),val(Dither)>0?mint:panel);label("Dither  "+String(depths[int(val(Dither))]),control(Dither),13,val(Dither)>0?onlit:grey);
 box(control(Up),panel);label("UP   +"+String(val(Up),1)+" dB",control(Up),14,val(Up)>0?gold:ink);
 for(int i=0;i<4;i++){if(i==2)continue;auto r=btn(i);box(r,i==0&&frozen?gold:panel);label(i==0?(frozen?"Resume":"Freeze"):i==1?String("Lines   v"):i==2?presets.label()+"   v":String("Reset LUFS"),r,15,i==0&&frozen?onlit:i==2&&presets.current.isNotEmpty()?mint:ink);}
 prisma::ui::topo(g,presetBtn(),presets.current,abBtn(0),abBtn(1),ab.onB);
 int left=opened?385:18,offset=left-18;
 prisma::analog::moldura(g,Rect(left+5,66,860-offset,GH-10).toFloat(),9);
 label("IN",{31+offset,66,32,21},13,Colour(0xffadccff));label("OUT",{75+offset,66,42,21},13,mint);label("REDUCTION",{130+offset,66,95,21},13,red);
 if(!opened)label(ticks?status:edit>=0?"Enter salva     /     Esc cancela     /     Apague o texto para remover":"Clique para marcar   /   Arraste a linha",{225,66,400,21},14,grey,false,Justification::centredRight);
 label("dBFS",{775,66,55,21},13,grey);
 for(int i=0;i<=48;i++){int yy=Y0+PX*i;
 g.setColour(i%6==0?prisma::tema::neutro(0xff2c393f):prisma::tema::neutro(0xff162125));g.drawHorizontalLine(yy,30+offset,880);
 if(i%3==0)label(String(-i),{774,yy-8,42,16},13.f,i%6?grey:ink,i%6==0);}
 if(!frozen){int p=meter.head.load();for(int i=0;i<800;i++){auto& t=meter.bars[(p+i)%800];a[i]=t.in.load();b[i]=t.out.load();gr[i]=t.gr.load();}}
 Graphics::ScopedSaveState scope(g);
 for(int i=offset;i<740;i++){int j=i+60;float x=30+i;
 g.setColour(Colour(0xff586780));g.drawVerticalLine(int(x),y(a[j]),float(Y1));
 g.setGradientFill(ColourGradient(prisma::tema::ativo.withAlpha(.82f),0,float(Y0),prisma::tema::ativo.withAlpha(.08f),0,float(Y1),false));g.drawVerticalLine(int(x),y(b[j]),float(Y1));
 if(b[j]>.004f){g.setColour(mint);g.fillRect(x,y(b[j]),1.f,1.5f);}
 if(gr[j]>.001f){float v=y(1-gr[j]);g.setColour(red.withAlpha(.25f));g.drawVerticalLine(int(x),float(Y0),v);g.setColour(red);g.fillRect(x,v,1.f,2.f);}
 }
 for(int i=0;i<=48;i+=6){g.setColour(ink.withAlpha(.1f));g.drawHorizontalLine(Y0+i*PX,30+offset,770);}
 auto lines=fx.lines();
 for(int i=0;i<=48;i++){if(lines[i].isEmpty()&&i!=hover)continue;int yy=Y0+PX*i;bool active=i==hover;
 g.setColour(active?ink:gold);g.drawHorizontalLine(yy,30+offset,817);if(lines[i].isEmpty())continue;
 int width=std::min(245,70+8*lines[i].length());Rect tag(31+offset,yy-5,width,11);box(tag,active?ink:gold,2);
 label("  "+String(-i)+"   "+lines[i],tag,12,dark,true,Justification::centredLeft);}
 for(int i=0;i<2;i++)prisma::analog::leds(g,{float(823+i*24),float(Y0),20.f,float(Y1-Y0)},(std::clamp(db(i?meter.r.load():meter.l.load()),-48.f,0.f)+48)/48.f,mint);
 prisma::analog::moldura(g,Rect(906,66,191,GH-10).toFloat(),9);
 label("LOUDNESS",{909,72,185,28},16,ink);
 float readings[]={meter.m.load(),meter.s.load(),meter.i.load(),db(meter.tp.load()),-db(1-meter.gr.load()),-db(1-meter.clip.load())};
 const char* labs[]={"M   /   400 ms","S   /   3 s","INTEGRATED   /   LUFS-I","MAX   /   dBTP","LIMIT   /   dB","CLIP   /   dB"};
 for(int k=0;k<6;k++){int yy=108+(k==2?0:k<2?k+1:k)*88;
 if(k==2)prisma::analog::rebaixo(g,Rect(912,yy-5,179,86).toFloat(),7,true);
 label(labs[k],{907,yy,189,21},15,grey);label(number(k>=4?std::max(0.f,readings[k]):readings[k]),{906,yy+19,191,46},36,k<3?mint:k==3?(readings[k]>val(Ceil)+.02f?red:ink):k==4?red:gold);
 if(k<3)label("LUFS",{910,yy+64,184,15},12,grey);}
 for(int id:{Style,TP,More,Pure}){const bool live=id!=Style&&val(id)>.5f;
  prisma::ui::tecla(g,control(id),id==Style?String("STYLE   ")+String(styles[int(val(id))]):id==TP?"TRUE PEAK":id==More?"MORE VOLUME":"PURE",live,14);}
 prisma::ui::tecla(g,control(OS),"OS   "+String(1<<int(val(OS)))+"x",false,14);
 for(int id:{Boost,Ceil,Look,Atk,Rel}){const auto r=control(id);const bool big=id==Boost||id==Ceil;
  prisma::ui::peca(g,r.withHeight(22),String(spec[id].name).toUpperCase(),float(r.getCentreX()),r.getY()+76.f,52,norma(id),{r.getX()+(big?6:4),r.getBottom()-32,r.getWidth()-(big?12:8),32},(id==Boost&&val(id)>0?String("+"):String())+fx.par[id]->getCurrentValueAsText()+(id==Look||id==Atk||id==Rel?" ms":" dB"),big?16.f:15.f);}
 label("SOFT CLIP",{18,658,144,40},15,ink);prisma::analog::chave(g,Rect(172,665,50,26).toFloat(),val(Clip)>.5f);
 prisma::ui::tecla(g,{18,704,208,36},opened?"CLOSE CURVE":"OPEN CURVE",opened,14);
 {const Rect r(18,746,208,72);prisma::analog::chip(g,r.toFloat(),false,false);label(String(curves[int(val(Curve))]).toUpperCase(),{26,750,192,24},15,mint.brighter(.45f));
  label("DRIVE  "+String(val(Drive),1)+" dB",{26,774,192,20},13,grey);label("THRESHOLD  "+String(val(Threshold),1)+" dB",{26,794,192,20},13,grey);}
 bool dl=meter.delta.load();
 box({opened?638:637,65,118,22},dl?red:panel,4);label(dl?"DELTA   ON":"DELTA",{637,65,118,22},13,dl?onlit:ink);
 if(opened)drawClip(g);switches(g);
 prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
 }
 int row(Point<int> p){if(solo||(opened&&clipBounds().contains(p)))return -1;return Rect(opened?397:30,Y0-5,opened?421:788,48*PX+10).contains(p)?std::clamp((p.y-Y0+PX/2)/PX,0,48):-1;}
 int hit(Point<int> q){if(opened&&clipBounds().contains(q))return clipHit(q-clipBounds().getPosition());if(solo){for(int i=Wet;i<=Route;i++)if(control(i).contains(q))return i;return -1;}for(int i=0;i<N;i++)if(control(i).contains(q))return i;return -1;}
 void mouseMove(const MouseEvent& e)override{hover=row(e.getPosition());hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hover=-1;hint.clear();}
 void mouseDown(const MouseEvent& e)override{
 finish(true);endEntry(true);auto q=e.getPosition();hint.clear();
 if(presetBtn().contains(q)){presetsMenu();return;}
 for(int k=0;k<2;k++)if(abBtn(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
 if(e.mods.isPopupMenu()&&row(q)<0){const int id=hit(q);if(id>=0&&id<N&&(id<NodeA||id>NodeC)){const bool cont=spec[id].step<1||spec[id].max>3;prisma::ui::controlMenu(this,fx.par[id],cont?std::function<void()>([this,id]{typeValue(id);}):std::function<void()>());}return;}
 if(!solo&&(Rect(18,704,208,114).contains(q))){opened=!opened;return;}
 if(!solo&&Rect(637,65,120,22).contains(q)){meter.audition=0;meter.delta=!meter.delta.load();return;}
 if(!solo){
 for(int k=0;k<2;k++)if(Rect(901+k*103,826,98,59).contains(q)){meter.delta=false;meter.audition=meter.audition.load()==k+1?0:k+1;return;}
 if(Rect(182,895,185,59).contains(q)){meter.learn=meter.learn.load()==2?0:1;return;}
 if(Rect(901,895,201,59).contains(q)&&meter.learn.load()==3&&meter.measured.load()>-70){put(Boost,estimate(meter.measured.load()));meter.learn=0;return;}
 }
 int i=row(q);
 if(i>=0){if(e.mods.isPopupMenu()){auto m=fx.lines();m[i].clear();fx.updateLines(m);return;}from=i;return;}
 if(!solo&&btn(0).contains(q)){frozen=!frozen;return;}
 if(!solo&&btn(1).contains(q)){PopupMenu m;m.addItem(1,String::fromUTF8("Salvar linhas…"));m.addItem(2,String::fromUTF8("Abrir linhas…"));m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[p=Component::SafePointer<Board>(this)](int k){if(p&&k)p->files(k==1);});return;}
 if(btn(3).contains(q)){meter.reset=true;info("LUFS e pico reiniciados");return;}
 int id=hit(q);if(id==-2){opened=false;return;}if(id<0)return;
 if(id>=0&&id<100&&campoDe(id).contains(q)&&e.getNumberOfClicks()==1)digita=id;
 if(id>=100){put(Curve,id-100);return;}
 if(id>=NodeA&&id<=NodeC){if(val(Voicing)<.5f&&val(Threshold)>=0)put(Threshold,-3);put(Curve,6);drag=id;fx.par[id]->beginChangeGesture();moveNode(q.y);return;}
 if(id==Style||id==Dither||id==Route){
 PopupMenu menu;for(int k=0;k<=spec[id].max;k++)menu.addItem(k+1,id==Route?routing[k]:id==Style?styles[k]:depths[k],true,k==int(val(id)));
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(control(id))),[p=Component::SafePointer<Board>(this),id](int k){if(k&&p)p->put(id,k-1);});return;}
 lineDrag=id==Threshold&&medidorClip().contains(q-clipBounds().getPosition());
 if(id==Style||id==OS||id==TP||id==Clip||id==More||id==Pure){put(id,(int(val(id))+1)%(int(spec[id].max)+1));return;}
 if(e.getNumberOfClicks()==2){put(id,spec[id].init);return;}
 drag=id;start=norma(id);fx.par[id]->beginChangeGesture();if(lineDrag){digita=-1;moveLine(q.y);}}
 void moveNode(int y){
 float value=nodeAt(y-clipBounds().getY());
 float lo=drag==NodeA?0.f:val(drag-1),hi=drag==NodeC?100.f:val(drag+1);
 value=std::clamp(value,std::min(lo,hi),std::max(lo,hi));
 fx.par[drag]->setValueNotifyingHost(fx.par[drag]->convertTo0to1(std::min(value,spec[drag].max)));
 }
 void moveLine(int y){float d=dbAt(y-clipBounds().getY());fx.par[Threshold]->setValueNotifyingHost(fx.par[Threshold]->convertTo0to1(jlimit(-36.f,0.f,d)));}
 void mouseDrag(const MouseEvent& e)override{if(drag>=NodeA&&drag<=NodeC){moveNode(e.y);return;}if(from>=0)hover=row(e.getPosition());if(drag==Threshold&&lineDrag){moveLine(e.y);return;}if(drag>=0){if(e.getDistanceFromDragStart()>2)digita=-1;mexe(drag,prisma::ui::arraste(e,start,deitada(drag),deitada(drag)?float(std::max(60,canal(rectOf(drag)).getWidth()-16)):drag==Boost?900.f:260.f));}}
 void mouseUp(const MouseEvent& e)override{if(drag>=0)fx.par[drag]->endChangeGesture();drag=-1;if(digita>=0){const int d=digita;digita=-1;typeValue(d);return;}
 if(from<0)return;int i=row(e.getPosition()),src=from;from=-1;if(i<0)return;
 auto m=fx.lines();if(i==src||m[src].isEmpty()){begin(i);return;}
 if(m[i].isEmpty()){m[i]=m[src];m[src].clear();fx.updateLines(m);}else info(pt("Nível ocupado"));}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{int id=hit(e.getPosition());if(id>=0&&id<N&&(id<NodeA||id>NodeC)&&w.deltaY!=0)put(id,std::max(val(id)>=piso(id)?piso(id):spec[id].min,val(id)+(w.deltaY>0?1:-1)*spec[id].step));}
};
struct Editor:AudioProcessorEditor{
 Board board;
 Editor(Processor& p):AudioProcessorEditor(p),board(p){addAndMakeVisible(board);setResizable(true,true);setResizeLimits(solo?310:728,solo?659:630,board.getWidth()*2,board.getHeight()*2);getConstrainer()->setFixedAspectRatio(double(board.getWidth())/board.getHeight());const int largura=std::max(solo?1000:1008,prisma::ui::inicial(board.getWidth(),board.getHeight()));setSize(largura,roundToInt(double(largura)*board.getHeight()/board.getWidth()));}
 void resized()override{board.setTransform(AffineTransform::scale(getWidth()/float(board.getWidth()),getHeight()/float(board.getHeight())));}
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
