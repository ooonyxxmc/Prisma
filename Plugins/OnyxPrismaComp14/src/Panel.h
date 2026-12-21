// SPDX-License-Identifier: GPL-3.0-only
struct Panel:AudioProcessorEditor,private Timer{
 int slot=0,handle=-1,paired=-1;
 bool rangeDrag=false;
 int bandColour(int j){
  constexpr int palette[]={0x63ebce,0xffbd77,0xce9cff,0x6bbaff,0xff829b};
  return palette[int(v(j+Chan))];
 }
 float fpos(float hz){return 612+546*log(hz/20.)/log(1000.);}
 float fromPos(float x){return 20*pow(1000.,std::clamp((x-612.)/546.,0.,1.));}
 void slideLimit(int x){
  auto*p=rack.pars[handle];float hz=fromPos(x);
  hz=handle<paired?std::min(hz,v(paired)-1):std::max(hz,v(paired)+1);
  p->setValueNotifyingHost(p->convertTo0to1(hz));repaint();
 }
 static constexpr int keyY=519,cutY=582; // centro das duas faixas do Sidechain
 bool scPage=false;float bar[2]{-90,-90},mark[2]{-90,-90};
 void openSC(bool open){
  if(open&&!v(RouteSC))set(RouteSC,1);
  scPage=open;rack.page=open?slot+1:0;rack.listen=-1;rack.monitor=-1;repaint();
 }
 void loadSC(int i){
  rack.monitor=-1;rack.listen=-1;
  for(int j=SC0;j<Total;j++)if(j<Ext||j>=Ext+4)if(auto*p=rack.pars[j])set(j,p->convertFrom0to1(p->getDefaultValue()));
  auto setupLane=[&](int j,int input,float lo,float hi,float from,float to,float amount,float attack,int sync){
   set(j+On,1);set(j+Pick,input);set(j+Low,lo);set(j+High,hi);set(j+Freq,from);set(j+Q,to);
   set(j+prism::Range,amount);set(j+Atk,attack);set(j+prism::Grid,sync);
  };
  if(i==0)setupLane(SC0,0,30,170,20,145,5,.5,9);
  if(i==1)setupLane(SC0,0,30,180,40,260,3.5,1,9);
  if(i==2)setupLane(SC0,0,20,125,20,200,3,7,7);
  if(i==3)setupLane(SC0,0,25,180,20,285,4,2,7);
  if(i==4){
   setupLane(SC0,3,30,180,45,270,3,.5,9);
   setupLane(SC1,4,20,120,20,150,3,6,7);
  }
  if(i==5)setupLane(SC0,0,120,7800,900,4700,3,8,7);
  slot=0;openSC(true);if(!v(RouteSC))set(RouteSC,1);
 }
 Rack& rack;int s=IS_EQ?0:2,drag=-1,second=-1;float init=0;
 using Box=Rectangle<int>;struct Hit{Box b;int key;};
 std::vector<Hit> hits;
 static constexpr int W=1200,H=740;
 static constexpr int mint=0x63ebce,gold=0xffbd77,white=0xe7edf8,grey=0x98aac2,bg=0x0c111c,surf=0x192335;
 using C=juce::Colour;
 int accent=IS_EQ?mint:gold;
 Values alternate{};bool isB=false,stored=false;
 C col(int c){return C(0xff000000u|c);}
 float spectrum[2][1024]{};int pos=0;
 Str message;int timeout=0;
 // v15: dicas, presets por finalidade e A/B.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;
 struct Entry{int group;const char* name;const char* note;int code;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Voz agressiva","FET 76 a 4:1, ataque rápido",11},{0,"Voz suave","Opto 2A, nivelamento lento",2},{0,"Kick > 808","o 808 cede ao kick (sidechain 3/4)",4},{0,"Bateria com punch","Clean 4:1, ataque de 30 ms deixa o transiente",12},
  {1,"Mix Bus","Clean 2:1, release no tempo, detector RMS",5},{1,"Baixo controlado","Clean 4:1, ataque de 10 ms",13},{1,"Grupo de instrumentos","Clean 2:1, joelho macio",14},
  {2,"Master cola leve","Clean 1,5:1, RMS, até 3 dB de redução",15},{2,"Master picos","Clean 4:1, rápido, até 4 dB",16},{2,"Master paralelo","Clean 3:1 com 30% de mix",17}};return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(Str::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,Str::fromUTF8(l[k].name)+Str::fromUTF8("  —  ")+Str::fromUTF8(l[k].note),true,presets.current==Str::fromUTF8(l[k].name));m.addSubMenu(Str::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,Str::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,Str::fromUTF8("Padrão de fábrica (Reset)"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001){presets.revert(rack);s=int(v(Order));}
  else{presets.undo=prisma::ui::snapshot(rack);const auto& l=entries();const bool factory=r==9002;preset(factory?0:l[size_t(r-1)].code);presets.current=factory?Str():Str::fromUTF8(l[size_t(r-1)].name);}
  extra=false;repaint();}
 Str hintFor(int key){
  auto u=[](const char*t){return Str::fromUTF8(t);};
  switch(key){
   case -60:return u("Presets\nPontos de partida por finalidade: produção, mixagem e masterização. Reset e \"Desfazer preset\" ficam no fim do menu.");
   case -61:case -62:return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
   case -8:return u("Compressor\nPágina principal: modelo, tempos, threshold e medidores.");
   case -9:return u("Sidechain\nDuas faixas que reduzem só uma região de frequência, disparadas pelo próprio sinal ou pelas entradas 3/4.");
   case -10:return u("Ouvir envio\nOuve o sinal que dispara a faixa selecionada.");case -11:return u("SC Delta\nOuve só o que o sidechain está tirando.");
   case -12:case -13:return u("Faixa do sidechain\nSeleciona a faixa 1 ou 2 para editar.");case -14:return u("Toda a faixa\nA redução vale de 20 Hz a 20 kHz.");
   case -16:return u("Detalhes\nMostra Range, Knee, Hold, Makeup e o canal do detector.");case -17:return u("Só SC\nO compressor principal está desligado. Clique para religar.");
   case -18:return u("Linha do threshold\nArraste para cima ou para baixo para ajustar o threshold no gráfico.");
   case -31:case -32:case -33:return u("Onde reduzir\nArraste as pontas: só esta região de frequência é reduzida.");
   case -34:case -35:case -36:return u("O que dispara\nArraste as pontas: só esta região do sinal de disparo aciona a redução.");
   case -50:return u("Pico de saída\nMaior pico desde o último clique. Vermelho: passou de 0 dBFS. Clique para zerar.");
   case -51:return u("Saturação de projeto antigo\nEste projeto usa a saturação da versão antiga. Clique para desligar.");
   case -52:return u("Ganho do detector\nO detector recebe ganho extra. Clique para zerar.");case -53:return u("Hard knee\nJoelho duro: a compressão começa de uma vez no threshold.");}
  if(key<=-40&&key>=-45)return u("Preset de sidechain\nMonta as duas faixas para este caso de uso.");
  if(key<0||!rack.pars[key])return {};
  Str t;const int k=key<Wet||key>=SC0&&key<Ext?(key<Wet?key:key-SC0)%Count:-1;const bool sc=key>=SC0&&key<Ext;
  switch(k){
   case On:t=sc?u("Liga ou desliga esta faixa do sidechain."):u("Liga ou desliga o estágio selecionado.");break;
   case Shape:t=u("Ratio do FET (4:1 a All) ou modo do Opto (Compress ou Limit).");break;case Gain:t=u("Ganho depois da compressão (makeup), em dB.");break;
   case Chan:t=u("Onde a compressão age: Stereo, Mid, Side, Left ou Right.");break;case Thresh:t=u("Nível a partir do qual a compressão começa.");break;
   case Ratio:t=u("Quanto o sinal acima do threshold é reduzido. 2:1 suave, 10:1 forte.");break;
   case Atk:t=u("Velocidade de reação. Lento deixa passar o transiente (punch); rápido segura picos.");break;
   case Rel:t=u("Tempo para a compressão soltar. Pode seguir o BPM em Sync.");break;case Knee:t=u("Transição em volta do threshold: 0 = duro, maior = mais suave.");break;
   case prism::Range:t=u("Máximo de redução permitida, em dB.");break;case Hold:t=u("Segura a redução antes de começar a soltar.");break;
   case Source:t=u("Interno: o próprio sinal dispara. Externo: as entradas 3/4.");break;case Trim:t=u("Ganho só no detector: o som não muda, a reação sim.");break;
   case Pick:t=u("Canal que o detector ouve.");break;case Link:t=u("Quanto os dois lados reagem juntos.");break;case Mode:t=u("Peak reage a picos; RMS, à média (mais musical).");break;
   case prism::Grid:t=u("Release no tempo da música (1/2 a 1/64). Manual: em ms.");break;case Makeup:t=u("Auto compensa o volume perdido na compressão.");break;
   case Action:t=u("Compress, Expand (abaixa o que fica sob o threshold), Upward (sobe o que é baixo) ou Gate.");break;
   case Parallel:t=u("Mistura da compressão com o sinal sem ela.");break;case AutoR:t=u("Auto: quanto maior a redução, mais lenta a volta.");break;
   case Freq:case Q:t=u("Ponta da região reduzida pelo sidechain.");break;case Low:case High:t=u("Ponta da região que dispara o sidechain.");break;
   case prism::Colour:t=u("Saturação herdada de projeto antigo.");break;
   default:
    if(key==Wet)t=u("Proporção do sinal comprimido (compressão paralela abaixo de 100%).");else if(key==Output)t=u("Ganho final, em dB.");
    else if(key==Order)t=u("FET 76: rápido e agressivo. Opto 2A: lento e suave. Clean: transparente, com todos os ajustes.");
    else if(key==Delta)t=u("Ouve só o que a compressão está tirando.");else if(key==Clock)t=u("Tempo do host ou BPM manual para o Sync.");
    else if(key==Manual)t=u("BPM usado quando o tempo é manual.");else if(key==Ahead)t=u("Olha alguns ms à frente para pegar o pico (soma latência).");
    else if(key==RouteSC)t=u("Só Comp, só o sidechain, ou os dois.");}
  const bool choice=dynamic_cast<AudioParameterChoice*>(rack.pars[key])!=nullptr;
  return rack.pars[key]->getName(40)+"   "+display(key)+"\n"+t+(t.isEmpty()?"":"\n")+(choice?u("Clique: escolhe"):u("Arraste: ajusta  ·  Shift: fino  ·  Duplo clique: padrão  ·  Botão direito: digitar"));}
 void mouseMove(const MouseEvent&e)override{hint.move({px(e),py(e)},drag>=0?Str():hintFor(hit(e)));}
 void mouseExit(const MouseEvent&)override{hint.clear();}
 Panel(Rack&r):AudioProcessorEditor(r),rack(r){slot=std::max(0,r.page.load()-1);scPage=r.page>0;if(!IS_EQ)s=int(v(Order));setSize(W,H);setResizable(true,true);setResizeLimits(840,518,1800,1110);getConstrainer()->setFixedAspectRatio(double(W)/H);startTimerHz(50);hits.reserve(90);}
 ~Panel()override{rack.monitor=-1;rack.listen=-1;}
 float v(int i){return rack.val(i);}
 float local(int i){return v(s*Count+i);}
 // Um so controle de saida: ate +12 dB no parametro antigo, o resto no novo.
 float outDb(){return v(Output)+(IS_EQ?0:v(Ext));}
 void set(int i,float val){
  if(!IS_EQ&&i==Output){put(Output,std::min(val,12.f));put(Ext,std::max(0.f,val-12));return;}
  put(i,val);}
 void put(int i,float val){if(v(i)==val)return;if(auto*p=rack.pars[i]){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(val));p->endChangeGesture();}}
 void reset(){for(int k=0;k<(IS_EQ?int(Total):Ext+4);k++)if(k<RouteSC||k>=Ext)if(auto*p=rack.pars[k])set(k,p->convertFrom0to1(p->getDefaultValue()));rack.listen=-1;}
 void select(int i){s=i;rack.listen=-1;}
 void preset(int a){
  std::fill_n(deleted,N,false);reset();if(!IS_EQ)set(RouteSC,0);if(!a){select(IS_EQ?0:2);return;}
  if(IS_EQ){
   select(0);for(int i=0;i<N;i++)set(i*Count+On,0);
   auto band=[&](int i,int type,float hz,float gain,float q,float amount=0,bool ext=false){
    int b=i*Count;set(b+On,1);set(b+Shape,type);set(b+Freq,hz);set(b+Gain,gain);set(b+Q,q);set(b+prism::Range,amount);set(b+Source,ext);set(b+Thresh,-30);
    if(ext){set(b+Free,1);set(b+Low,90);set(b+High,8000);}
   };
   if(a==1){band(0,3,78,0,.707);band(1,0,290,-1,1.1,-2);band(2,0,3200,1,1,-1.5);band(3,2,11000,1.5,.7);}
   if(a==2){band(0,0,7200,0,2,-6);set(Atk,.5);set(Rel,65);}
   if(a==3){band(0,0,2300,0,.72,-4,true);set(Atk,7);}
   if(a==4){band(0,0,65,0,.95,-5,true);set(Atk,.6);set(Low,30);set(High,180);}
   if(a==5){band(0,3,100,0,.707);set(Chan,2);band(1,2,10500,.7,.7);set(Count+Chan,2);}
  }else{
   select(a==2?1:a==11?0:a>=4?2:0);set(Order,s);
   // v15: presets por finalidade (estagio Clean = 2, FET = 0)
   const int c=2*Count;
   if(a==11){set(Shape,0);set(Thresh,-24);set(Atk,.25);set(Rel,90);}
   if(a==12){set(c+Ratio,4);set(c+Atk,30);set(c+Rel,80);set(c+Thresh,-20);set(c+Knee,4);}
   if(a==13){set(c+Ratio,4);set(c+Atk,10);set(c+Rel,120);set(c+Thresh,-22);}
   if(a==14){set(c+Ratio,2);set(c+Atk,30);set(c+Rel,200);set(c+Thresh,-20);set(c+Knee,8);}
   if(a==15){set(c+Ratio,1.5);set(c+Atk,30);set(c+Rel,300);set(c+Thresh,-16);set(c+Knee,10);set(c+Mode,1);set(c+prism::Range,3);}
   if(a==16){set(c+Ratio,4);set(c+Atk,3);set(c+Rel,120);set(c+Thresh,-10);set(c+Knee,2);set(c+prism::Range,4);}
   if(a==17){set(c+Ratio,3);set(c+Atk,20);set(c+Rel,150);set(c+Thresh,-26);set(Wet,30);}
   if(a==4){set(2*Count+Source,1);set(2*Count+Free,1);set(2*Count+Low,30);set(2*Count+High,180);set(2*Count+Atk,.2);set(2*Count+prism::Grid,7);set(2*Count+prism::Range,6);set(2*Count+Thresh,-27);}
   if(a==5){set(2*Count+Ratio,2);set(2*Count+Atk,30);set(2*Count+Free,1);set(2*Count+prism::Grid,5);set(2*Count+prism::Range,2);set(2*Count+Mode,1);}
  }
 }
 void timerCallback()override{
  if(timeout>0)--timeout;
  if(IS_EQ){
   using Z=std::complex<float>;Z z[2048];int end=rack.head;
   for(int c=0;c<2;c++){
    for(int i=0,j=0;i<2048;i++){z[j]=rack.ring[c][(end-2048+i)&8191].load()*(.5f-.5f*cosf(.00306796158f*i));int k=1024;while(k&&(j&k)){j^=k;k>>=1;}j|=k;}
    for(int m=1;m<2048;m*=2){Z w=std::polar(1.f,-3.14159265f/m);for(int k=0;k<2048;k+=2*m){Z u=1;for(int j=k;j<k+m;j++){Z t=z[j+m]*u;z[j+m]=z[j]-t;z[j]+=t;u*=w;}}}
    for(int i=0;i<1024;i++)spectrum[c][i]=.84f*spectrum[c][i]+.16f*std::abs(z[i])/512;
   }
  }else{s=int(v(Order));
   for(int c=0;c<2;c++){bar[c]=std::max(float(db(rack.top[c].exchange(0))),bar[c]-.5f);mark[c]=db(rack.held[c]);}}
  repaint();
 }
 float energy(int c,float hz){
  float y=0;int n=0;for(int i=1;i<1024;i++){float f=i*rack.fs/2048;if(f>hz*.68&&f<hz*1.48){y+=spectrum[c][i]*spectrum[c][i];n++;}}
  return db(sqrt(y/std::max(n,1)));
 }
 void match(){
  float d[8]{},avg=0;int n=0;
  for(int i=0;i<8;i++){auto a=energy(0,fc(i)),b=energy(1,fc(i));if(a>-78&&b>-78){d[i]=b-a;avg+=d[i];n++;}else d[i]=999;}
  if(n<4){message="Match   /   Play main + external reference on 3/4";timeout=100;return;}
  reset();select(0);for(int i=0;i<8;i++){set(i*Count+On,1);set(i*Count+Gain,d[i]==999?0:std::clamp(.5f*(d[i]-avg/n),-4.f,4.f));}
 }
 bool extra=false,thresholdDrag=false;
 struct Cached {double data[321]{},sr=0,hz=0,q=0,gain=0,blend=0;int type=-1,n=0;};
 Cached curves[N];double omega[321]{},rate=0;
 bool deleted[N]{};
 int px(const MouseEvent&e){return int(e.x*double(W)/getWidth());}
 int py(const MouseEvent&e){return int(e.y*double(H)/getHeight());}
 float xx(double f){return 52+1096*log(f/20)/log(1000);}
 float yy(double g){return 300-8.5*g;}
 float ty(double d){return 121-4.25*std::clamp(d,-72.,0.);}
 double bpm(){return v(Clock)?v(Manual):rack.tempo.load();}
 double synced(int j){return prism::release(v(j+prism::Grid),v(j+Rel),bpm()*(fine(j)?2:1));}
 bool fine(int j){return !IS_EQ&&v(j+prism::Grid)>=11&&v(fineOf(j))>0;}
 float my(float d){return 140+(6-std::clamp(d,-60.f,6.f))*4.3f;}
 void clearPeaks(){for(int c=0;c<2;c++){rack.held[c]=0;mark[c]=-90;}}
 int base(){return scPage?SC0+slot*Count:(IS_EQ?s:int(v(Order)))*Count;}
 Str display(int id){
  int j=base();
  if(!IS_EQ&&id==j+Rel&&v(j+prism::Grid))return Str(synced(j),2)+" ms";
  if(!IS_EQ&&id==Output)return (outDb()>0?"+":"")+Str(outDb(),1)+" dB";
  if(!IS_EQ&&id==j+prism::Grid&&fine(j))return v(id)>11?"1/128 T":"1/128";
  if(!IS_EQ&&id==j+AutoR)return v(id)?"Auto":"Manual";
  return rack.pars[id]->getCurrentValueAsText();
 }
 void dynamic(int j,bool on){
  if(on){if(v(j+Shape)>2)set(j+Shape,0);set(j+On,1);if(!v(j+prism::Range))set(j+prism::Range,-4);}
  else{set(j+prism::Range,0);set(j+Source,0);set(j+Free,0);}
 }
 void addAt(int x,int y){
  for(int j=0;j<N;j++)if(!v(j*Count+On)){
   select(j);deleted[j]=false;int z=j*Count;
   for(int i=z;i<z+Count;i++)if(auto*p=rack.pars[i])set(i,p->convertFrom0to1(p->getDefaultValue()));
   set(z+Freq,20*pow(1000.,std::clamp((x-52)/1096.,0.,1.)));
   set(z+Gain,std::clamp((300-y)/8.5,-24.,24.));set(z+On,1);repaint();return;
  }
 }
 void bandMenu(const MouseEvent&e,int j){
  PopupMenu m,sh,channels;bool dyn=v(j+prism::Range)!=0;
  m.addItem(1,dyn?"Make Static":"Make Dynamic");
  if(dyn)m.addItem(2,"Sidechain externo  3/4",true,v(j+Source));
  m.addSeparator();
  for(int id:{Shape,Chan}){
   auto*c=dynamic_cast<AudioParameterChoice*>(rack.pars[j+id]);int i=0;
   for(auto t:c->choices){(id==Shape?sh:channels).addItem((id==Shape?10:20)+i,t,true,v(j+id)==i);i++;}
  }
  m.addSubMenu("Shape",sh);m.addSubMenu("Stereo / Mid / Side",channels);
  m.addSeparator();m.addItem(3,v(j+On)?"Desativar":"Ativar");m.addItem(4,"Excluir banda");
  m.showMenuAsync(PopupMenu::Options().withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),[safe=SafePointer<Panel>(this),j,dyn](int n){
   if(!safe||!n)return;
   if(n==1)safe->dynamic(j,!dyn);
   if(n==2){safe->set(j+Source,!safe->v(j+Source));safe->extra=safe->v(j+Source);}
   if(n==3)safe->set(j+On,!safe->v(j+On));
   if(n==4){safe->deleted[j/Count]=true;safe->set(j+On,0);safe->dynamic(j,false);for(int k=0;k<N;k++)if(safe->v(k*Count+On)){safe->select(k);break;}}
   if(n>=10&&n<20){safe->set(j+Shape,n-10);if(n>=13)safe->dynamic(j,false);}
   if(n>=20)safe->set(j+Chan,n-20);
   safe->repaint();
  });
 }
 void paint(Graphics& g)override{
  g.addTransform(AffineTransform::scale(getWidth()/float(W),getHeight()/float(H)));
  hits.clear();prisma::ui::backdrop(g,col(accent),W,H);int b=base();
  auto rect=[&](Box r,int c,float rad=7){if(c==surf)prisma::ui::card(g,r,rad,1);else if(c==0x101927)prisma::ui::card(g,r,rad,0);else prisma::ui::tinted(g,r.toFloat(),col(c),rad);};
  auto txt=[&](Box r,Str str,int colour=white,float size=15,bool bold=false,int align=Justification::centred){
   g.setColour(col(colour));g.setFont(Font(size,bold?Font::bold:Font::plain));g.drawFittedText(str,r,align,1,.75f);};
  auto button=[&](Box r,Str label,int id,bool lit=false,int c=0){
   const C tone=col(c?c:accent);prisma::ui::button(g,r.toFloat(),tone,lit);txt(r.reduced(3,0),label,lit?prisma::ui::onLit(tone).getARGB()&0xffffff:white,15,true);hits.push_back({r,id});};
  auto field=[&](Box r,Str label,int id){
   auto*p=rack.pars[id];if(!p)return;
   rect(r,surf);txt(r.withHeight(23),label,grey,14);txt(r.withTrimmedTop(18),display(id),dynamic_cast<AudioParameterChoice*>(p)?accent:white,16,true);hits.push_back({r,id});};
  auto dial=[&](int x,int y,int id,Str name,int color=0){
   auto*p=rack.pars[id];if(!p)return;int c=color?color:accent;
   float amount=p->getValue();if(!IS_EQ&&id==b+Rel&&v(b+prism::Grid))amount=p->convertTo0to1(float(synced(b)));
   if(!IS_EQ&&id==Output)amount=(outDb()+24)/48;
   auto arc=[&](float a,int cc){Path t;t.addCentredArc(x,y,29,29,0,-2.42f,-2.42f+4.84f*a,true);g.setColour(col(cc));g.strokePath(t,PathStrokeType(4,PathStrokeType::curved,PathStrokeType::rounded));};
   (void)arc;float origin=0;if(auto*rp=dynamic_cast<RangedAudioParameter*>(p)){auto&nr=rp->getNormalisableRange();if(nr.start<0&&nr.end>0)origin=rp->convertTo0to1(0);}
   prisma::ui::knob(g,float(x),float(y),29,23,amount,col(c),origin);
   txt({x-66,y-57,132,22},name,grey,15);txt({x-68,y+31,136,24},display(id),white,17,true);hits.push_back({{x-60,y-57,120,112},id});
  };
  prismLogo(g,col(accent),20,12,212,"PRISMA    COMP");
  if(IS_EQ){
   const char* names[]={"Reset","Vocal","De-esser","Voz > Beat","Kick > 808"};
   for(int i=0;i<5;i++)button({242+i*113,14,106,34},names[i],-20-i);
   button({829,14,119,34},"Match EXT",-6);button({1064,14,112,34},"Delta",Delta,v(Delta),gold);
   rect({20,65,1160,472},0x101927);
   for(int c=0;c<(local(Source)?2:1);c++){
    Path p;p.startNewSubPath(52,505);float sr=rack.fs;
    for(int k=1;k<1024;k++){double hz=k*sr/2048;if(hz<20||hz>20000)continue;p.lineTo(xx(hz),505-4.7*std::clamp(88+db(spectrum[c][k]),0.,90.));}
    p.lineTo(1148,505);p.closeSubPath();g.setGradientFill(ColourGradient(col(c?gold:0x7eacd4).withAlpha(.46f),0,130,col(c?gold:0x7eacd4).withAlpha(.045f),0,510,false));g.fillPath(p);
    g.setColour(col(c?gold:0x87b1d2).withAlpha(.55f));g.strokePath(p,PathStrokeType(1.2f));
   }
   for(int f:{20,30,50,70,100,150,200,300,500,700,1000,1500,2000,3000,5000,7000,10000,15000,20000}){
    int x=xx(f);g.setColour(col(0x233043));g.drawVerticalLine(x,75,507);
    txt({x-24,508,48,22},f>=1000?Str(f/1000.,f==1500?1:0)+"k":Str(f),grey,13);}
   for(int j=-24;j<=24;j+=6){g.setColour(col(j?0x233043:0x627089));g.drawHorizontalLine(yy(j),47,1149);txt({1148,int(yy(j))-10,31,20},Str(j),grey,13);}
   int active[N],count=0;for(int i=0;i<N;i++)if(v(i*Count+On))active[count++]=i;
   using Z=std::complex<double>;Path path;double sr=rack.fs;
   if(rate!=sr){rate=sr;for(int k=0;k<=320;k++)omega[k]=tan(3.14159265*std::min(.475,20*pow(1000.,k/320.)/sr));}
   double sumBins[321]{},live[321]{},limit[321]{};
   for(int a=0;a<count;a++){
    int i=active[a],j=i*Count;auto&cache=curves[i];
    double gain=v(j+Gain);
    int type=v(j+Shape),n=type==3||type==4?1+int(v(j+Slope)):1;
    double hz=v(j+Freq),q0=v(j+Q),blend=v(j+Parallel)*.01;
    if(cache.sr!=sr||cache.hz!=hz||cache.q!=q0||cache.gain!=gain||cache.type!=type||cache.n!=n||cache.blend!=blend){
     cache.sr=sr;cache.hz=hz;cache.q=q0;cache.gain=gain;cache.type=type;cache.n=n;cache.blend=blend;
     double pre=tan(3.14159265*std::min(.475,hz/sr)),A=amp(.5*gain);
     for(int k=0;k<=320;k++){
      Z u(0,omega[k]/pre),h=1;
     for(int z=0;z<n;z++){
      double q=n==1?q0:.5/cos((2*z+1)*3.14159265/(4*n));
      Z t=type==1?u*sqrt(A):type==2?u/sqrt(A):u;
      Z D=t*t+t/q+1.;
      switch(type){
       case 0:h*=(t*t+t*A/q+1.)/(t*t+t/(A*q)+1.);break;
       case 1:h*=(t*t+t*A/q+A*A)/D;break;
       case 2:h*=(t*t*A*A+t*A/q+1.)/D;break;
       case 3:h*=t*t/D;break;case 4:h/=D;break;case 5:h*=(1.+t*t)/D;break;case 6:h*=t/q/D;break;case 7:h*=(t*t-t/q+1.)/D;break;
      }
     }
     
      cache.data[k]=db(abs(1.+(h-1.)*blend));
     }
    }
    for(int k=0;k<=320;k++)sumBins[k]+=cache.data[k];
    if(type<3&&v(j+prism::Range)!=0){
     double q=focusedQ(q0),pre=tan(3.14159265*std::min(.475,hz/sr));
     double rg=v(j+prism::Range),reduction=std::copysign(double(rack.gr[i].load()),rg);
     double m=amp(.5*rg),now=amp(.5*reduction);
     for(int k=0;k<=320;k++){
      double u=omega[k]/pre,term=(1-u*u)*q/u,t=term*term;
      auto bell=[&](double A){return 10*log10((t+A*A)/(t+1/(A*A)));};
      double amount=bell(now);live[k]+=amount;
      limit[k]+=i==s?bell(m):amount;
     }
    }
   }
   bool dyn=local(prism::Range)&&local(Shape)<3;
   int toneSelected=bandColour(b);
   Path ceiling,region;
   auto Y=[&](int k,double offset){return yy(std::clamp(sumBins[k]+offset,-25.,25.));};
   for(int k=0;k<=320;k++){
    float x=52+k*3.425f,y=Y(k,live[k]),maxY=Y(k,limit[k]);
    if(!k){path.startNewSubPath(x,y);ceiling.startNewSubPath(x,maxY);region.startNewSubPath(x,maxY);}
    else {path.lineTo(x,y);ceiling.lineTo(x,maxY);region.lineTo(x,maxY);}
   }
   if(dyn&&local(On)){
    for(int k=320;k>=0;k--)region.lineTo(52+k*3.425f,Y(k,0));
    region.closeSubPath();g.setColour(col(toneSelected).withAlpha(.18f));g.fillPath(region);
    g.setColour(col(toneSelected).withAlpha(.82f));g.strokePath(ceiling,PathStrokeType(1.6f));
   }
   g.setColour(col(white));g.strokePath(path,PathStrokeType(2.3f));
   for(int i=0;i<N;i++)if(v(i*Count+On)||(i==s&&!deleted[i])){
    int j=i*Count,x=int(xx(v(j+Freq))),y=int(yy(v(j+Shape)>=3?0:v(j+Gain)));
    int tone=!v(j+On)?grey:bandColour(j);
    if(v(j+prism::Range)&&v(j+Shape)<3){
     int bin=std::clamp(int((x-52)/3.425+.5),0,320);
     int dest=std::clamp(int(Y(bin,i==s?limit[bin]:v(j+prism::Range))),82,505);
     int dx=x>1100?x-29:x+29;
     if(i==s){
      g.setColour(col(tone));g.drawLine(x,dest,dx,dest,1.5f);
      rect({dx-9,dest-6,18,12},tone,4);g.setColour(col(bg));g.drawHorizontalLine(dest,dx-5,dx+5);
      hits.push_back({{dx-13,dest-11,26,22},-19});
     }
     g.setColour(col(tone).withAlpha(.52f));g.drawLine(x,y,x,dest,4);g.drawHorizontalLine(dest,x-7,x+7);}
    g.setColour(col(tone));g.fillEllipse(x-8.f,y-8.f,16,16);
    if(i==s){g.drawEllipse(x-12.f,y-12.f,24,24,1.5f);
     Box tag(std::clamp(x-88,30,984),(local(prism::Range)>0&&y<454)||y<135?y+20:y-49,176,30);rect(tag,0x243244);txt(tag,display(j+Freq)+"   "+(v(j+Shape)>=3?display(j+Shape):display(j+Gain)),white,15,true);}
    hits.push_back({{x-14,y-14,28,28},-200-i});
   }
   rect({20,547,1160,132},0x121d2d);
   button({32,559,114,30},local(On)?"Active":"Bypass",b+On,local(On));
   button({32,595,114,32},display(b+Shape),b+Shape);
   button({32,633,114,32},display(b+Chan),b+Chan,true,toneSelected);
   dial(222,614,b+Freq,"Frequency");
   if(local(Shape)<3)dial(355,614,b+Gain,"Gain");
   else if(local(Shape)==3||local(Shape)==4)field({295,587,120,52},"Slope",b+Slope);
   if(!((local(Shape)==3||local(Shape)==4)&&local(Slope)))dial(480,614,b+Q,"Q");
   if(dyn){
    button({544,558,134,31},"Dynamic ON",-15,true,toneSelected);
    button({544,595,134,32},local(Source)?"Sidechain 3/4":"SC   /   Interno",b+Source,local(Source),gold);
    txt({542,632,138,32},Str((local(prism::Range)>0?1:-1)*rack.gr[s].load(),1)+" dB",toneSelected,17,true);
    int keys[]={Thresh,prism::Range,Ratio,Parallel,Atk,Rel,Mode,Free};
    const char* labels[]={"Threshold","Range","Ratio","Blend","Attack","Release","Detector","Filtro"};
    for(int k=0;k<8;k++)field({688+k%4*120,557+k/4*57,114,52},labels[k],b+keys[k]);
   }else{
    if(local(Shape)<3)button({579,594,164,38},"Make Dynamic",-15);
    field({869,587,137,52},"Mix",Wet);field({1017,587,137,52},"Output",Output);
   }
   if(dyn&&local(Free)){
    field({25,684,142,49},"Low cut",b+Low);field({175,684,142,49},"High cut",b+High);
    txt({324,689,435,33},"Os cortes afetam apenas o detector",grey,15);
   }else if(dyn)txt({20,690,732,34},pt("Arraste a alça colorida para ajustar o Range     /     Q define a largura da banda"),grey,15);
   else txt({20,690,732,34},timeout?message:pt("Duplo clique cria uma banda     /     Botão direito abre o menu     /     Roda ajusta Q"),grey,15);
   if(dyn){button({773,690,163,34},"Mix   "+display(Wet),Wet);button({944,690,230,34},"Output   "+display(Output),Output);}
   else txt({894,691,279,34},"OUT    "+Str(db(rack.out),1)+" dBFS",rack.out>1?gold:grey,15,true);
  }else{
   button({238,13,112,35},"Compressor",-8,!scPage);
   button({358,13,125,35},v(RouteSC)?"Sidechain *":"Sidechain",-9,scPage);
   if(scPage){
    button({508,13,114,35},pt("Só Comp"),RouteSC,!v(RouteSC));
    button({631,13,114,35},pt("Só SC"),RouteSC,v(RouteSC)==1);
    button({754,13,122,35},"Comp + SC",RouteSC,v(RouteSC)==2);
    button({900,13,121,35},"Ouvir envio",-10,rack.monitor==slot);
    button({1030,13,144,35},"SC Delta",-11,rack.monitor==2);
    const char* presets[]={"Kick > 808","Kick > Melodia","808 > Melodia","Kick + 808 > Melodia","Split 3 / 4","Voz > Beat"};
    for(int i=0;i<6;i++)button({20+i*194,61,186,33},presets[i],-40-i);
   }else{
    button({512,13,172,35},"Modo     "+display(Order),Order,true);
    button({835,13,207,35},presets.current.isEmpty()?Str("PRESETS   v"):presets.current+"   v",-60,false);
    button({1050,13,58,35},"A",-61,!ab.onB);button({1116,13,58,35},"B",-62,ab.onB);
    button({22,61,101,33},v(b+On)?"Active":"Bypass",b+On,v(b+On));
    button({134,61,161,33},v(b+Source)?"External   3 / 4":"Internal",b+Source,v(b+Source),mint);
    button({303,61,133,33},display(b+Chan),b+Chan);
    button({445,61,112,33},"Delta",Delta,v(Delta),mint);
    if(v(b+prism::Colour)>0)button({571,61,328,33},pt("Saturação ")+display(b+prism::Colour)+" de projeto antigo   /   Desligar",-51,true,0xffd9a0);
    else if(v(b+Trim)!=0)button({571,61,328,33},"Ganho do detector "+display(b+Trim)+"   /   Zerar",-52,true,0xffd9a0);
    if(v(RouteSC)==1)button({911,61,263,33},pt("Só SC    /    Ativar principal"),-17,true,mint);
   }
   rect({20,105,1008,340},0x111c2b);
   for(int n=0;n<=72;n+=12){g.setColour(col(0x253448));g.drawHorizontalLine(ty(-n),57,988);
    txt({20,int(ty(-n))-10,36,20},Str(-n),grey,14);}
   int idx=scPage?slot+1:0,h=rack.clockPos.load();
   for(int pass=0;pass<3;pass++){
    Path path;for(int k=0;k<1080;k++){
     float sample=rack.trace[idx][pass][(h+120+k)%1200];
     float y=pass==2?121+std::min(305.f,sample*12.75f):ty(db(sample));
     if(!k)path.startNewSubPath(58,y);else path.lineTo(58+k*.86f,y);
    }
    int c=pass==0?0x80a1df:pass==1?mint:gold;
    g.setColour(col(c).withAlpha(pass==1?.8f:1.f));g.strokePath(path,PathStrokeType(pass==2?2.3f:1.25f));
    if(pass!=2){path.lineTo(986,427);path.lineTo(58,427);path.closeSubPath();g.setColour(col(c).withAlpha(.16f));g.fillPath(path);}
   }
   for(int n=0;n<=24;n+=6)txt({988,int(121+12.75*n)-10,38,20},Str(n),gold,13);
   float cap=v(b+prism::Range);
   float capY=121+12.75f*std::min(24.f,cap);
   const bool capped=cap<(scPage?24:25);if(capped){
    g.setColour(col(gold).withAlpha(.86f));for(int k=58;k<980;k+=12)g.drawHorizontalLine(int(capY),k,k+7);
   }
   int y=int(ty(v(b+Thresh)));g.setColour(col(white));g.drawHorizontalLine(y,58,986);
   Box badge(71,y-14,183,28);rect(badge,white,5);txt(badge,"Threshold   "+display(b+Thresh),bg,15,true);
   if(capped){Box capBox(770,std::clamp(int(capY)-13,108,415),208,26);
   rect(capBox,0x473324,5);txt(capBox,"Range   /   max. "+Str(cap,1)+" dB",gold,15,true);}
   hits.push_back({{55,y-15,934,30},-18});
   // Saida depois de Dry/Wet e Output. A reducao tem barra e numero proprios.
   rect({1036,105,144,340},0x111c2b);const bool over=std::max(mark[0],mark[1])>0;
   auto level=[](float d){return d<=-89?Str("--"):Str(d,1);};
   rect({1042,109,132,25},over?0xc93f43:surf,5);txt({1042,109,132,25},(over?"EXCESSO  ":"Pico  ")+level(std::max(mark[0],mark[1]))+" dB",white,14,true);hits.push_back({{1042,109,132,25},-50});
   for(int c=0;c<2;c++){const int x=1046+c*27;rect({x,140,22,284},0x202d40,3);const float at=my(bar[c]);
    g.setGradientFill(ColourGradient(col(gold),0,my(0),col(mint),0,my(-18),false));g.fillRect(float(x),at,22.f,424-at);
    if(bar[c]>0){g.setColour(col(0xff5a5f));g.fillRect(float(x),at,22.f,my(0)-at);}
    if(mark[c]>-60){g.setColour(col(mark[c]>0?0xff8075:white));g.fillRect(float(x),my(mark[c])-1,22.f,2.f);}
    txt({x-3,424,28,19},c?"R":"L",grey,13,true);}
   for(int n:{0,-6,-12,-24,-36,-48}){txt({1099,int(my(n))-8,28,16},Str(n),n?grey:white,12);}
   const float cut=scPage?rack.reduction[slot].load():rack.gr[int(v(Order))].load();
   rect({1138,140,22,284},0x202d40,3);g.setColour(col(gold));g.fillRect(1138.f,140.f,22.f,std::min(24.f,cut)*11.83f);txt({1120,424,58,19},(cut>=.05f?"-":"")+Str(std::abs(cut),1),gold,13,true);
   txt({21,450,238,26},v(b+Source)?"Disparo externo   3 / 4":"Entrada",0x94b3f2,15,true);
   txt({261,450,143,26},pt("Saída"),mint,15,true);
   float red=scPage?rack.reduction[slot].load():rack.gr[int(v(Order))].load();
   txt({421,450,257,26},pt("Redução    ")+Str(red,1)+" dB",gold,16,true);
   if(scPage){
    button({698,449,123,29},"Banda 1",-12,!slot);button({830,449,123,29},"Banda 2",-13,slot);
    button({962,449,212,29},v(b+On)?"Banda ativa":"Banda desligada",b+On,v(b+On));
   }else{
   }
   rect({20,487,1160,126},0x141f30);
   const int order=int(v(Order));const bool grid=v(b+prism::Grid)>0,adaptive=!scPage&&!grid&&v(b+AutoR)>0;
   const int step=scPage?133:190,x0=scPage?92:110;
   dial(x0,551,b+Thresh,"Threshold");
   if(scPage||order==2)dial(x0+step,551,b+Ratio,"Ratio");
   else field({x0+step-62,524,124,51},order?"Curva":"Ratio",b+Shape);
   dial(x0+2*step,551,b+Atk,"Attack");
   dial(x0+3*step,551,b+Rel,grid?"Release  /  Sync":adaptive?"Release  /  Auto":!scPage&&order==1?"Release  /  Opto":"Release",mint);
   if(!scPage){dial(870,551,Wet,"Dry / Wet");rect({988,491,180,118},0x33291f);dial(1078,551,Output,"OUTPUT",gold);}
   else for(int k=0;k<2;k++){
    // Duas faixas separadas: o que o detector escuta e onde a reducao age.
    const int lo=b+(k?Freq:Low),hi=b+(k?Q:High),mid=k?cutY:keyY;const bool live=k||v(b+Free);const int tone=k?mint:0x94b3f2;
    txt({612,mid-30,140,18},display(lo),live?tone:grey,14,true,Justification::centredLeft);
    txt({752,mid-30,266,18},k?"ONDE REDUZIR":live?"O QUE DISPARA":pt("O QUE DISPARA  /  igual à redução"),white,13,true);
    txt({1018,mid-30,140,18},display(hi),live?tone:grey,14,true,Justification::centredRight);
    const int x1=int(fpos(v(live?lo:b+Freq))),x2=int(fpos(v(live?hi:b+Q)));
    rect({612,mid-11,546,22},0x253448,3);rect({std::min(x1,x2),mid-11,std::max(1,std::abs(x2-x1)),22},k?0x236557:live?0x2f4a78:0x2a3648,3);
    for(int f:{50,100,200,500,1000,2000,5000,10000})txt({int(fpos(f))-20,mid-11,40,22},f<1000?Str(f):Str(f/1000)+"k",white,12);
    hits.push_back({{596,mid-15,578,30},k?-33:-36});
    if(live)for(int side=0;side<2;side++){
     const int x=side?x2:x1,start=side?x:x-13;
     rect({start,mid-14,13,28},tone,4);g.setColour(col(bg));g.drawVerticalLine(start+6,mid-7,mid+7);
     hits.push_back({{start-2,mid-16,17,32},(side?-32:-31)-(k?0:3)});
    }
   }
   field({20,625,104,50},"Tempo",Clock);
   if(v(Clock))field({130,625,104,50},"BPM",Manual);
   else txt({130,625,104,50},Str(bpm(),1)+" BPM",mint,17,true);
   field({240,625,112,50},"Sync",b+prism::Grid);
   if(scPage){
    field({358,625,112,50},"Entrada",b+Pick);field({476,625,104,50},"Fonte",b+Source);field({586,625,104,50},"Detector",b+Mode);
    field({696,625,90,50},"Link",b+Link);field({792,625,104,50},"Processar",b+Chan);button({902,625,134,50},"Toda a faixa",-14);
   }else{
    if(!grid)field({358,625,112,50},pt("Recuperação"),b+AutoR);else txt({358,625,112,50},"Tempo fixo",mint);
    field({476,625,124,50},pt("Compensação"),b+Makeup);
    button({606,625,90,50},"Hard",-53,v(b+Knee)==0);
    field({702,625,112,50},"Stereo link",b+Link);field({820,625,104,50},"Lookahead",Ahead);field({930,625,106,50},"Detector",b+Mode);
   }
   button({1042,625,132,50},extra?"Fechar":"Detalhes",-16,extra);
   if(extra){
    if(scPage){field({20,683,150,48},"Range",b+prism::Range);field({178,683,150,48},"Knee",b+Knee);field({336,683,150,48},"Hold",b+Hold);
     field({494,683,180,48},"Filtro do disparo",b+Free);field({682,683,160,48},"Ganho do envio",b+Trim);
     txt({850,687,324,39},pt("Padrão: Range 24 dB, Knee 4 dB, Hold 12 ms"),grey,14);}
    else{field({20,683,150,48},"Range",b+prism::Range);field({178,683,150,48},"Knee",b+Knee);field({336,683,150,48},"Hold",b+Hold);
     field({494,683,150,48},"Makeup",b+Gain);field({652,683,190,48},"Canal do detector",b+Pick);
     if(order==2)field({850,683,190,48},pt("Ação"),b+Action);}
   }else{
    Str note;
    if(scPage&&!v(RouteSC))note=pt("SC desligado. Selecione Só SC ou Comp + SC.");
    else if(scPage&&!v(b+On))note="Ative a banda selecionada.";
    else if(scPage&&v(b+Source)&&rack.detector[slot]<.00003f)note="Sem sinal externo. Envie o disparador para 3/4.";
    else if(grid&&synced(b)<15)note="Sync em "+Str(synced(b),1)+pt(" ms: o detector de pico já leva cerca de 3 ms para soltar, então a volta real é um pouco maior.");
    else if(grid)note="Sync ativo: o tempo segue o BPM   /   Arraste Release para voltar ao tempo manual";
    else if(adaptive&&order==2)note="Auto: volta em "+Str(int(v(b+Rel)/1.35+.5))+pt(" ms depois de picos curtos e até ")+Str(int(v(b+Rel)/.48+.5))+" ms em trechos comprimidos por muito tempo";
    else if(adaptive)note=pt("Auto: quanto maior a redução, mais lenta a volta. Em Manual, Release vale sempre o mesmo");
    else if(!scPage&&order==1)note=pt("Opto tem cauda dupla: a recuperação completa leva várias vezes o valor do Release");
    else note=scPage?"Arraste as pontas das duas faixas   /   Clique direito para digitar":"Arraste a linha branca ou Threshold   /   Shift para ajuste fino   /   Clique direito para digitar";
    txt({20,687,1154,39},note,grey,15);
   }
  }
  prisma::ui::drawHint(g,hint,{0,0,W,H},col(accent));
 }
 int hit(const MouseEvent&e){for(auto i=hits.rbegin();i!=hits.rend();i++)if(i->b.contains(px(e),py(e)))return i->key;return -1;}
 void mouseDown(const MouseEvent&e)override{
  int i=hit(e),j=base();repaint();hint.clear();
  if(i==-60){presetMenu();return;}
  if(i==-61||i==-62){if(ab.onB!=(i==-62)){ab.toggle(rack);s=int(v(Order));extra=false;}return;}
  if(i==-19){drag=j+prism::Range;rangeDrag=true;init=v(drag);rack.pars[drag]->beginChangeGesture();return;}
  if(i==-8||i==-9){extra=false;openSC(i==-9);return;}
  if(IS_EQ&&i==j+Source)extra=!v(i);
  if(i==-17){set(RouteSC,0);return;}
  if(i==-50){clearPeaks();return;}
  if(i==-51||i==-52){set(j+(i==-51?int(prism::Colour):int(Trim)),0);return;}
  if(i==-53){auto*k=rack.pars[j+Knee];set(j+Knee,v(j+Knee)>0?0:k->convertFrom0to1(k->getDefaultValue()));return;}
  if(i==-18){thresholdDrag=true;drag=j+Thresh;rack.pars[drag]->beginChangeGesture();return;}
  if(i==-15){dynamic(j,!local(prism::Range));extra=false;return;}
  if(i==-16){extra=!extra;return;}
  if(scPage){
   if(i<=-31&&i>=-36){
    const bool cut=i>=-33;const int which=cut?i:i+3,lo=j+(cut?Freq:Low),hi=j+(cut?Q:High);
    if(!cut&&!v(j+Free)){set(j+Low,v(j+Freq));set(j+High,v(j+Q));set(j+Free,1);}
    handle=which==-31?lo:which==-32?hi:std::abs(px(e)-fpos(v(lo)))<=std::abs(px(e)-fpos(v(hi)))?lo:hi;
    paired=handle==lo?hi:lo;
    rack.pars[handle]->beginChangeGesture();if(which==-33)slideLimit(px(e));return;
   }
   if(i==RouteSC){set(RouteSC,px(e)<627?0:px(e)<750?1:2);rack.monitor=-1;return;}
   if(i<=-40){loadSC(-40-i);return;}
   if(i==-12||i==-13){slot=-i-12;openSC(true);return;}
   if(i==-14){set(j+Freq,20);set(j+Q,20000);return;}
   if(i==-10||i==-11){int t=i==-10?slot:2;rack.monitor=rack.monitor==t?-1:t;return;}
  }
  if(i<=-200){
   select(-i-200);extra=false;j=base();
   if(e.mods.isRightButtonDown()){bandMenu(e,j);return;}
   drag=j+Freq;second=j+Gain;rack.pars[drag]->beginChangeGesture();rack.pars[second]->beginChangeGesture();return;
  }
  if(i<=-20&&i>=-25){preset(-i-20);extra=false;return;}
  if(!IS_EQ&&i==j+Rel&&v(j+prism::Grid)){
   set(i,synced(j));set(j+prism::Grid,0);
  }
  if(i==-6){
   PopupMenu m;m.addItem(1,"Replace EQ with external match");m.addItem(2,"Cancel");
   m.showMenuAsync(PopupMenu::Options().withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),[safe=SafePointer<Panel>(this)](int n){if(safe&&n==1)safe->match();});return;}

  
  if(i<0)return;
  auto*p=rack.pars[i];
  if(e.mods.isRightButtonDown()&&!dynamic_cast<AudioParameterChoice*>(p)){
   auto* editor=new TextEditor;
   editor->setSize(128,32);editor->setText(Str(i==Output?outDb():v(i),3));editor->selectAll();
   auto& call=CallOutBox::launchAsynchronously(std::unique_ptr<Component>(editor),{e.getScreenX(),e.getScreenY(),1,1},nullptr);
   editor->onReturnKey=[safe=SafePointer<Panel>(this),editor,i,&call]{
    if(safe)safe->set(i,editor->getText().replaceCharacter(',', '.').getFloatValue());call.dismiss();};
   editor->onEscapeKey=[&call]{call.dismiss();};editor->grabKeyboardFocus();return;
  }
  if(auto*c=dynamic_cast<AudioParameterChoice*>(p)){
   if(!IS_EQ&&i==j+prism::Grid){
    PopupMenu m;auto all=c->choices;all.add("1/128");all.add("1/128 T");const int now=int(v(i))+(fine(j)?2:0);
    for(int k=0;k<all.size();k++)m.addItem(k+1,all[k],true,k==now);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),[safe=SafePointer<Panel>(this),j](int n){if(safe&&n)safe->pickSync(j,n-1);});return;
   }
   if(c->choices.size()==2){set(i,1-v(i));return;}
   PopupMenu m;int j=0;for(auto t:c->choices){++j;m.addItem(j,t,true,j==int(v(i))+1);}
   m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),[safe=SafePointer<Panel>(this),i](int n){if(safe&&n){safe->set(i,n-1);if(i==Order)safe->select(n-1);if(IS_EQ&&i==safe->base()+Shape&&n>=4)safe->dynamic(safe->base(),false);safe->repaint();}});return;
  }
  drag=i;init=p->getValue();p->beginChangeGesture();
  if(!IS_EQ&&i==Output){init=(outDb()+24)/48;rack.pars[Ext]->beginChangeGesture();}
 }
 void pickSync(int j,int n){put(fineOf(j),n>12);put(j+prism::Grid,n>12?n-2:n);repaint();}
 void mouseDrag(const MouseEvent&e)override{
  if(handle>=0){slideLimit(px(e)+(handle<paired?6:-6));return;}
  if(drag<0)return;
  if(rangeDrag){
   float amount=std::clamp(init-e.getDistanceFromDragStartY()*H/(8.5f*getHeight()),-24.f,24.f);
   if(std::abs(amount)<.1f)amount=std::copysign(.1f,init);
   auto*p=rack.pars[drag];p->setValueNotifyingHost(p->convertTo0to1(amount));
  }else if(thresholdDrag){auto*p=rack.pars[drag];p->setValueNotifyingHost(p->convertTo0to1(std::clamp((121-py(e))/4.25,-72.,0.)));}
  else if(second>=0){auto*p=rack.pars[drag];p->setValueNotifyingHost(p->convertTo0to1(20*pow(1000.,std::clamp((px(e)-52)/1096.,0.,1.))));if(local(Shape)<3)rack.pars[second]->setValueNotifyingHost(std::clamp((504-py(e))/408.f,0.f,1.f));}
  else if(!IS_EQ&&drag==Output){
   const float x=std::round(480*std::clamp(init-e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?3600.f:480.f),0.f,1.f))*.1f-24;
   rack.pars[Output]->setValueNotifyingHost(rack.pars[Output]->convertTo0to1(std::min(x,12.f)));rack.pars[Ext]->setValueNotifyingHost(rack.pars[Ext]->convertTo0to1(std::max(0.f,x-12)));
  }
  else rack.pars[drag]->setValueNotifyingHost(std::clamp(init-e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1800.f:240.f),0.f,1.f));
  repaint();
 }
 void mouseUp(const MouseEvent&)override{if(!IS_EQ&&drag==Output)rack.pars[Ext]->endChangeGesture();for(int i:{drag,second,handle})if(i>=0)rack.pars[i]->endChangeGesture();drag=second=handle=-1;thresholdDrag=rangeDrag=false;}
 void mouseDoubleClick(const MouseEvent&e)override{
  int i=hit(e);if(i>=0){auto*p=rack.pars[i];if(!dynamic_cast<AudioParameterChoice*>(p))set(i,p->convertFrom0to1(p->getDefaultValue()));}
  if(IS_EQ&&i==-1&&Box(52,82,1097,428).contains(px(e),py(e)))addAt(px(e),py(e));
 }
 void mouseWheelMove(const MouseEvent&e,const MouseWheelDetails&w)override{
  int i=hit(e);if(i<=-200)i=(-i-200)*Count+Q;
  if(i>=0){auto*p=rack.pars[i];if(!dynamic_cast<AudioParameterChoice*>(p)){
   if(!IS_EQ&&i==base()+Rel&&v(base()+prism::Grid)){set(i,synced(base()));set(base()+prism::Grid,0);}
   if(!IS_EQ&&i==Output){set(i,std::round(std::clamp(outDb()+w.deltaY*4.f,-24.f,24.f)*10)*.1f);repaint();return;}
   set(i,p->convertFrom0to1(std::clamp(p->getValue()+w.deltaY*.12f,0.f,1.f)));repaint();}}
 }
};
AudioProcessorEditor* Rack::createEditor(){return new Panel(*this);}
