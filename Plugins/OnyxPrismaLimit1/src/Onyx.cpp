// SPDX-License-Identifier: GPL-3.0-only
#include "ritmo.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "brand.h"
#include "painel.h"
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
 for(int i=0;i<N;i++){if(solo&&i!=Clip&&i!=Drive&&i!=Threshold&&i!=Curve&&i!=OS&&i!=Protect&&(i<NodeA||i>Route))continue;auto s=spec[i];
 auto fmt=[i](float f,int)->String{int a=int(f);if(i==Route)return routing[a];if(i==Dither)return depths[a];if(i==Curve)return curves[a];if(i==Style)return styles[a];if(i==OS)return String(1<<a)+"x";if(i==TP||i==Clip||i==More||i==Pure)return a?"On":"Off";return spec[i].step<1?String(f,1):String(a);};
 addParameter(par[i]=new AudioParameterFloat(ParameterID("limit"+String(i),1),s.name,NormalisableRange<float>(s.min,s.max,s.step),s.init,AudioParameterFloatAttributes().withStringFromValueFunction(fmt).withValueFromStringFunction(prisma::textoParaValor(s.min,s.max,s.step,fmt))));
 }}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return .03;}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto c=b.getMainOutputChannelSet();return c==b.getMainInputChannelSet()&&(c==AudioChannelSet::mono()||c==AudioChannelSet::stereo());}
 int getNumPrograms()override{return 1;} int getCurrentProgram()override{return 0;} void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return String(CharPointer_UTF8("Padr\xc3\xa3o"));} void changeProgramName(int,const String&)override{}
 void prepareToPlay(double sr,int)override{engine.init(float(sr));setLatencySamples(engine.latency);}void releaseResources()override{}
 prisma::ui::Atividade atividade;
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{prisma::ui::Atividade::Escuta escuta_(atividade,b);
 ScopedNoDenormals guard;float v[N];for(int i=0;i<N;i++)v[i]=par[i]?par[i]->get():spec[i].init;
 if(isNonRealtime()){engine.stopListening();}
 if(b.getNumChannels())engine.process(b.getWritePointer(0),b.getNumChannels()>1?b.getWritePointer(1):nullptr,b.getNumSamples(),v);
 }
 Marks lines(){ScopedLock guard(lock);return marks;}
 void updateLines(Marks a){{ScopedLock guard(lock);marks=a;}updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));}
 void getStateInformation(MemoryBlock& b)override{auto root=markXML(lines());for(int i=0;i<N;i++)if(par[i])root.setAttribute("p"+String(i),double(par[i]->get()));copyXmlToBinary(root,b);}
 void setStateInformation(const void* d,int n)override{auto root=getXmlFromBinary(d,n);if(!root||!root->hasTagName("OnyxLines"))return;
 for(int i=0;i<N;i++){if(!par[i])continue;auto v=float(root->getDoubleAttribute("p"+String(i),spec[i].init));if(std::isfinite(v))par[i]->setValueNotifyingHost(par[i]->convertTo0to1(v));}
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
 static Rect presetBtn(){return solo?Rect(9,706,236,38):Rect(640,15,160,34);}
 static Rect abBtn(int k){return solo?Rect(251+48*k,706,44,38):Rect(806+44*k,15,40,34);}
 static const std::vector<prisma::ui::Preset>& presetList(){static const std::vector<prisma::ui::Preset> l=solo?std::vector<prisma::ui::Preset>{
  {"Produção","808 quente","curva Warm, drive de 4 dB",{{Curve,2},{Drive,4},{Threshold,-4}}},
  {"Produção","Bateria com punch","curva Edge, threshold em -6 dB",{{Curve,4},{Drive,3},{Threshold,-6},{Protect,60}}},
  {"Produção","Voz presente","curva Silk com 70% de mix",{{Curve,0},{Drive,2},{Threshold,-3},{Wet,70}}},
  {"Mixagem","Grupo de bateria","curva Classic, 80% de mix",{{Curve,1},{Drive,2},{Threshold,-4},{Wet,80}}},
  {"Mixagem","Grave encorpado","curva Tape, drive leve",{{Curve,7},{Drive,2},{Threshold,-3}}},
  {"Mixagem","Clip paralelo","curva Hard forte, 35% de mix",{{Curve,5},{Drive,6},{Threshold,-8},{Wet,35}}},
  {"Masterização","Master suave","Silk perto do teto, 4x",{{Curve,0},{Drive,1},{Threshold,-1.5f},{Protect,85},{OS,2}}},
  {"Masterização","Master alto","Tape com drive de 3 dB",{{Curve,7},{Drive,3},{Threshold,-2}}},
  {"Masterização","Só os transientes","Edge em -1 dB, mais duro",{{Curve,4},{Drive,1.5f},{Threshold,-1},{Hardness,20}}}}
  :std::vector<prisma::ui::Preset>{
  {"Produção","Beat alto","Punch com soft clip ligado",{{Style,1},{Boost,6},{Ceil,-1},{Clip,1},{Drive,2}}},
  {"Produção","808 e grave","estilo Bass, release de 150 ms",{{Style,6},{Boost,3},{Ceil,-1},{Rel,150}}},
  {"Produção","Voz no beat","estilo Fast, release de 60 ms",{{Style,3},{Boost,3},{Ceil,-1},{Rel,60}}},
  {"Mixagem","Barramento de bateria","Punch com transiente realçado",{{Style,1},{Boost,3},{Rel,80},{Emphasis,30}}},
  {"Mixagem","Controle de picos","Clean, só segura os picos",{{Style,0},{Boost,2},{Ceil,-1},{Look,1.5f}}},
  {"Mixagem","Mix bus suave","Smooth com release longo",{{Style,2},{Boost,2},{Rel,200}}},
  {"Masterização","Streaming","Adaptive, teto de -1 dBTP; o Learn sugere o gain para o alvo de -14 LUFS",{{Style,5},{TargetLU,-14},{Ceil,-1},{TP,1},{Boost,4}}},
  {"Masterização","Master transparente","Clean e Limpo; o Learn sugere o gain para o alvo de -12 LUFS",{{Style,0},{TargetLU,-12},{Ceil,-1},{Boost,5},{Pure,1}}},
  {"Masterização","Master alto","Dense com soft clip e Mais volume; o Learn sugere o gain para o alvo de -9 LUFS",{{Style,4},{TargetLU,-9},{Ceil,-1},{Boost,8},{Clip,1},{More,1}}}};return l;}
 static String explain(int id){
  auto u=[](const char*t){return String::fromUTF8(t);};
  switch(id){
   case Boost:return u("Gain\nQuanto o sinal sobe antes do limiter. Mais gain: mais alto e mais redução.");
   case Ceil:return u("Output (teto)\nNível máximo da saída. Com True Peak ligado, vale também para os picos entre amostras.");
   case Look:return u("Lookahead\nQuanto o limiter olha à frente para pegar o pico sem distorcer.");
   case Atk:return u("Attack\nVelocidade com que a redução entra.");
   case Rel:return u("Release\nTempo de volta da redução. Curto: mais alto e agitado. Longo: mais estável.");
   case Clip:return u("Soft Clip\nLiga o clipper. No Limit, ele age antes do limiter.");
   case Drive:return u("Drive\nGanho que entra no clipper: mais drive, mais clip.");
   case Threshold:return u("Threshold\nOnde o clip começa. Arraste a linha vermelha no medidor.");
   case TP:return u("True Peak\nSegura também os picos entre amostras (dBTP), como pedem as plataformas de streaming.");
   case OS:return u("Oversampling\n1x, 2x ou 4x. Mais alto: menos aliasing, mais CPU.");
   case Style:return u("Estilo\nClean, Punch, Smooth, Fast, Dense, Adaptive, Bass ou Open: o caráter do limiter.");
   case Curve:return u("Curva do clip\nO formato da saturação no clipper.");
   case Protect:return u("Protect\nEm trechos fortes e longos, abaixa o ganho antes do clip em vez de clipar tudo: menos distorção.");
   case Up:return u("Upward\nSobe as partes baixas (abaixo de -18 dB) até este valor, sem mexer nos picos.");
   case Dither:return u("Dither\nRuído de arredondamento para exportar em 16, 20 ou 24 bits. Use só no último plugin.");
   case NodeA:case NodeB:case NodeC:return u("Ponto da curva Custom\nArraste no gráfico CURVA para desenhar a saturação.");
   case Wet:return u("Mix\nProporção do sinal processado.");
   case Hardness:return u("Hardness\nDeixa a curva mais dura: o clip começa mais de uma vez.");
   case Route:return u("Canais\nStereo, M + S, só Mid ou só Side.");
   case LinkA:return u("Link dos picos\nQuanto os dois lados reduzem juntos nos picos.");
   case LinkR:return u("Link do release\nQuanto os dois lados voltam juntos.");
   case Emphasis:return u("Transient\nDeixa passar mais do ataque (kick, caixa) antes de limitar.");
   case TargetLU:return u("Alvo de loudness\nO valor que o Learn usa para sugerir o gain. Sozinho não muda o som.");
   case More:return u("Mais volume\nUm ganho lento segura o trecho sustentado e um rápido só os picos, para não abaixar o resto.");
   case Pure:return u("Limpo\nSegura a redução por 10 ms depois do pico, para o grave não distorcer.");}
  return String(spec[id].name)+"\n";}
 Rect rectOf(int id){if((solo||opened)&&(id==Drive||id==Threshold||id==Protect))return card(id)+clipBounds().getPosition();return control(id);}
 void typeValue(int id){finish(true);entryId=id;auto r=rectOf(id).reduced(6,0).withSizeKeepingCentre(rectOf(id).getWidth()-12,30);entry.setBounds(r);entry.setText(String(val(id),spec[id].step<1?1:0),false);entry.setVisible(true);if(isShowing()){entry.grabKeyboardFocus();entry.selectAll();}}
 void endEntry(bool ok){if(entryId<0)return;const int id=entryId;entryId=-1;const String t=entry.getText().replaceCharacter(',','.');entry.setVisible(false);if(ok&&t.containsAnyOf("0123456789"))put(id,std::clamp(t.getFloatValue(),spec[id].min,spec[id].max));}
 String hintAt(Point<int> q){
  auto u=[](const char*t){return String::fromUTF8(t);};
  if(presetBtn().contains(q))return u("Presets\nPontos de partida por finalidade: produção, mixagem e masterização. \"Desfazer preset\" volta ao som anterior. As linhas de nível não mudam.");
  for(int k=0;k<2;k++)if(abBtn(k).contains(q))return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(!solo){
   if(btn(0).contains(q))return u("Congelar\nPara o gráfico para olhar um trecho com calma. O áudio continua.");
   if(btn(1).contains(q))return u("Linhas de nível\nSalva ou abre as linhas com nome (Kick, Vocal...) para usar em outro projeto.");
   if(btn(3).contains(q))return u("Reset LUFS\nZera as medições de loudness e o pico máximo.");
   if(Rect(637,65,120,22).contains(q))return u("Delta\nOuve só o que o limiter está tirando.");
   for(int k=0;k<2;k++)if(Rect(901+k*103,824,98,61).contains(q))return u("A / Wet e B / Dry igualados\nOuve o processado ou o original no mesmo loudness, para julgar só o som.");
   if(Rect(182,895,185,59).contains(q))return u("Learn\nMede 5 s da saída processada e sugere o gain para o alvo de LUFS, até 6 dB por vez. O resultado depende do material: confira o LUFS-I e repita se faltar.");
   if(Rect(901,895,201,59).contains(q)&&meter.learn.load()==3)return u("Aplicar gain\nUsa o gain sugerido pelo Learn.");
   if(Rect(18,704,140,40).contains(q)||Rect(18,750,207,60).contains(q))return u("Soft Clip\nAbre o clipper que vem antes do limiter: curva, drive e threshold.");
   if(Rect(901,61,201,630).contains(q))return u("Loudness\nM: momentâneo (400 ms). S: curto (3 s). FAIXA: integrado (LUFS-I). MAX: pico real em dBTP. LIMIT e CLIP: redução atual.");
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
 void put(int id,float v){auto* p=fx.par[id];p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}
 void finish(bool save){if(edit<0)return;int i=edit;edit=-1;if(save){auto m=fx.lines();m[i]=editor.getText().trim();fx.updateLines(m);}editor.setVisible(false);}
 void begin(int i){finish(true);edit=i;editor.setBounds(opened?399:32,85+i*12,205,28);editor.setText(fx.lines()[i],false);editor.setTextToShowWhenEmpty("Nome + Enter",grey);editor.setVisible(true);if(isShowing()){editor.grabKeyboardFocus();editor.selectAll();}}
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
 static Rect control(int id){
 switch(id){
 case Wet:case Hardness:case Route:return solo?Rect(9+(id-Wet)*113,637,108,62):Rect(18+(id-Wet)*123,824,117,61);
 case LinkA:case LinkR:case Emphasis:return {398+(id-LinkA)*164,824,155,61};
 case TargetLU:return {18,895,154,59};
 case Up:return {289,15,128,34};case Dither:return {179,15,101,34};case Boost:return {240,704,146,106};case Ceil:return {902,702,200,110};
 case Look:return {404,704,117,105};case Atk:return {524,704,117,105};case Rel:return {644,704,117,105};
 case Style:return {778,704,108,24};case More:return {778,758,108,24};case Pure:return {778,785,108,24};case Clip:return {165,704,60,40};case TP:return {778,731,108,24};case OS:return {897,15,102,34};default:return {};}}
 static Rect btn(int i){return i==3?Rect(1006,15,96,34):i==2?presetBtn():Rect(428+i*106,15,100,34);}
 static String number(float d){return d< -90?String("--"):String(d,1);}
 static float y(float x){return 99.f-12*std::clamp(db(x),-48.f,0.f);}
 #include "ClipPanel.h"
 void switches(Graphics& g){
 auto box=[&](Rect r,Colour c){prisma::ui::boxAuto(g,r,c,6,{mint,gold},panel,dark);};
 auto text=[&](Rect r,String txt,float h,Colour c){g.setColour(c);g.setFont(Font(h,Font::bold));prisma::ui::texto(g,txt,r,Justification::centred,c);};
 auto pad=[&](Rect r,String name,String value,Colour c){box(r,panel);text(r.withHeight(26),name,13,grey);text(r.withTrimmedTop(18),value,20,c);};
 for(int i=Wet;i<=(solo?Route:TargetLU);i++){
 auto str=i==Route?String(routing[int(val(i))]):i==TargetLU?String(val(i),1)+" LUFS":String(int(val(i)))+"%";
 pad(control(i),String(spec[i].name).toUpperCase(),str,i==TargetLU?gold:mint);}
 if(solo)return;
 int state=meter.audition.load();for(int k=0;k<2;k++){
 Rect r(901+k*103,824,98,61);bool active=state==k+1;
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
 box({901,895,201,59},mint);text({901,895,201,59},"APLICAR GAIN",16,dark);
 }else{
 box({378,895,724,59},panel);
 text({378,895,724,59},st==2?pt("Medindo a saída processada..."):st==3?pt("Sinal insuficiente. Reproduza um trecho com áudio."):"Toque o trecho mais alto e clique em Learn para estimar o ganho.",16,grey);}
 }
 float estimate(float measured){return std::clamp(val(Boost)+std::clamp(val(TargetLU)-measured,-6.f,6.f),-24.f,36.f);}
 void paint(Graphics& g)override{auto cronometro_=ritmo.mede();
 if(solo){canvas(g,mint,getWidth(),getHeight());drawClip(g);switches(g);
  {auto box=[&](Rect r,Colour c){prisma::ui::boxAuto(g,r,c,6,{mint,gold},panel,dark);};auto text=[&](Rect r,String t,float h,Colour c){g.setColour(c);g.setFont(Font(h,Font::bold));prisma::ui::texto(g,t,r,Justification::centred,c);};
   box(presetBtn(),panel);text(presetBtn(),presets.label()+"   v",15,presets.current.isEmpty()?ink:mint);
   for(int k=0;k<2;k++){const bool lit=ab.onB==(k==1);box(abBtn(k),lit?mint:panel);text(abBtn(k),k?"B":"A",15,lit?onlit:grey);}}
  prisma::ui::drawHint(g,hint,getLocalBounds(),mint);return;}
 canvas(g,mint,getWidth(),getHeight());
 auto box=[&](Rect r,Colour c,float radius=7){prisma::ui::boxAuto(g,r,c,radius,{mint,gold},panel,dark);};
 auto label=[&](String s,Rect r,float h,Colour c,bool bold=true,int align=Justification::centred){g.setColour(c);g.setFont(Font(h,bold?Font::bold:Font::plain));prisma::ui::texto(g,s,r,align,c);};
 prism(g,mint,21,14,150,"PRISMA  LIMIT");
 box(control(Dither),val(Dither)>0?mint:panel);label("Dither  "+String(depths[int(val(Dither))]),control(Dither),13,val(Dither)>0?onlit:grey);
 box(control(Up),panel);label("UP   +"+String(val(Up),1)+" dB",control(Up),14,val(Up)>0?gold:ink);
 for(int i=0;i<4;i++){auto r=btn(i);box(r,i==0&&frozen?gold:panel);label(i==0?(frozen?"Retomar":"Congelar"):i==1?String("Linhas   v"):i==2?presets.label()+"   v":String("Reset LUFS"),r,15,i==0&&frozen?onlit:i==2&&presets.current.isNotEmpty()?mint:ink);}
 for(int k=0;k<2;k++){const bool lit=ab.onB==(k==1);box(abBtn(k),lit?mint:panel,6);label(k?"B":"A",abBtn(k),14,lit?onlit:grey);}
 int left=opened?385:18,offset=left-18;
 box({left,61,870-offset,630},dark,10);
 label("IN",{31+offset,66,32,21},13,grey);label("OUT",{75+offset,66,42,21},13,mint);label("REDUCTION",{130+offset,66,95,21},13,red);
 if(!opened)label(ticks?status:edit>=0?"Enter salva     /     Esc cancela     /     Apague o texto para remover":"Clique para marcar   /   Arraste a linha",{225,66,400,21},14,grey,false,Justification::centredRight);
 label("dBFS",{775,66,55,21},13,grey);
 for(int i=0;i<=48;i++){int yy=99+12*i;
 g.setColour(i%6==0?prisma::tema::neutro(0xff2c393f):prisma::tema::neutro(0xff162125));g.drawHorizontalLine(yy,30+offset,880);
 label(String(-i),{774,yy-6,42,12},12.5f,i%3?grey:ink,i%3==0);}
 if(!frozen){int p=meter.head.load();for(int i=0;i<800;i++){auto& t=meter.bars[(p+i)%800];a[i]=t.in.load();b[i]=t.out.load();gr[i]=t.gr.load();}}
 Graphics::ScopedSaveState scope(g);
 for(int i=offset;i<740;i++){int j=i+60;float x=30+i;
 g.setColour(prisma::tema::neutro(0xff475259));g.drawVerticalLine(int(x),y(a[j]),675);
 g.setGradientFill(ColourGradient(prisma::tema::ativo,0,106,prisma::tema::neutro(0xff123438),0,592,false));g.drawVerticalLine(int(x),y(b[j]),675);
 if(b[j]>.004f){g.setColour(mint);g.fillRect(x,y(b[j]),1.f,1.5f);}
 if(gr[j]>.001f){float v=y(1-gr[j]);g.setColour(red.withAlpha(.25f));g.drawVerticalLine(int(x),99,v);g.setColour(red);g.fillRect(x,v,1.f,2.f);}
 }
 for(int i=0;i<=48;i+=6){g.setColour(ink.withAlpha(.1f));g.drawHorizontalLine(99+i*12,30+offset,770);}
 auto lines=fx.lines();
 for(int i=0;i<=48;i++){if(lines[i].isEmpty()&&i!=hover)continue;int yy=99+12*i;bool active=i==hover;
 g.setColour(active?ink:gold);g.drawHorizontalLine(yy,30+offset,817);if(lines[i].isEmpty())continue;
 int width=std::min(245,70+8*lines[i].length());Rect tag(31+offset,yy-6,width,13);box(tag,active?ink:gold,2);
 label("  "+String(-i)+"   "+lines[i],tag,13,dark,true,Justification::centredLeft);}
 for(int i=0;i<2;i++){int x=823+i*28;float top=y(i?meter.r.load():meter.l.load());g.setGradientFill(ColourGradient(gold,0,99,mint,0,207,false));g.fillRect(float(x),top,23.f,675-top);}
 box({901,61,201,630},panel,10);
 label("LOUDNESS",{909,75,185,28},17,ink);
 float readings[]={meter.m.load(),meter.s.load(),meter.i.load(),db(meter.tp.load()),-db(1-meter.gr.load()),-db(1-meter.clip.load())};
 const char* labs[]={"M   /   400 ms","S   /   3 s","FAIXA   /   LUFS-I","MAX   /   dBTP","LIMIT   /   dB","CLIP   /   dB"};
 for(int k=0;k<6;k++){int yy=115+(k==2?0:k<2?k+1:k)*93;
 if(k==2)box({910,yy-5,183,90},prisma::tema::neutro(0xff123b34));
 label(labs[k],{907,yy,189,21},15,grey);label(number(readings[k]),{906,yy+19,191,49},38,k<3?mint:k==3?(readings[k]>val(Ceil)+.02f?red:ink):k==4?red:gold);
 if(k<3)label("LUFS",{910,yy+64,184,15},12,grey);}
 for(int id:{Boost,Ceil,Look,Atk,Rel,Style,Clip,TP,OS,More,Pure}){
 auto r=control(id);auto col=id==Ceil||id==Boost?gold:mint;
 if(id==Clip||id==TP||id==OS||id==Style||id==More||id==Pure){
 bool live=(id==TP||id==Clip||id==More||id==Pure)&&val(id)>.5f;
 box(r,live?mint:panel,5);String t=id==OS?"OS   "+String(1<<int(val(id)))+"x":id==Style?String(styles[int(val(id))]):id==Clip?"SOFT CLIP":id==More?"MAIS VOLUME":id==Pure?"LIMPO":"TRUE PEAK";
 if(id==Clip)t=live?"ON":"OFF";if(id==TP)t+=live?"   ON":"   OFF";
 label(t,r,id==TP||id==More||id==Pure?12:14,live?onlit:ink);continue;}
 bool big=id==Ceil||id==Boost;bool off=false;
 if(off)col=grey;
 box(r,id==Ceil?prisma::tema::neutro(0xff402d20):panel);
 label(String(spec[id].name).toUpperCase(),r.withHeight(28),14,off?grey:ink);
 String unit=(id==Look||id==Atk||id==Rel)?" ms":" dB";
 label((id==Boost&&val(id)>0?String("+"):String())+fx.par[id]->getCurrentValueAsText()+unit,r.translated(0,1),big?31:20,col);
 float width=r.getWidth()-24,x=r.getX()+12,yy=r.getBottom()-15;
 prisma::analog::slider(g,{x,yy-3,width,10},fx.par[id]->convertTo0to1(val(id)));
 }
  box({18,704,140,40},panel);label("SOFT CLIP",{18,704,140,40},15,ink);
 box({18,750,207,60},opened?mint:panel);
 label(String(curves[int(val(Curve))]).toUpperCase()+(opened?"   -":"   +"),{18,752,207,25},16,opened?onlit:mint);
 label("Drive "+String(val(Drive),1)+"   /   TH "+String(val(Threshold),1),{18,777,207,24},14,opened?onlit:grey);
 bool dl=meter.delta.load();
 box({opened?638:637,65,118,22},dl?red:panel,4);label(dl?"DELTA   ON":"DELTA",{637,65,118,22},13,dl?onlit:ink);
 if(opened)drawClip(g);switches(g);
 prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
 }
 int row(Point<int> p){if(solo||(opened&&clipBounds().contains(p)))return -1;return Rect(opened?397:30,93,opened?421:788,589).contains(p)?std::clamp((p.y-93)/12,0,48):-1;}
 int hit(Point<int> q){if(opened&&clipBounds().contains(q))return clipHit(q-clipBounds().getPosition());if(solo){for(int i=Wet;i<=Route;i++)if(control(i).contains(q))return i;return -1;}for(int i=0;i<N;i++)if(control(i).contains(q))return i;return -1;}
 void mouseMove(const MouseEvent& e)override{hover=row(e.getPosition());hint.move(e.getPosition(),drag>=0?String():hintAt(e.getPosition()));}
 void mouseExit(const MouseEvent&)override{hover=-1;hint.clear();}
 void mouseDown(const MouseEvent& e)override{
 finish(true);endEntry(true);auto q=e.getPosition();hint.clear();
 if(presetBtn().contains(q)){presetsMenu();return;}
 for(int k=0;k<2;k++)if(abBtn(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
 if(e.mods.isPopupMenu()&&row(q)<0){const int id=hit(q);if(id>=0&&id<N&&(id<NodeA||id>NodeC)){const bool cont=spec[id].step<1||spec[id].max>3;prisma::ui::controlMenu(this,fx.par[id],cont?std::function<void()>([this,id]{typeValue(id);}):std::function<void()>());}return;}
 if(!solo&&(Rect(18,704,140,40).contains(q)||Rect(18,750,207,60).contains(q))){opened=!opened;return;}
 if(!solo&&Rect(637,65,120,22).contains(q)){meter.audition=0;meter.delta=!meter.delta.load();return;}
 if(!solo){
 for(int k=0;k<2;k++)if(Rect(901+k*103,824,98,61).contains(q)){meter.delta=false;meter.audition=meter.audition.load()==k+1?0:k+1;return;}
 if(Rect(182,895,185,59).contains(q)){meter.learn=meter.learn.load()==2?0:1;return;}
 if(Rect(901,895,201,59).contains(q)&&meter.learn.load()==3&&meter.measured.load()>-70){put(Boost,estimate(meter.measured.load()));meter.learn=0;return;}
 }
 int i=row(q);
 if(i>=0){if(e.mods.isPopupMenu()){auto m=fx.lines();m[i].clear();fx.updateLines(m);return;}from=i;return;}
 if(!solo&&btn(0).contains(q)){frozen=!frozen;return;}
 if(!solo&&btn(1).contains(q)){PopupMenu m;m.addItem(1,String::fromUTF8("Salvar linhas…"));m.addItem(2,String::fromUTF8("Abrir linhas…"));m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[p=Component::SafePointer<Board>(this)](int k){if(p&&k)p->files(k==1);});return;}
 if(btn(3).contains(q)){meter.reset=true;info("LUFS e pico reiniciados");return;}
 int id=hit(q);if(id==-2){opened=false;return;}if(id<0)return;
 if(id>=100){put(Curve,id-100);return;}
 if(id>=NodeA&&id<=NodeC){if(val(Threshold)>=0)put(Threshold,-3);put(Curve,6);drag=id;fx.par[id]->beginChangeGesture();moveNode(q.y);return;}
 if(id==Style||id==Dither||id==Route){
 PopupMenu menu;for(int k=0;k<=spec[id].max;k++)menu.addItem(k+1,id==Route?routing[k]:id==Style?styles[k]:depths[k],true,k==int(val(id)));
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(control(id))),[p=Component::SafePointer<Board>(this),id](int k){if(k&&p)p->put(id,k-1);});return;}
 lineDrag=id==Threshold&&q.x-clipBounds().getX()<160;
 if(id==Style||id==OS||id==TP||id==Clip||id==More||id==Pure){put(id,(int(val(id))+1)%(int(spec[id].max)+1));return;}
 if(e.getNumberOfClicks()==2){put(id,spec[id].init);return;}
 drag=id;if(id==Boost)e.source.enableUnboundedMouseMovement(true);start=fx.par[id]->convertTo0to1(val(id));fx.par[id]->beginChangeGesture();if(lineDrag)moveLine(q.y);}
 void moveNode(int y){
 float value=(301-y+clipBounds().getY())*100.f/123;
 float lo=drag==NodeA?0.f:val(drag-1),hi=drag==NodeC?100.f:val(drag+1);
 value=std::clamp(value,std::min(lo,hi),std::max(lo,hi));
 fx.par[drag]->setValueNotifyingHost(fx.par[drag]->convertTo0to1(std::min(value,spec[drag].max)));
 }
 void moveLine(int y){float d=24-(y-clipBounds().getY()-177)/4.3f;fx.par[Threshold]->setValueNotifyingHost(fx.par[Threshold]->convertTo0to1(jlimit(-36.f,0.f,d)));}
 void mouseDrag(const MouseEvent& e)override{if(drag>=NodeA&&drag<=NodeC){moveNode(e.y);return;}if(from>=0)hover=row(e.getPosition());if(drag==Threshold&&lineDrag){moveLine(e.y);return;}if(drag>=0)fx.par[drag]->setValueNotifyingHost(jlimit(0.f,1.f,start-e.getDistanceFromDragStartY()/(drag==Boost?(e.mods.isShiftDown()?7000.f:2100.f):(e.mods.isShiftDown()?1700.f:320.f))));}
 void mouseUp(const MouseEvent& e)override{if(drag==Boost)e.source.enableUnboundedMouseMovement(false);if(drag>=0)fx.par[drag]->endChangeGesture();drag=-1;
 if(from<0)return;int i=row(e.getPosition()),src=from;from=-1;if(i<0)return;
 auto m=fx.lines();if(i==src||m[src].isEmpty()){begin(i);return;}
 if(m[i].isEmpty()){m[i]=m[src];m[src].clear();fx.updateLines(m);}else info(pt("Nível ocupado"));}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{int id=hit(e.getPosition());if(id>=0&&id<N&&(id<NodeA||id>NodeC)&&w.deltaY!=0)put(id,val(id)+(w.deltaY>0?1:-1)*spec[id].step);}
};
struct Editor:AudioProcessorEditor{
 Board board;
 Editor(Processor& p):AudioProcessorEditor(p),board(p){addAndMakeVisible(board);setResizable(true,true);setResizeLimits(solo?310:728,solo?659:630,board.getWidth()*2,board.getHeight()*2);getConstrainer()->setFixedAspectRatio(double(board.getWidth())/board.getHeight());setSize(solo?354:1008,solo?752:873);}
 void resized()override{board.setTransform(AffineTransform::scale(getWidth()/float(board.getWidth()),getHeight()/float(board.getHeight())));}
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
