// SPDX-License-Identifier: GPL-3.0-only
struct Editor:AudioProcessorEditor,private Timer{
 using Box=Rectangle<int>;using C=Colour;
 Processor&r;
 static constexpr int W=1040,H=636,ink=0x0a101a,panel=0x131e2d,soft=0x1d2b3e,white=0xeaf0fa,grey=0x9caec8,green=0x54e4be,orange=0xffab62,blue=0x86afff;
 struct Button{Box b;int id;};
 std::vector<Button> buttons;
 int drag=-1,linked=-1;float origin=0,other=0;bool more=false;double focus=60;
 // v10.2: cores pelo tema. Correct Pitch e Hard Tune usam o mesmo Violeta (o modo nao troca a cor do produto).
 C color(int n){return prisma::tema::troca(C(0xff000000|n),{{0x54e4be,prisma::tema::cor::active},{0xffab62,prisma::tema::cor::active},{0x86afff,prisma::tema::cor::focus},{0xff6578,prisma::tema::cor::clip},{0x0a101a,prisma::tema::cor::text},{0x304461,0x4a4060}});}
 // v15: presets por finalidade, A/B, dicas e medidores em dB. Tudo na thread da interface.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold inHold,outHold;
 static const std::vector<prisma::ui::Preset>& presetList(){static const std::vector<prisma::ui::Preset> l{
  // Regulagem do OnyxMC ao gravar: Correct Pitch, Speed 0,1 ms, Transition 10 ms, tolerancias desligadas, 100%, vibrato 100%,
  // Formant ligado, Mi menor natural, 440 Hz. Este preset muda tambem tom e escala.
  {"Produção","OnyxMC • Em 126 • 0.1 / 10","Correct Pitch 0,1 ms / 10 ms em Mi menor (também muda tom e escala)",{{Style,0},{Enable,1},{Speed,.1f},{Slide,10},{Amount,100},{Tol,0},{Hold,0},{Vib,1},{VDepth,100},{Formant,1},{Key,4},{Map,2},{Ref,440}}},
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
   case Amount:return u("Correction\nQuanto da correção é aplicada.");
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
   case -21:return u("Medidores\nPico de entrada e de saída em dBFS, com retenção do pico.");}
  if(id<=-100)return u("Nota ")+named(-100-id)+u("\nClique: ativa ou remove. Botão direito: escala, permitir, bloquear, subir, descer ou bypass.");
  if(id<0||id>=Count)return {};
  const bool choice=dynamic_cast<AudioParameterChoice*>(r.param[id])!=nullptr;
  return explain(id)+"\n"+(choice?u("Clique: escolhe  ·  Botão direito: MIDI Learn"):u("Arraste: ajusta  ·  Shift: fino  ·  Duplo clique: padrão  ·  Botão direito: digitar ou MIDI Learn"));}
 Editor(Processor& p):AudioProcessorEditor(p),r(p){
  buttons.reserve(70);setSize(W,H);setResizable(true,true);setResizeLimits(780,477,1560,954);getConstrainer()->setFixedAspectRatio(double(W)/H);startTimerHz(36);
  presets.keep=true;presets.lookup=[this](int i)->AudioProcessorParameter*{return i>=0&&i<Count?r.param[i]:nullptr;};
 }
 ~Editor()override{r.pressed=-1;r.arm=-1;}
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
  auto p=r.snapshot();bool hard=p.v[Style];int accent=hard?orange:green;
  prisma::ui::backdrop(g,color(accent),W,H);
  auto txt=[&](Box b,Str label,int c=white,float size=15,bool bold=false,int align=Justification::centred){
   g.setColour(color(c));g.setFont(Font(size,bold?Font::bold:Font::plain));prisma::ui::texto(g,label,b,align,color(c),.72f);};
  auto box=[&](Box b,int c,float radius=8){prisma::ui::boxAuto(g,b,color(c),radius,{color(green),color(orange),color(blue)},color(soft),color(panel));};
  auto btn=[&](Box b,Str text,int id,bool on=false,int c=0){box(b,on?(c?c:accent):soft);txt(b.reduced(4,0),text,on?ink:white,15,true);buttons.push_back({b,id});};
  auto label=[&](int i){return r.param[i]->getCurrentValueAsText();};
  auto field=[&](Box b,Str name,int id){
   box(b,soft);txt(b.withHeight(23),name,grey,13);txt(b.withTrimmedTop(18),label(id),white,16,true);buttons.push_back({b,id});};
  prism(g,color(accent),22,12,297,"PRISMA    AUTOTUNE");
  btn({329,12,142,38},"Correct Pitch",-10,!hard,green);btn({477,12,128,38},"Hard Tune",-11,hard,orange);
  btn({613,12,156,38},presets.label()+"   v",-18);btn({775,13,36,36},"A",-19,!ab.onB,blue);btn({815,13,36,36},"B",-20,ab.onB,blue);
  btn({859,13,64,36},p.v[Enable]?"ON":"OFF",Enable,p.v[Enable]);btn({929,13,89,36},more?"Voltar":"Ajustes",-12,more);
  field({22,65,125,54},"KEY",Key);field({155,65,302,54},"SCALE",Map);field({465,65,189,54},"VOICE",Voice);
  field({662,65,171,54},"REFERENCE",Ref);field({841,65,177,54},"OUTPUT",Level);
  box({22,132,996,202},panel);
  int n=r.heard,t=r.wanted;
  txt({38,145,114,20},"ENTRADA",grey,12,true);txt({37,166,116,46},named(n),white,31,true);
  txt({151,165,35,46},">",grey,23);txt({185,145,112,20},"ALVO",grey,12,true);txt({185,166,112,46},named(t),accent,31,true);
  txt({36,213,259,23},n>=0?Str(r.hz.load(),1)+" Hz":"Aguardando voz",grey,15);
  double correction=r.shift.load();
  txt({38,240,257,35},(correction>0?"+":"")+Str(correction,1)+" ct",accent,22,true);
  box({48,281,232,5},soft,2);
  float amt=clamp(correction,-100.,100.)*1.15;
  box({int(164+std::min(0.f,amt)),281,1+int(fabs(amt)),5},accent,2);g.setColour(color(white));g.drawVerticalLine(164,276,291);
  for(int i=0;i<2;i++){
   int x=36+i*132;float d=prisma::ui::toDb(float(i?r.output.load():r.input.load()));float hold=(i?outHold:inHold).update(d);
   txt({x,296,30,20},i?"OUT":"IN",grey,11,true);prisma::ui::meterBar(g,juce::Rectangle<float>(float(x+30),301.f,70.f,9.f),d,hold,color(accent),false,48,false);
   txt({x+100,296,34,20},prisma::ui::dbText(hold,-60),hold>-.5f?0xff6578:white,11,true);}
  buttons.push_back({{36,294,264,26},-21});
  {
   Graphics::ScopedSaveState save(g);g.reduceClipRegion(307,137,700,190);
   int center=int(round(focus));
   for(int j=-6;j<=6;j++){
    int y=231-14*j;g.setColour(color((center+j)%12==0?0x40536b:0x233247));g.drawHorizontalLine(y,352,1003);
    if(j%2==0)txt({307,y-8,45,16},named(center+j),grey,12);}
   for(int k=0;k<=5;k++){g.setColour(color(soft));g.drawVerticalLine(353+129*k,143,321);}
   int end=r.write.load();
   for(int layer:{2,0,1}){
    Path path;float prev=-1;
    for(int j=0;j<600;j++){
     float v=r.history[layer][(end+j)%600],x=353+1.073*j,y=231-14*(v-center);
     if(v>0){if(prev<0||fabs(v-prev)>3)path.startNewSubPath(x,y);else path.lineTo(x,y);}prev=v;
    }
    // v10.2: entrada pontilhada clara, alvo tracejado lavanda, saida (correcao) violeta solida
    g.setColour(color(layer==1?accent:layer?blue:white).withAlpha(layer==1?1.f:layer?.85f:.7f));
    if(layer==1)g.strokePath(path,PathStrokeType(2.3f));
    else{const float dot[]={1.6f,3.2f},dash[]={7.f,4.f};Path out;PathStrokeType(layer?1.5f:1.6f,PathStrokeType::curved,PathStrokeType::rounded).createDashedStroke(out,path,layer?dash:dot,2);g.fillPath(out);}
   }
   txt({591,138,134,20},"Voz",grey,13,true);txt({705,138,112,20},"Alvo",blue,13,true);txt({831,138,150,20},pt("Correção estimada"),accent,13,true);
  }
  if(!more){
   auto dial=[&](int x,int key,Str name){
    int i=p.bank(key);float a=r.param[i]->getValue();
    auto arc=[&](float amount,int c){Path ring;ring.addCentredArc(x,408,39,39,0,-2.42f,-2.42f+4.84f*amount,true);g.setColour(color(c));g.strokePath(ring,PathStrokeType(4,PathStrokeType::curved,PathStrokeType::rounded));};
    (void)arc;prisma::ui::knob(g,float(x),408.f,39,32,a,color(accent));
    Str shown=label(i);
    if(key==Speed||key==Slide){const int sy=(p.v[Style]?SpeedSyncFX:SpeedSync)+(key==Slide);if(p.v[sy]>0){const double ms=syncMs(int(p.v[sy]),r.bpm.load());shown=r.param[sy]->getCurrentValueAsText()+(ms>0?"  "+Str(ms,1)+" ms":"");}}
    txt({x-82,341,164,25},name,grey,16,true);txt({x-80,439,160,29},shown,white,19,true);buttons.push_back({{x-69,341,138,127},i});};
   dial(105,Speed,"Speed");dial(309,Slide,"Transition");dial(511,Amount,"Correction");dial(710,VDepth,"Vibrato");
   btn({177,391,56,34},"Link",Link,val(Link));
   btn({810,354,124,43},p.get(Formant)?"Formant ON":"Formant OFF",p.bank(Formant),p.get(Formant));btn({941,354,64,43},"Fino",Fine,p.v[Fine]&&p.get(Formant));
   btn({810,406,195,43},p.get(Vib)?"Vibrato   ON":"Vibrato   OFF",p.bank(Vib),p.get(Vib));
  }else{
   field({22,349,150,52},"Tolerance",p.bank(Tol));field({181,349,149,52},"Time",p.bank(Hold));
   if(val(Voice)==8){field({340,349,137,52},"Low",Low);field({486,349,137,52},"High",High);}
   else btn({340,349,283,52},Str(int(p.v[Low]))+" - "+Str(int(p.v[High]))+" Hz   /   Editar",-13);
   field({635,349,184,52},"Tone level",ToneVol);field({831,349,187,52},"Octaves",Group);
   btn({22,412,140,42},"Reference tone",Listen,val(Listen));btn({168,412,124,42},"Target MIDI",Target,val(Target));
   btn({298,412,124,42},"Learn scale",Learn,val(Learn));btn({428,412,124,42},"Reset notes",-14);
   btn({558,412,168,42},r.arm>=0?"Cancelar Learn":"Limpar MIDI",-15);
   field({732,412,140,42},"SPEED SYNC",p.v[Style]?SpeedSyncFX:SpeedSync);field({878,412,140,42},"TRANS. SYNC",p.v[Style]?SlideSyncFX:SlideSync);
  }
  txt({22,470,317,26},"NOTAS    /    "+named(12*(int(val(KeyOct))+1))+"  -  "+named(12*(int(val(KeyOct))+1)+23),grey,13,true,Justification::centredLeft);
  txt({345,470,535,26},r.arm>=0?"Mova um controlador MIDI":val(Target)?"Segure uma tecla para definir o alvo":val(Listen)?"Segure uma tecla para ouvir":pt("Clique para ativar ou remover   /   Botão direito para editar"),grey,14);
  btn({912,466,48,29},"-",-16);btn({969,466,49,29},"+",-17);
  int base=12*(1+int(p.v[KeyOct])),idx=0;
  prisma::auditoria::Camada teclado; // teclas pretas sobre as brancas, de proposito
  for(int black=0;black<=1;black++){
   idx=0;
   for(int j=0;j<24;j++){
    int k=base+j,pc=k%12,st=p.state(k);bool dark=pc==1||pc==3||pc==6||pc==8||pc==10;
    int x=23+71*idx;if(!dark)idx++;
    if(black!=int(dark))continue;
    Box b=dark?Box(x-22,503,42,58):Box(x,503,68,94);
    // v13: marfim nas brancas da escala, preto laqueado nas pretas, LED violeta no alto da tecla ativa
    int fill=r.active==k||t==k?accent:st==1?(dark?0x2c2536:0xefe7d4):dark?0x0b0a10:0x2a2433;
    box(b.expanded(2),ink,6);box(b,fill,5);
    if(fill==0xefe7d4){g.setGradientFill(ColourGradient(juce::Colours::white.withAlpha(.35f),0,float(b.getY()),juce::Colours::black.withAlpha(.10f),0,float(b.getBottom()),false));g.fillRoundedRectangle(b.toFloat().reduced(1),4);}
    if(st>=1){const float lx=float(b.getCentreX()),ly=float(b.getY()+8);g.setColour(prisma::analog::cor::led.withAlpha(.25f));g.fillEllipse(lx-6,ly-4,12,8);g.setColour(prisma::analog::cor::led);g.fillRoundedRectangle(lx-5,ly-2,10,4,2);}
    txt(b.withTop(b.getBottom()-25),Str(nn[pc])+(st==3?" +":st==4?" -":st==5?" /":""),fill==accent?ink:fill==0xefe7d4?0x08070d:grey,14,true);
    if(n==k)box({b.getCentreX()-10,b.getBottom()-29,20,3},blue,1);
    buttons.push_back({b,-100-k});
   }
  }
  txt({23,602,990,29},hard?"HARD TUNE    /    Efeito marcado     |     Ajustes independentes":"CORRECT PITCH    /    Voz solo     |     Arraste para ajustar     |     Shift para ajuste fino",grey,14);
  prisma::ui::drawHint(g,hint,{0,0,W,H},color(accent));
 }
 int hitAt(Point<int> q){for(auto b=buttons.rbegin();b!=buttons.rend();++b)if(b->b.contains(q))return b->id;return -1;}
 Point<int> logical(const MouseEvent&e){return {e.x*W/std::max(1,getWidth()),e.y*H/std::max(1,getHeight())};}
 int hit(const MouseEvent&e){return hitAt(logical(e));}
 void mouseMove(const MouseEvent&e)override{auto q=logical(e);const int id=hitAt(q);hint.move(q,id==-1?Str():hintFor(id));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 void mouseDown(const MouseEvent&e)override{
  int i=hit(e);bool menu=e.mods.isRightButtonDown();repaint();hint.clear();
  if(i==-18){presets.menu(this,r,presetList());return;}
  if(i==-19||i==-20){if(ab.onB!=(i==-20))ab.toggle(r);return;}
  auto options=PopupMenu::Options().withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1});
  if(i<=-100){
   int k=-100-i;
   if(menu){
    PopupMenu m;int n=1;for(auto text:{"Usar escala","Permitir","Bloquear","Subir","Descer","Bypass"})m.addItem(n++,text);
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
   PopupMenu m;m.addItem(1,"MIDI Learn");m.addItem(2,"Remover MIDI");m.addItem(3,"Restaurar");
   if(!dynamic_cast<AudioParameterChoice*>(p))m.addItem(4,"Digitar valor");
   m.showMenuAsync(options,[safe=SafePointer<Editor>(this),i,options](int x){
    if(!safe||!x)return;
    if(x==1)safe->r.arm=i;
    if(x==2)for(auto&z:safe->r.cc)if(z==i+1)z=0;
    if(x==3){auto*q=safe->r.param[i];safe->put(i,q->convertFrom0to1(q->getDefaultValue()));}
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
 void mouseUp(const MouseEvent&)override{
  r.pressed=-1;for(int i:{drag,linked})if(i>=0)r.param[i]->endChangeGesture();
  drag=linked=-1;
 }
 void mouseDoubleClick(const MouseEvent&e)override{
  int i=hit(e);if(i<0)return;auto*p=r.param[i];if(!dynamic_cast<AudioParameterChoice*>(p))put(i,p->convertFrom0to1(p->getDefaultValue()));
 }
 void mouseWheelMove(const MouseEvent&e,const MouseWheelDetails&w)override{
  int i=hit(e);if(i<0)return;auto*p=r.param[i];if(!dynamic_cast<AudioParameterChoice*>(p))put(i,p->convertFrom0to1(jlimit(0.f,1.f,p->getValue()+w.deltaY*.1f)));
 }
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
