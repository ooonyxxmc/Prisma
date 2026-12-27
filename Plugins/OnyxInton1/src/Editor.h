// SPDX-License-Identifier: GPL-3.0-only
struct Editor:AudioProcessorEditor,private Timer{
 using Box=Rectangle<int>;using C=Colour;
 Processor&r;
 static constexpr int W=1040,H=636;
 struct Button{Box b;int id;};
 // Campo de valor de um knob: clique digita. O codigo do botao e o do parametro mais DIGITA.
 static constexpr int DIGITA=10000;
 TextEditor field;int edit=-1,toque=-1;Box toqueBox;
 void digitar(int i,Box b){edit=i;const float k=getWidth()/float(W);field.setBounds((b.toFloat()*k).toNearestInt());field.applyFontToAllText(Font(16*k,Font::bold));field.setText(Str(val(i),r.param[i]->getNormalisableRange().interval>=1?0:2));field.setVisible(true);field.grabKeyboardFocus();field.selectAll();}
 void finish(bool ok){const int i=edit;if(i<0)return;edit=-1;const Str s=field.getText().replaceCharacter(',','.');field.setVisible(false);
  if(ok&&s.containsAnyOf("0123456789")){const auto& n=r.param[i]->getNormalisableRange();put(i,n.snapToLegalValue(jlimit(n.start,n.end,s.getFloatValue())));}}
 std::vector<Button> buttons;
 int drag=-1,linked=-1;float origin=0,other=0;bool more=false;double focus=60;
 // v15: presets por finalidade, A/B, dicas e medidores em dB. Tudo na thread da interface.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold inHold,outHold;
 static const std::vector<prisma::ui::Preset>& presetList(){static const std::vector<prisma::ui::Preset> l{
  // Regulagem do OnyxMC ao gravar: Correct Pitch, Speed 0,1 ms, Transition 10 ms, tolerancias desligadas, 100%, vibrato 100%,
  // Formant ligado, Mi menor natural, 440 Hz. Este preset muda tambem tom e escala.
  {"Produção","OnyxMC • Em 126 • 0.1 / 10","Correct Pitch 0,1 ms / 10 ms em Mi menor (também muda tom e escala)",{{Style,0},{Enable,1},{Speed,.1f},{Slide,10},{Amount,100},{Tol,0},{Hold,0},{Vib,1},{VDepth,100},{Formant,1},{Fine,1},{Key,4},{Map,2},{Ref,440}}},
  {"Produção","Efeito robótico","Hard Tune instantâneo",{{Style,1},{Enable,1},{SpeedFX,.1f},{SlideFX,.1f},{AmountFX,100},{TolFX,0},{HoldFX,0},{VibFX,0}}},
  {"Produção","Trap melódico","Hard Tune rápido com transição curta",{{Style,1},{Enable,1},{SpeedFX,4},{SlideFX,25},{AmountFX,100},{TolFX,0},{VibFX,0}}},
  {"Produção","Correção firme","Correct Pitch rápido, afinação evidente",{{Style,0},{Enable,1},{Speed,6},{Slide,60},{Amount,100},{Tol,5},{Hold,20},{Vib,1}}},
  {"Mixagem","Voz natural","corrige sem aparecer",{{Style,0},{Enable,1},{Speed,25},{Slide,120},{Amount,85},{Tol,15},{Hold,45},{Vib,1},{VDepth,100}}},
  {"Mixagem","Backing vocals","afinação justa para dobras e coros",{{Style,0},{Enable,1},{Speed,12},{Slide,80},{Amount,100},{Tol,8},{Hold,30},{Vib,1},{VDepth,70}}},
  {"Mixagem","Voz solo expressiva","preserva vibrato e deslizes",{{Style,0},{Enable,1},{Speed,40},{Slide,160},{Amount,70},{Tol,20},{Hold,60},{Vib,1},{VDepth,120}}}};return l;}
 static int baseOf(int i){return i>=SpeedFX&&i<=FormantFX?i-SpeedFX+Speed:i>=SpeedSyncFX?i-SpeedSyncFX+SpeedSync:i;}
 static Str explain(int i){
  auto u=[](const char*t){return Str::fromUTF8(t);};
  switch(baseOf(i)){
   case Style:return u("Modo\nCorrect Pitch: correção natural. Hard Tune: efeito marcado, com ajustes próprios.");
   case Key:return u("Tom\nTônica da escala. Trocar o tom limpa as notas editadas.");
   case Map:return u("Escala\nNotas permitidas. Uma nota fora dela vai para a mais próxima.");
   case Voice:return u("Faixa da voz\nLimita a detecção à faixa do cantor e evita erro de oitava.");
   case Low:return u("Mínimo (Hz)\nNota mais grave que a detecção aceita (faixa Custom).");
   case High:return u("Máximo (Hz)\nNota mais aguda que a detecção aceita (faixa Custom).");
   case Speed:return u("Speed\nTempo para chegar na nota. Baixo: robótico. Alto: natural.");
   case Slide:return u("Transition\nTempo da passagem de uma nota para a outra.");
   case Amount:return u("Correction\nQuanto da correção é aplicada, como um Dry/Wet: 100% afina por inteiro, 0% deixa a voz como veio.");
   case Tol:return u("Tolerance\nDesvio, em cents, deixado sem correção.");
   case Hold:return u("Tolerance time\nQuanto tempo o desvio pode durar antes da correção.");
   case Vib:return u("Vibrato\nPreserva o vibrato natural em vez de achatá-lo.");
   case VDepth:return u("Vibrato depth\nQuanto do vibrato original é mantido.");
   case Formant:return u("Formant\nMantém o timbre da voz ao corrigir.");
   case Ref:return u("Referência\nAfinação do Lá 4 (440 Hz por padrão).");
   case Level:return u("Output\nGanho de saída.");
   case Enable:return u("Correção\nLiga ou desliga a correção. A latência continua a mesma.");
   case Link:return u("Link\nSpeed e Transition se movem juntos.");
   case Group:return u("Octaves\nAll: a nota editada vale em todas as oitavas. Single: só naquela.");
   case Listen:return u("Reference tone\nSegure uma tecla para ouvir a nota de referência.");
   case ToneVol:return u("Tone level\nVolume do tom de referência.");
   case Target:return u("Target MIDI\nA tecla segurada (ou nota MIDI) vira o alvo da correção.");
   case Learn:return u("Learn scale\nAprende a escala com o que está sendo cantado.");
   case KeyOct:return u("Oitava do teclado\nQuais oitavas o teclado mostra.");
   case Fine:return u("Fino\nPreservação de timbre mais precisa, com mais CPU.");
   case SpeedSync:return u("Speed sync\nSpeed em fração do compasso, pelo BPM do host (1/16 a 126 BPM = 119 ms). Off: vale o ms do botão. Sem BPM do host, também.");
   case SlideSync:return u("Transition sync\nTransition em fração do compasso, pelo BPM do host. T = tercina. Off: vale o ms do botão.");}
  return u("Nota\nClique: ativa ou remove. Botão direito: escala, permitir, bloquear, subir, descer ou bypass.");}
 Str hintFor(int id){
  if(id>=DIGITA)return explain(id-DIGITA)+"\n"+Str::fromUTF8("Clique para digitar o valor.");
  auto u=[](const char*t){return Str::fromUTF8(t);};
  switch(id){
   case -10:return u("Correct Pitch\nCorreção natural para voz solo, com os ajustes do modo natural.");
   case -11:return u("Hard Tune\nEfeito marcado, com ajustes independentes do Correct Pitch.");
   case -12:return u("Ajustes\nTolerância, faixa, tom de referência, MIDI e aprendizado de escala.");
   case -13:return u("Faixa em Hz\nPassa a faixa para Custom e mostra os campos Low e High.");
   case -14:return u("Reset notes\nApaga as notas editadas no teclado e volta à escala.");
   case -15:return u("MIDI Learn\nCancela o aprendizado ou limpa todos os controles MIDI vinculados.");
   case -16:case -17:return u("Oitava do teclado\nMostra oitavas mais graves ou mais agudas.");
   case -18:return u("Presets\nPontos de partida para produção e mixagem. Mudam só a correção: tom, escala e notas ficam como estão. \"Desfazer preset\" volta ao som anterior.");
   case -19:case -20:return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
   case -21:return u("Medidores\nPico de entrada e de saída em dBFS, com retenção do pico.");
   case -22:return u("Nota e correção\nA nota para onde a voz está indo e quanto o plugin está movendo agora, em cents (100 cents = 1 semitom).");}
  if(id<=-100)return u("Nota ")+named(-100-id)+u("\nClique: ativa ou remove. Botão direito: escala, permitir, bloquear, subir, descer ou bypass.");
  if(id<0||id>=Count)return {};
  const bool choice=dynamic_cast<AudioParameterChoice*>(r.param[id])!=nullptr;
  return explain(id)+"\n"+(choice?u("Clique: escolhe  ·  Botão direito: MIDI Learn"):u("Arraste: ajusta  ·  Shift: fino  ·  Clique no valor: digita  ·  Duplo clique: padrão  ·  Botão direito: MIDI Learn"));}
 Editor(Processor& p):AudioProcessorEditor(p),r(p){
  buttons.reserve(90);addChildComponent(field);field.setJustification(Justification::centred);field.setInputRestrictions(9,"0123456789.,-+");
  field.onReturnKey=[this]{finish(true);};field.onFocusLost=[this]{finish(true);};field.onEscapeKey=[this]{finish(false);};const int largura_=std::max(W,prisma::ui::inicial(W,H));setSize(largura_,roundToInt(double(largura_)*H/W));setResizable(true,true);setResizeLimits(780,477,1560,954);getConstrainer()->setFixedAspectRatio(double(W)/H);startTimerHz(36);
  presets.keep=true;presets.lookup=[this](int i)->AudioProcessorParameter*{return i>=0&&i<Count?r.param[i]:nullptr;};
 }
 ~Editor()override{finish(false);r.pressed=-1;r.arm=-1;}
 float val(int i){return r.raw[i]->load();}
 void put(int i,float v){auto*p=r.param[i];if(val(i)==v)return;p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}
 void clear(){for(int i=Keys;i<Fine;i++)put(i,0);}
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
 if(!isShowing())return;
#endif
  int bits=r.learned.exchange(0);
  if(bits&&val(Learn))for(int i=0;i<12;i++)if(bits&(1<<i))put(Keys+i,1);
  int note=r.heard;if(note>=0&&fabs(note-focus)>5)focus+=.12*(note-focus);
  if(ritmo.pede(prisma::ui::estado(*this,{focus,double(r.heard.load())}),r.atividade.recente()))repaint();
 }
 void value(int id,int v){
  if(id==Map||id==Key)clear();
  if(id==Voice&&v==8){auto p=r.snapshot();put(Low,p.v[Low]);put(High,p.v[High]);}
  if(id==Learn&&v){clear();put(Map,13);}
  put(id,v);
 }
 void editNote(int k,int action){
  if(val(Group)){for(int n=k%12;n<128;n+=12)put(Octaves+n,0);put(Keys+k%12,action);}
  else put(Octaves+k,action);
 }
 void paint(Graphics&g)override{auto cronometro_=ritmo.mede();
  g.addTransform(AffineTransform::scale(getWidth()/float(W),getHeight()/float(H)));buttons.clear();
  namespace A=prisma::analog;namespace U=prisma::ui;using F=juce::Rectangle<float>;
  auto p=r.snapshot();const bool hard=p.v[Style];
  const C branco=prisma::tema::texto,cinza=prisma::tema::legenda,luz=prisma::tema::ativo.brighter(.45f);
  U::backdrop(g,luz,W,H);
  auto txt=[&](Box b,Str s,C c,float size=15,int just=Justification::centred,float espaco=0){U::rotulo(g,s,b,size,c,espaco,just,.72f);};
  auto btn=[&](Box b,Str s,int id,bool on=false,float h=15){U::tecla(g,b,s,on,h);buttons.push_back({b,id});};
  auto label=[&](int i){return r.param[i]->getCurrentValueAsText();};
  // campo de menu ou de numero, com a seta dupla de escolha
  auto campo=[&](Box b,int id){A::chip(g,b.toFloat(),false,false);const bool menu=dynamic_cast<AudioParameterChoice*>(r.param[id])!=nullptr;
   txt(b.withTrimmedLeft(6).withTrimmedRight(menu?20:6),label(id),luz,16);
   if(menu){const float x=float(b.getRight()-13),y=float(b.getCentreY());Path q;q.addTriangle(x-5,y-3,x+5,y-3,x,y-10);q.addTriangle(x-5,y+3,x+5,y+3,x,y+10);g.setColour(branco);g.fillPath(q);}
   buttons.push_back({b,id});};
  auto campoNome=[&](Box b,Str s,int id){txt(b.withHeight(20),s,branco,13);campo(b.withTrimmedTop(21),id);};
  prism(g,luz,21,10,300,"PRISMA    AUTOTUNE");
  btn({332,9,150,40},"CORRECT PITCH",-10,!hard,14);btn({488,9,126,40},"HARD TUNE",-11,hard,14);
  U::topo(g,{636,9,196,40},presets.current,{844,9,44,40},{894,9,44,40},ab.onB);
  buttons.push_back({{636,9,196,40},-18});buttons.push_back({{844,9,44,40},-19});buttons.push_back({{894,9,44,40},-20});
  btn({950,9,70,40},p.v[Enable]?"ON":"OFF",Enable,p.v[Enable]);
  const int n=r.heard,t=r.wanted;const double correction=r.shift.load();
  if(!more){
   auto dial=[&](int x,int key,Str nome){
    const int i=p.bank(key);Str shown=label(i);
    if(key==Speed||key==Slide){const int sy=(p.v[Style]?SpeedSyncFX:SpeedSync)+(key==Slide);if(p.v[sy]>0){const double ms=syncMs(int(p.v[sy]),r.bpm.load());shown=r.param[sy]->getCurrentValueAsText()+(ms>0?"  "+Str(ms,1)+" ms":"");}}
    const Box valor(x-70,264,140,32);
    U::peca(g,{x-88,70,176,24},nome,float(x),178.f,76.f,r.param[i]->getValue(),valor,shown,18);
    buttons.push_back({{x-76,102,152,152},i});buttons.push_back({valor,i+DIGITA});};
   dial(108,Speed,"SPEED");dial(292,Slide,"TRANSITION");dial(748,Amount,"CORRECTION");dial(932,VDepth,"VIBRATO");
   // reguas com as chaves Link e Vibrato
   auto regua=[&](Box b,Str nome,int id,bool on){A::chip(g,b.toFloat(),false,false);for(int x:{b.getX()+14,b.getRight()-14})A::parafuso(g,float(x),float(b.getCentreY()),4.f);
    const auto chave=b.withSizeKeepingCentre(64,b.getHeight()-10);
    txt({b.getX()+22,b.getY(),chave.getX()-b.getX()-34,b.getHeight()},nome,branco,14,Justification::centredRight,.05f);
    A::chave(g,chave.toFloat(),on);
    txt({chave.getRight()+13,b.getY(),66,b.getHeight()},on?"ON":"OFF",on?A::cor::led:cinza,12,Justification::centredLeft,.05f);
    buttons.push_back({b,id});};
   regua({32,306,336,34},"LINK",Link,val(Link));regua({672,306,336,34},"VIBRATO",p.bank(Vib),p.get(Vib));
   // visor: arco de -50 a +50 cents com a correcao de agora, nota de destino, nota cantada e medidores
   A::visor(g,{386,68,268,274});buttons.push_back({{391,73,258,192},-22});
   const float cx=520,cy=232;const bool vivo=n>=0;const float cents=vivo?float(clamp(correction,-50.,50.)):0;
   for(int k=-20;k<=20;k++){const float a=k*.0485f;const bool meio=k==0,aceso=vivo&&(cents>=0?k>=0&&k*2.5f<=cents+1.25f:k<=0&&k*2.5f>=cents-1.25f);
    const juce::Point<float> c(cx,cy);const auto u=c.getPointOnCircumference(meio?120.f:122.f,a),v=c.getPointOnCircumference(meio?146.f:138.f,a);
    if(k%10==0 && !meio){
     g.setColour(juce::Colours::white.withAlpha(.68f));
     g.drawLine({c.getPointOnCircumference(140.f,a),c.getPointOnCircumference(145.f,a)},2.5f);
    }
    if(aceso){g.setColour(A::cor::led.withAlpha(.28f));g.drawLine({u,v},9.f);}
    g.setColour(meio?Colours::white:aceso?C(0xfff3b4ff):A::cor::led.withAlpha(.42f));g.drawLine({u,v},meio?4.5f:4.f);}
   if(vivo){
    const auto pt=juce::Point<float>(cx,cy).getPointOnCircumference(115.f,cents*.0194f);
    g.setColour(juce::Colour(0xffffcf78));g.fillEllipse(pt.x-3,pt.y-3,6,6);
   }
   txt({396,172,44,18},"-50",cinza,13);txt({600,172,44,18},"+50",cinza,13);
   {const Str nota=named(t);if(vivo&&t>=0){ColourGradient halo(A::cor::led.withAlpha(.26f),520,162,juce::Colours::transparentBlack,520,250,true);g.setGradientFill(halo);g.fillEllipse(432,74,176,176);}txt({420,122,200,78},nota,vivo&&t>=0?C(0xffeeb0ff):cinza,68);}
   txt({410,202,220,28},(correction>0?"+":"")+Str(correction,1)+" ct",luz,21);
   txt({400,232,240,22},vivo?"VOICE  "+named(n)+"    "+Str(r.hz.load(),1)+" Hz":Str("Waiting for voice"),cinza,14);
   g.setColour(C(0xff3a2f44));g.fillRect(404,262,232,1);
   for(int i=0;i<2;i++){const int y=272+30*i;const float d=U::toDb(float(i?r.output.load():r.input.load())),h=(i?outHold:inHold).update(d);
    txt({398,y,34,22},i?"OUT":"IN",cinza,13);U::meterBar(g,F(436,float(y+5),150,12),d,h,luz,false,48,false);txt({592,y,48,22},U::dbText(h,-60),h>-.5f?prisma::tema::erro:branco,13);}
   buttons.push_back({{396,268,248,62},-21});
  }else{
   A::bandeja(g,{16,68,1008,276});
   txt({48,75,420,24},hard?"SETTINGS  /  HARD TUNE":"SETTINGS  /  CORRECT PITCH",branco,15,Justification::centredLeft,.05f);
   campoNome({34,104,176,58},"TOLERANCE",p.bank(Tol));campoNome({222,104,176,58},"TOLERANCE TIME",p.bank(Hold));
   campoNome({422,104,284,58},"SPEED SYNC",p.v[Style]?SpeedSyncFX:SpeedSync);campoNome({722,104,284,58},"TRANSITION SYNC",p.v[Style]?SlideSyncFX:SlideSync);
   if(val(Voice)==8){campoNome({34,172,176,58},"MIN HZ",Low);campoNome({222,172,176,58},"MAX HZ",High);}
   else{txt({34,172,364,20},"VOICE RANGE",branco,13);btn({34,193,364,37},Str(int(p.v[Low]))+" - "+Str(int(p.v[High]))+" Hz   /   Edit",-13);}
   campoNome({422,172,284,58},"OCTAVES",Group);campoNome({722,172,284,58},"TONE LEVEL",ToneVol);
   btn({34,254,186,40},"Reference tone",Listen,val(Listen));btn({230,254,186,40},"Target MIDI",Target,val(Target));
   btn({426,254,186,40},"Learn scale",Learn,val(Learn));btn({622,254,186,40},"Reset notes",-14);btn({818,254,188,40},r.arm>=0?"Cancel Learn":"Clear MIDI",-15);
   txt({34,304,972,26},pt("Passe o mouse para ver o que cada ajuste faz"),cinza,14);
  }
  // Teclado: tres oitavas, marfim e preto laqueado; o LED de cima mostra a nota permitida, a tecla violeta e a nota de agora.
  const int base=12*(1+int(p.v[KeyOct]));
  g.setColour(C(0xff08060a));g.fillRoundedRectangle(14,350,1012,176,5);g.setColour(juce::Colours::white.withAlpha(.16f));g.drawRoundedRectangle(14.5f,350.5f,1011,175,5,1);
  prisma::auditoria::Camada teclado; // teclas pretas sobre as brancas, de proposito
  for(int black=0;black<=1;black++){
   int idx=0;
   for(int j=0;j<36;j++){
    const int k=base+j,pc=k%12,st=p.state(k);const bool dark=pc==1||pc==3||pc==6||pc==8||pc==10;
    const int x=16+48*idx;if(!dark)idx++;
    if(black!=int(dark))continue;
    const Box b=dark?Box(x-15,368,30,92):Box(x+1,368,46,154);const F q=b.toFloat();const bool agora=r.active==k||t==k;
    prisma::auditoria::superficie(g,q);prisma::auditoria::controle(g,q,false,agora);
    if(!dark){
     g.setGradientFill(ColourGradient(agora?C(0xffe9b6ff):C(0xfff6f0e2),0,q.getY(),agora?C(0xffb25ce0):C(0xffe2d8c4),0,q.getBottom(),false));g.fillRoundedRectangle(q,4);
     g.setGradientFill(ColourGradient(juce::Colours::black.withAlpha(.45f),0,q.getY(),juce::Colours::transparentBlack,0,q.getY()+16,false));g.fillRect(q.withHeight(16));
     g.setColour(juce::Colours::white.withAlpha(.65f));g.fillRect(q.getX()+1,q.getY()+4,1.2f,q.getHeight()-10);g.setColour(juce::Colours::black.withAlpha(.22f));g.fillRect(q.getRight()-1.6f,q.getY(),1.6f,q.getHeight()-4);
     g.setGradientFill(ColourGradient(C(0x00ffffff),0,q.getBottom()-19,C(0x75ffffff),0,q.getBottom()-4,false));
     g.fillRoundedRectangle(q.withTrimmedTop(q.getHeight()-19).withTrimmedBottom(4),2);
     g.setColour(agora?C(0xff652080):C(0xff9d927f));g.fillRoundedRectangle(q.getX()+1,q.getBottom()-4,q.getWidth()-2,3,1.5f);
    }else{
     g.setColour(juce::Colours::black.withAlpha(.15f));g.fillRoundedRectangle(q.translated(4,4).expanded(1),4);
     g.setColour(juce::Colours::black.withAlpha(.35f));g.fillRoundedRectangle(q.translated(2.5f,3),3);g.setColour(C(0xff050406));g.fillRoundedRectangle(q,3);
     const F topo=q.reduced(3.5f,0).withTrimmedBottom(13);g.setGradientFill(ColourGradient(agora?C(0xffc77aee):C(0xff3b373e),topo.getX(),0,agora?C(0xff6f2b98):C(0xff141216),topo.getRight(),0,false));g.fillRoundedRectangle(topo,2);
     g.setColour(juce::Colours::white.withAlpha(agora?.55f:.22f));g.fillRect(topo.getX()+1,topo.getBottom()-1.5f,topo.getWidth()-2,1.5f);
    }
    // LED no friso acima da tecla
    const F led(q.getCentreX()-(dark?6:8),355,dark?12.f:16.f,7);const bool on=st>=1&&st!=2;
    g.setColour(C(0xff1b1520));g.fillRoundedRectangle(led.expanded(1.5f),2);
    if(on){g.setColour(A::cor::led.withAlpha(.30f));g.fillRoundedRectangle(led.expanded(3),4);}
    g.setColour(on?C(0xffe69bff):C(0xff34293c));g.fillRoundedRectangle(led,1.5f);
    if(!dark||st>=3)txt(dark?b.withTop(b.getBottom()-36).withHeight(18):b.withTop(b.getBottom()-28).withHeight(20),dark?(st==3?"+":st==4?"-":"/"):Str(nn[pc])+(pc==0?Str(k/12-1):Str())+(st==3?"+":st==4?"-":st==5?"/":""),dark?Colours::white:C(0xff241a2b),13);
    if(n==k){g.setColour(dark?Colours::white:C(0xff6a1f96));g.fillRoundedRectangle(q.getCentreX()-9,q.getBottom()-(dark?18:34),18,3,1.5f);}
    buttons.push_back({b,-100-k});
   }
  }
  // Rodape preto com os campos da musica
  {const F r(3,558,W-6,75);g.setGradientFill(ColourGradient(C(0xff1f1d21),0,r.getY(),C(0xff131115),0,r.getBottom(),false));g.fillRoundedRectangle(r,4);g.setColour(juce::Colours::black);g.fillRect(3,557,W-6,1);g.setColour(juce::Colours::white.withAlpha(.16f));g.fillRect(3,558,W-6,1);
   for(int x:{14,W-14})for(int y:{571,621})A::parafuso(g,float(x),float(y),4.5f);}
  txt({24,530,200,24},"NOTES  "+named(base)+" - "+named(base+35),branco,13,Justification::centredLeft);
  txt({230,530,650,24},r.arm>=0?"Mova um controlador MIDI":val(Target)?"Segure uma tecla para definir o alvo":val(Listen)?"Segure uma tecla para ouvir":pt("Clique na tecla para permitir ou bloquear   /   Botão direito para editar"),branco,13);
  btn({922,529,46,26},"-",-16);btn({974,529,46,26},"+",-17);
  auto par=[&](int x,int wNome,int wCampo,Str nome,int id){txt({x,574,wNome,42},nome,branco,14,Justification::centred,.04f);campo({x+wNome+4,574,wCampo,42},id);};
  par(26,40,72,"KEY",Key);par(150,58,204,"SCALE",Map);par(424,58,116,"VOICE",Voice);par(610,44,112,"REF",Ref);par(778,68,96,"OUTPUT",Level);
  btn({954,574,64,42},more?"BACK":"SETTINGS",-12,more,12);
  prisma::ui::drawHint(g,hint,{0,0,W,H},luz);
 }
 int hitAt(Point<int> q){for(auto b=buttons.rbegin();b!=buttons.rend();++b)if(b->b.contains(q))return b->id;return -1;}
 Point<int> logical(const MouseEvent&e){return {e.x*W/std::max(1,getWidth()),e.y*H/std::max(1,getHeight())};}
 int hit(const MouseEvent&e){return hitAt(logical(e));}
 void mouseMove(const MouseEvent&e)override{auto q=logical(e);const int id=hitAt(q);hint.move(q,id==-1?Str():hintFor(id));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void mouseDown(const MouseEvent&e)override{
  finish(true);int i=hit(e);const bool menu=e.mods.isRightButtonDown();repaint();hint.clear();toque=-1;
  if(i>=DIGITA){i-=DIGITA;if(!menu){for(auto& b:buttons)if(b.id==i+DIGITA)digitar(i,b.b);return;}}
  if(i==-18){presets.menu(this,r,presetList());return;}
  if(i==-19||i==-20){if(ab.onB!=(i==-20))ab.toggle(r);return;}
  auto options=PopupMenu::Options().withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1});
  if(i<=-100){
   int k=-100-i;
   if(menu){
    PopupMenu m;int n=1;for(auto text:{"Use scale","Allow","Block","Up","Down","Bypass"})m.addItem(n++,text);
    m.showMenuAsync(options,[safe=SafePointer<Editor>(this),k](int x){if(safe&&x)safe->editNote(k,x-1);});
   }else if(val(Listen)||val(Target))r.pressed=k;
   else editNote(k,r.snapshot().state(k)==1?2:1);
   return;
  }
  if(i<0){
   if(i==-10||i==-11)put(Style,-10-i);
   if(i==-12)more=!more;
   if(i==-13)value(Voice,8);
   if(i==-14)clear();
   if(i==-15){if(r.arm>=0)r.arm=-1;else for(auto& cc:r.cc)cc=0;}
   if(i==-16||i==-17)put(KeyOct,jlimit(1,5,int(val(KeyOct))+(i==-16?-1:1)));
   return;
  }
  auto*p=r.param[i];
  if(menu){
   PopupMenu m;m.addItem(1,"MIDI Learn");m.addItem(2,"Remove MIDI");m.addItem(3,"Reset");
   if(!dynamic_cast<AudioParameterChoice*>(p))m.addItem(4,"Type value");
   m.showMenuAsync(options,[safe=SafePointer<Editor>(this),i,options](int x){
    if(!safe||!x)return;
    if(x==1)safe->r.arm=i;
    if(x==2)for(auto&z:safe->r.cc)if(z==i+1)z=0;
    if(x==3){auto*q=safe->r.param[i];safe->put(i,q->convertFrom0to1(q->getDefaultValue()));}
    if(x==4)for(auto& b:safe->buttons)if(b.id==i+DIGITA||b.id==i&&b.b.getHeight()<60){safe->digitar(i,b.b);return;}
    if(x==4){
     auto*ed=new TextEditor;ed->setSize(128,32);ed->setText(Str(safe->val(i),2));ed->selectAll();
     auto&call=CallOutBox::launchAsynchronously(std::unique_ptr<Component>(ed),options.getTargetScreenArea(),nullptr);
     ed->onReturnKey=[safe,i,ed,&call]{if(safe)safe->put(i,ed->getText().replaceCharacter(',', '.').getFloatValue());call.dismiss();};
     ed->onEscapeKey=[&call]{call.dismiss();};ed->grabKeyboardFocus();
    }
   });return;
  }
  if(auto*c=dynamic_cast<AudioParameterChoice*>(p)){
   if(c->choices.size()==2){value(i,!val(i));return;}
   PopupMenu m;int k=0;for(auto&name:c->choices){++k;m.addItem(k,name,true,int(val(i))+1==k);}
   m.showMenuAsync(options,[safe=SafePointer<Editor>(this),i](int v){if(safe&&v)safe->value(i,v-1);});return;
  }
  for(auto& b:buttons)if(b.id==i&&b.b.getHeight()<60){toque=i;toqueBox=b.b;} // campo sem knob: clique parado digita, arrastar ajusta
  drag=i;origin=p->getValue();p->beginChangeGesture();
  auto s=r.snapshot();
  if(val(Link)&&(i==s.bank(Speed)||i==s.bank(Slide))){
   linked=i==s.bank(Speed)?i+1:i-1;other=r.param[linked]->getValue();r.param[linked]->beginChangeGesture();
  }
  if(i==s.bank(VDepth))put(s.bank(Vib),1);
 }
 void mouseDrag(const MouseEvent&e)override{
  if(r.pressed>=0&&hit(e)<=-100)r.pressed=-100-hit(e);
  if(drag<0)return;
  float d=-e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1600.f:220.f);
  r.param[drag]->setValueNotifyingHost(jlimit(0.f,1.f,origin+d));
  if(linked>=0)r.param[linked]->setValueNotifyingHost(jlimit(0.f,1.f,other+d));
  repaint();
 }
 void mouseUp(const MouseEvent& e)override{
  r.pressed=-1;for(int i:{drag,linked})if(i>=0)r.param[i]->endChangeGesture();
  drag=linked=-1;
  if(toque>=0&&e.getDistanceFromDragStart()<3&&e.getNumberOfClicks()<2)digitar(toque,toqueBox);toque=-1;
 }
 void mouseDoubleClick(const MouseEvent&e)override{
  finish(false);int i=hit(e);if(i>=DIGITA)i-=DIGITA;if(i<0)return;auto*p=r.param[i];if(!dynamic_cast<AudioParameterChoice*>(p))put(i,p->convertFrom0to1(p->getDefaultValue()));
 }
 void mouseWheelMove(const MouseEvent&e,const MouseWheelDetails&w)override{
  int i=hit(e);if(i>=DIGITA)i-=DIGITA;if(i<0)return;auto*p=r.param[i];if(!dynamic_cast<AudioParameterChoice*>(p))put(i,p->convertFrom0to1(jlimit(0.f,1.f,p->getValue()+w.deltaY*.1f)));
 }
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
