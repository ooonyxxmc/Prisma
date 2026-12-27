// SPDX-License-Identifier: GPL-3.0-only
struct Panel:AudioProcessorEditor,private Timer{
 int slot=0,handle=-1,paired=-1;
 bool rangeDrag=false;
 int channelColour(int c){
  constexpr int palette[]={int(prisma::tema::canal::stereo&0xffffff),int(prisma::tema::canal::mid&0xffffff),int(prisma::tema::canal::side&0xffffff),int(prisma::tema::canal::left&0xffffff),int(prisma::tema::canal::right&0xffffff)};
  return palette[c];
 }
 int bandColour(int j){return channelColour(int(v(j+Chan)));}
 // Stereo continuo; Mid tracejado longo; Side pontilhado; Left traco e ponto; Right tracejado curto.
 void strokeChannel(Graphics& g,const Path& p,int c,float w){
  g.setColour(col(channelColour(c)));if(c==0){g.strokePath(p,PathStrokeType(w));return;}
  static const float d[5][4]={{0,0,0,0},{11,5,11,5},{2,4,2,4},{9,4,2,4},{5,4,5,4}};
  Path out;PathStrokeType(w).createDashedStroke(out,p,d[c],4);g.fillPath(out);}
 float fpos(float hz){return 434+522*log(hz/20.)/log(1000.);}
 float fromPos(float x){return 20*pow(1000.,std::clamp((x-434.)/522.,0.,1.));}
 void slideLimit(int x){
  auto*p=rack.pars[handle];float hz=fromPos(x);
  hz=handle<paired?std::min(hz,v(paired)-1):std::max(hz,v(paired)+1);
  p->setValueNotifyingHost(p->convertTo0to1(hz));repaint();
 }
 bool scPage=false,horiz=false;
 void openSC(bool open){
  if(IS_EQ)open=false; // o EQ nao desenha a pagina SC: base() apontaria para o bloco SC no desenho do EQ
  if(open&&!v(RouteSC))set(RouteSC,1);
  scPage=open;rack.page=open?slot+1:0;rack.listen=-1;rack.monitor=-1;repaint();
 }
 void loadSC(int i){
  rack.monitor=-1;rack.listen=-1;
  for(int j=SC0;j<Total;j++)if(auto*p=rack.pars[j])set(j,p->convertFrom0to1(p->getDefaultValue()));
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
 using Box=Rectangle<int>;struct Hit{Box b;int key;Box campo{};}; // campo: onde um clique parado abre a digitacao
 std::vector<Hit> hits;
 static constexpr int W=1200,H=740;
 static constexpr int mint=0x63ebce,gold=0xffbd77,white=0xe7edf8,grey=0x98aac2,bg=0x0c111c,surf=0x192335;
 using C=juce::Colour;
 int accent=mint; // v10.2: acento unico Violeta nos dois
 Values alternate{};bool isB=false,stored=false;
 C col(int c){return prisma::tema::troca(C(0xff000000u|c),{{0x63ebce,prisma::tema::cor::active},{0xffbd77,prisma::tema::cor::focus},{0x80a1df,prisma::tema::cor::muted},{0x94b3f2,prisma::tema::cor::focus},{0x2f4a78,0x3b3352},{0x236557,0x4a2d86},{0x91caff,prisma::tema::cor::active},{0xc93f43,0x9b2c43},{0x473324,0x2c2340},{0x33291f,0x261f36},{0x7eacd4,prisma::tema::cor::rim},{0x87b1d2,prisma::tema::cor::rim},{0xffd9a0,prisma::tema::cor::focus},{0xff6b6b,prisma::tema::cor::clip},{0xff5a5f,prisma::tema::cor::clip},{0xff8075,prisma::tema::cor::clip}});}
 float spectrum[2][1024]{};int pos=0;
 Str message;int timeout=0;
 // v15: dicas, presets por finalidade, A/B, medidor de saida e leitura sob o cursor.
 prisma::ui::Hint hint;prisma::ui::Presets presets;prisma::ui::AB ab;prisma::ui::Hold outHold;juce::Point<int> hover{-1,-1};
 struct Entry{int group;const char* name;const char* note;int code;};
 static const std::vector<Entry>& entries(){static const std::vector<Entry> l={
  {0,"Vocal","corte em 78 Hz, médios dinâmicos e ar",1},{0,"De-esser","sibilância dinâmica em 7,2 kHz",2},
  {0,"Vocal > Beat","o beat cede na região da voz (sidechain 3/4)",3},{0,"Kick > 808","o 808 cede ao kick (sidechain 3/4)",4},
  {1,"Limpeza de grave","low cut em 80 Hz, 24 dB/oct",6},{1,"Presença da voz","+2 dB em 3 kHz e low cut em 90 Hz",7},{1,"Médios menos embolados","-2 dB em 350 Hz",8},
  {2,"Sub limpo","low cut em 25 Hz, 24 dB/oct",9},{2,"Ar suave","shelf de +1 dB em 14 kHz",10},{2,"Grave mono","laterais sem grave abaixo de 100 Hz",5}};return l;}
 void presetMenu(){
  PopupMenu m;m.addSectionHeader(Str::fromUTF8("Presets  ·  ponto de partida"));const auto& l=entries();
  for(int gi=0;gi<3;gi++){PopupMenu sub;for(size_t k=0;k<l.size();k++)if(l[k].group==gi)sub.addItem(int(k)+1,Str::fromUTF8(l[k].name)+Str::fromUTF8("  —  ")+Str::fromUTF8(l[k].note),true,presets.current==Str::fromUTF8(l[k].name));m.addSubMenu(Str::fromUTF8(prisma::ui::groups[gi]),sub);}
  m.addSeparator();m.addItem(9001,Str::fromUTF8("Desfazer preset (volta ao som anterior)"),!presets.undo.empty());m.addItem(9002,Str::fromUTF8("Padrão de fábrica (Reset)"));if(v(Voicing)<.5f)m.addItem(9003,Str::fromUTF8("Projeto antigo: usar o som 2.2"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=SafePointer<Panel>(this)](int r){if(safe&&r)safe->pickPreset(r);});}
 void pickPreset(int r){
  if(r==9001){presets.revert(rack);std::fill_n(deleted,N,false);}
  else if(r==9003){presets.undo=prisma::ui::snapshot(rack);set(Voicing,1);}
  else{presets.undo=prisma::ui::snapshot(rack);const auto& l=entries();const bool factory=r==9002;preset(factory?0:l[size_t(r-1)].code);presets.current=factory?Str():Str::fromUTF8(l[size_t(r-1)].name);}
  extra=false;repaint();}
 Str hintFor(int key){
  auto u=[](const char*t){return Str::fromUTF8(t);};
  if(key==-71)return u("Fechar a paleta\nEsconde os controles da banda. Escape ou um clique numa área vazia do gráfico fazem o mesmo.");
  if(key==-50)return u("Presets\nPontos de partida por finalidade: produção, mixagem e masterização. Reset e \"Desfazer preset\" ficam no fim do menu.");
  if(key==-51||key==-52)return u("Comparação A/B\nGuarda dois ajustes e alterna entre eles. Na primeira troca, B começa igual a A.");
  if(key==-53)return u("Saída\nPico da saída em dBFS, com retenção de 1,5 s. Vermelho: acima de -0,5 dB.");
  if(key==-6)return u("Match EXT\nCompara o seu sinal com a referência nas entradas 3/4 e cria oito bandas que aproximam o timbre (até ±4 dB). Substitui o EQ atual; \"Desfazer preset\" não cobre esta ação.");
  if(key==-15)return u("Banda dinâmica\nA banda só age quando o sinal passa do threshold, até o Range.");
  if(key==-16)return u("Mais ajustes\nMostra os controles extras da banda.");
  if(key==-19)return u("Alça do Range\nArraste para cima ou para baixo: até quanto a banda dinâmica corta ou realça.");
  if(key<=-200){const int i=-key-200,j=i*Count;return u("Banda ")+Str(i+1)+u("  ·  ")+display(j+Shape)+"  "+display(j+Freq)+u("\nArraste: frequência e ganho. Roda do mouse: Q (Slope nos cortes). Botão direito: tipo, canal, dinâmica e excluir. Duplo clique no gráfico vazio: nova banda.");}
  if(key<0||!rack.pars[key])return {};
  Str t;const int k=key<Wet?key%Count:-1;
  switch(k){
   case On:t=u("Liga ou desliga a banda selecionada.");break;case Shape:t=u("Bell, shelves, cortes (Low/High cut), notch, band pass e all pass.");break;
   case Freq:t=u("Centro ou ponto de corte da banda. No gráfico, arraste o ponto.");break;case Gain:t=u("Quanto a banda realça ou corta, em dB.");break;
   case Q:t=u("Largura: Q alto = estreito, Q baixo = largo. Nos cortes, Q alto realça a frequência do corte.");break;case Slope:t=u("Inclinação do corte: 12 a 48 dB/oct ou Brickwall.");break;
   case Chan:t=u("Onde a banda age: Stereo, Mid (centro), Side (laterais), Left ou Right.");break;
   case Thresh:t=u("Nível a partir do qual a banda dinâmica age.");break;case Ratio:t=u("Força da ação dinâmica acima do threshold.");break;
   case Atk:t=u("Velocidade com que a banda dinâmica reage.");break;case Rel:t=u("Tempo para a banda dinâmica voltar.");break;
   case prism::Range:t=u("Máximo que a banda dinâmica corta (negativo) ou realça (positivo).");break;
   case Source:t=u("Interno: a própria faixa dispara. Externo: as entradas 3/4.");break;case Free:t=u("Band: o detector ouve a própria banda. Free: usa os cortes Low/High.");break;
   case Low:case High:t=u("Corte do detector: só ele ouve este filtro, o som não muda.");break;case Parallel:t=u("Mistura da banda processada com o sinal sem ela.");break;
   case Mode:t=u("Peak reage a picos; RMS, à média.");break;
   default:
    if(key==Wet)t=u("Proporção do sinal equalizado.");else if(key==Output)t=u("Ganho final, em dB.");
    else if(key==PhaseMode)t=u("Zero Latency: sem atraso. Natural Phase: fase próxima do analógico. Linear Phase: sem desvio de fase, com latência. \"+ HF\": curva analógica nos agudos.");
    else if(key==Smooth)t=u("Procura sozinho as ressonâncias que sobram acima do resto do som e abaixa só elas, sem latência. A área laranja mostra o que ele tira.");
    else if(key==SmoothDepth)t=u("Quanto o Smooth abaixa as ressonâncias.");
    else if(key==SmoothSharp)t=u("Alto: corte estreito, só na ressonância. Baixo: corte mais largo e macio.");
    else if(key==Delta)t=u("Ouve só a diferença: o que o EQ está tirando ou somando.");}
  const bool choice=dynamic_cast<AudioParameterChoice*>(rack.pars[key])!=nullptr;
  return (par(key)?par(key)->getName(40):Str())+"   "+display(key)+"\n"+t+(t.isEmpty()?"":"\n")+(choice?u("Clique: escolhe"):u("Arraste: ajusta  ·  Shift: fino  ·  Duplo clique: padrão  ·  Botão direito: digitar"));}
 void mouseMove(const MouseEvent&e)override{hover={px(e),py(e)};hint.move(hover,drag>=0?Str():hintFor(hit(e)));if(IS_EQ)repaint();}
 void mouseExit(const MouseEvent&)override{hint.clear();hover={-1,-1};}
 Panel(Rack&r):AudioProcessorEditor(r),rack(r){slot=std::clamp(r.page.load()-1,0,1);scPage=!IS_EQ&&r.page>0;if(!IS_EQ)s=int(v(Order));const int largura_=std::max(W,prisma::ui::inicial(W,H));setSize(largura_,roundToInt(double(largura_)*H/W));setResizable(true,true);setResizeLimits(840,518,1800,1110);getConstrainer()->setFixedAspectRatio(double(W)/H);if(IS_EQ)setWantsKeyboardFocus(true);startTimerHz(50);hits.reserve(90);}
 ~Panel()override{rack.monitor=-1;rack.listen=-1;}
 float v(int i){return rack.val(i);}
 // Unico acesso do painel aos parametros: nulo quando o indice sai da tabela ou o parametro nao existe neste plugin
 // ou modelo (o EQ nao tem Clock, Grid nem os controles do Comp; cada modelo do Comp tem os seus). Ninguem desreferencia pars[] direto.
 RangedAudioParameter* par(int id){return id>=0&&id<Total?rack.pars[id]:nullptr;}
 void gesto(int id,bool comeca){if(auto*q=par(id)){if(comeca)q->beginChangeGesture();else q->endChangeGesture();}}
 void envia(int id,float x01){if(auto*q=par(id))q->setValueNotifyingHost(x01);}
 void enviaReal(int id,float x){if(auto*q=par(id))q->setValueNotifyingHost(q->convertTo0to1(x));}
 float local(int i){return v(s*Count+i);}
 void set(int i,float val){if(auto*p=rack.pars[i]){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(val));p->endChangeGesture();}}
 void reset(){for(int k=0;k<Total;k++)if(k<RouteSC||k>=Ext)if(auto*p=rack.pars[k])set(k,p->convertFrom0to1(p->getDefaultValue()));rack.listen=-1;}
 void select(int i){s=i;rack.listen=-1;aberta=true;lugar();}
 bool emCima=false;void lugar(){const int j=s*Count;const float gn=v(j+Shape)>=3?0:v(j+Gain),rg=v(j+Shape)<3?v(j+prism::Range):0;emCima=yy(std::min(gn,gn+rg))>(rg!=0?(v(j+Free)?460:512):520);} // a alca do Range tambem nao pode ficar sob a paleta
 float lr[2]{};bool aberta=false; // paleta da banda selecionada (so interface, nao vai para o estado)
 // Shift: o ponto anda um decimo do que o mouse anda, a partir de onde o arraste comecou
 juce::Point<float> fino(const MouseEvent&e){const float x=float(px(e)),y=float(py(e));if(!e.mods.isShiftDown())return {x,y};
  const float x0=float(e.getMouseDownX()*double(W)/getWidth()),y0=float(e.getMouseDownY()*double(H)/getHeight());return {x0+(x-x0)*.1f,y0+(y-y0)*.1f};}
 bool keyPressed(const KeyPress&k)override{if(IS_EQ&&aberta&&k==KeyPress::escapeKey){aberta=false;repaint();return true;}return false;}
 void preset(int a){
  std::fill_n(deleted,N,false);reset();if(!IS_EQ)set(RouteSC,0);if(!a){select(IS_EQ?0:2);return;}
  if(IS_EQ){
   select(0);for(int i=0;i<N;i++)set(i*Count+On,0);
   auto band=[&](int i,int type,float hz,float gain,float q,float amount=0,bool ext=false){
    int b=i*Count;set(b+On,1);set(b+Shape,type);set(b+Freq,hz);set(b+Gain,gain);set(b+Q,type==1||type==2?std::pow(q/.71f,1/.47f):q*1.41421356f);set(b+prism::Range,amount);set(b+Source,ext);set(b+Thresh,-30);
    if(ext){set(b+Free,1);set(b+Low,90);set(b+High,8000);}
   };
   if(a==1){band(0,3,78,0,.707);band(1,0,290,-1,1.1,-2);band(2,0,3200,1,1,-1.5);band(3,2,11000,1.5,.7);}
   if(a==2){band(0,0,7200,0,2,-6);set(Atk,.5);set(Rel,65);}
   if(a==3){band(0,0,2300,0,.72,-4,true);set(Atk,7);set(Rel,125);}
   if(a==4){band(0,0,65,0,.95,-5,true);set(Atk,.6);set(Rel,125);set(Low,30);set(High,180);}
   if(a==5){band(0,3,100,0,.707);set(Chan,2);band(1,2,10500,.7,.7);set(Count+Chan,2);}
   // v15: presets por finalidade (mixagem e master)
   if(a==6){band(0,3,80,0,.707);set(Slope,1);}
   if(a==7){band(0,3,90,0,.707);band(1,0,3000,2,1);}
   if(a==8){band(0,0,350,-2,1.2);}
   if(a==9){band(0,3,25,0,.707);set(Slope,1);}
   if(a==10){band(0,2,14000,1,.7);}
  }else{
   select(a==2?1:a>=4?2:0);set(Order,s);
   if(a==4){set(2*Count+Source,1);set(2*Count+Free,1);set(2*Count+Low,30);set(2*Count+High,180);set(2*Count+Atk,.2);set(2*Count+prism::Grid,7);set(2*Count+prism::Range,6);set(2*Count+Thresh,-27);}
   if(a==5){set(2*Count+Ratio,2);set(2*Count+Atk,30);set(2*Count+Free,1);set(2*Count+prism::Grid,5);set(2*Count+prism::Range,2);set(2*Count+Mode,1);}
  }
 }
 prisma::ui::Ritmo ritmo;
 void timerCallback()override{
#ifndef PRISMA_PREVIEW
 if(!isShowing())return;
#endif
  if(timeout>0)--timeout;
  if(IS_EQ){
   using Z=std::complex<float>;Z z[2048];int end=rack.head;
   for(int c=0;c<2;c++){
    for(int i=0,j=0;i<2048;i++){z[j]=rack.ring[c][(end-2048+i)&8191].load()*(.5f-.5f*cosf(.00306796158f*i));int k=1024;while(k&&(j&k)){j^=k;k>>=1;}j|=k;}
    for(int m=1;m<2048;m*=2){Z w=std::polar(1.f,-3.14159265f/m);for(int k=0;k<2048;k+=2*m){Z u=1;for(int j=k;j<k+m;j++){Z t=z[j+m]*u;z[j+m]=z[j]-t;z[j]+=t;u*=w;}}}
    for(int i=0;i<1024;i++)spectrum[c][i]=.84f*spectrum[c][i]+.16f*std::abs(z[i])/512;
   }
   for(int c=0;c<2;c++)lr[c]=std::max(rack.lrPk[c].exchange(0),lr[c]*.9f);
  }else s=int(v(Order));
  if(ritmo.pede(prisma::ui::estado(*this,{double(timeout>0),double(rack.page.load()),double(aberta)}),rack.atividade.recente()))repaint();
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
 struct Cached {double data[321]{},sr=0,hz=0,q=0,gain=0,blend=0;int type=-1,n=0;bool fine=false;};
 Cached curves[N];double bent[321]{},flat[321]{},rate=0; // flat: curva analogica (Exact)
 bool deleted[N]{};
 int px(const MouseEvent&e){return int(e.x*double(W)/getWidth());}
 int py(const MouseEvent&e){return int(e.y*double(H)/getHeight());}
 float xx(double f){return 52+1096*log(f/20)/log(1000);}
 float yy(double g){return 400-11.6*g;}
 float ty(double d){return 121-4.25*std::clamp(d,-72.,0.);}
 double bpm(){return v(Clock)?v(Manual):rack.tempo.load();}
 double synced(int j){return prism::release(v(j+prism::Grid),v(j+Rel),bpm());}
 int base(){return scPage?SC0+slot*Count:(IS_EQ?s:int(v(Order)))*Count;}
 Str display(int id){
  int j=base();
  if(!IS_EQ&&id==j+Rel&&v(j+prism::Grid))return Str(synced(j),2)+" ms";
  if(IS_EQ&&id<Wet&&id%Count==Slope&&cutSteps(id-Slope)>3)return "Brickwall";
  return par(id)?par(id)->getCurrentValueAsText():Str();
 }
 void dynamic(int j,bool on){
  if(on){if(v(j+Shape)>2)set(j+Shape,0);set(j+On,1);if(!v(j+prism::Range))set(j+prism::Range,-4);}
  else{set(j+prism::Range,0);set(j+Source,0);set(j+Free,0);}
 }
 // 0 a 3 = 12 a 48 dB/oct, 4 = Brickwall.
 int cutSteps(int j){return int(v(j+Slope))+(v(j+Slope)>=3&&v(Ext+j/Count)>0);}
 void pickSlope(int j,int n){if((v(Ext+j/Count)>0)!=(n>3))set(Ext+j/Count,n>3);if(int(v(j+Slope))!=std::min(n,3))set(j+Slope,std::min(n,3));}
 // O FIR de 8192 pontos nao resolve uma parede abaixo de cerca de fs/240 (200 Hz a 48 kHz).
 bool softWall(){return v(PhaseMode)==2&&local(On)&&(local(Shape)==3||local(Shape)==4)&&cutSteps(base())>3&&local(Freq)<rack.fs/240;}
 void addAt(int x,int y){
  for(int j=0;j<N;j++)if(!v(j*Count+On)){
   select(j);deleted[j]=false;int z=j*Count;
   for(int i=z;i<z+Count;i++)if(auto*p=rack.pars[i])set(i,p->convertFrom0to1(p->getDefaultValue()));
   set(Ext+j,0);const float hz=std::round(20*pow(1000.,std::clamp((x-52)/1096.,0.,1.)));const bool low=hz<=30; // de 20 a 30 Hz o duplo clique cria Low cut
   set(z+Freq,hz);if(low)set(z+Shape,3);
   set(z+Gain,low?0:std::clamp((400-y)/11.6,-24.,24.));set(z+On,1);repaint();return;
  }
 }
 void bandMenu(const MouseEvent&e,int j){
  PopupMenu m,sh,channels;bool dyn=v(j+prism::Range)!=0;
  m.addItem(1,dyn?"Make Static":"Make Dynamic");
  if(dyn)m.addItem(2,"External sidechain  3/4",true,v(j+Source));
  m.addSeparator();
  for(int id:{Shape,Chan}){
   auto*c=dynamic_cast<AudioParameterChoice*>(rack.pars[j+id]);int i=0;
   for(auto t:c->choices){(id==Shape?sh:channels).addItem((id==Shape?10:20)+i,t,true,v(j+id)==i);i++;}
  }
  m.addSubMenu("Shape",sh);m.addSubMenu("Stereo / Mid / Side",channels);
  m.addSeparator();m.addItem(3,v(j+On)?"Disable":"Enable");m.addItem(4,"Delete band");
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
 void paint(Graphics& g)override{auto cronometro_=ritmo.mede();
  g.addTransform(AffineTransform::scale(getWidth()/float(W),getHeight()/float(H)));
  hits.clear();prisma::ui::backdrop(g,col(accent),W,H);int b=base();
  auto rect=[&](Box r,int c,float rad=7){if(c==surf)prisma::ui::card(g,r,rad,1);else if(c==0x101927)prisma::ui::card(g,r,rad,0);else prisma::ui::tinted(g,r.toFloat(),col(c),rad);};
  auto txt=[&](Box r,Str str,int colour=white,float size=15,bool bold=false,int align=Justification::centred){
   g.setColour(col(colour));g.setFont(Font(size,bold?Font::bold:Font::plain));prisma::ui::texto(g,str,r,align,col(colour),.75f);};
  auto button=[&](Box r,Str label,int id,bool lit=false,int c=0){
   const C tone=col(c?c:accent);prisma::ui::button(g,r.toFloat(),tone,lit);txt(r.reduced(3,0),label,lit?prisma::ui::onLit(tone).getARGB()&0xffffff:white,15,true);hits.push_back({r,id});};
  auto field=[&](Box r,Str label,int id){
   auto*p=rack.pars[id];if(!p)return;
   rect(r,surf);txt(r.withHeight(23),label,grey,14);txt(r.withTrimmedTop(18),display(id),dynamic_cast<AudioParameterChoice*>(p)?accent:white,16,true);hits.push_back({r,id});};
  auto dial=[&](int x,int y,int id,Str name,int color=0){
   auto*p=rack.pars[id];if(!p)return;int c=color?color:accent;
   float amount=p->getValue();if(!IS_EQ&&id==b+Rel&&v(b+prism::Grid))amount=p->convertTo0to1(float(synced(b)));
   auto arc=[&](float a,int cc){Path t;t.addCentredArc(x,y,29,29,0,-2.42f,-2.42f+4.84f*a,true);g.setColour(col(cc));g.strokePath(t,PathStrokeType(4,PathStrokeType::curved,PathStrokeType::rounded));};
   (void)arc;float origin=0;if(auto*rp=dynamic_cast<RangedAudioParameter*>(p)){auto&nr=rp->getNormalisableRange();if(nr.start<0&&nr.end>0)origin=rp->convertTo0to1(0);}
   prisma::ui::knob(g,float(x),float(y),29,23,amount,col(c),origin);
   txt({x-66,y-57,132,22},name,grey,15);txt({x-68,y+31,136,24},display(id),white,17,true);hits.push_back({{x-60,y-57,120,112},id});
  };
  prismLogo(g,col(accent),20,12,212,"PRISMA    EQ");
  if(IS_EQ){
   namespace A=prisma::analog;constexpr int ink=0xece6dc,tinta=0xb9adc9,led=0xdf91ff;
   auto abtn=[&](Box r,Str label,int id,bool lit=false){A::chip(g,r.toFloat(),lit);txt(r.reduced(5,0),label,lit?0xffffff:ink,14,true);hits.push_back({r,id});};
   auto afield=[&](Box r,Str label,int id){auto*p=rack.pars[id];if(!p)return;A::chip(g,r.toFloat(),false,false);
    txt(r.withHeight(19).translated(0,3),label,tinta,12,true);txt(r.withTrimmedTop(18),display(id),dynamic_cast<AudioParameterChoice*>(p)?led:ink,15,true);hits.push_back({r,id,r});};
   auto aknob=[&](int x,int y,int r,int id,Str name){auto*p=rack.pars[id];if(!p)return;
    A::knob(g,float(x),float(y),float(r),p->getValue(),true,drag==id);
    txt({x-60,y-r-20,120,18},name.toUpperCase(),ink,13,true);const Box campo(x-50,y+r+3,100,25);A::campo(g,campo.toFloat());txt(campo.reduced(14,0),display(id),led,15,true);hits.push_back({{x-r-8,y-r-20,2*r+16,2*r+50},id,campo});};
   
   prisma::ui::topo(g,{230,12,190,34},presets.current,{428,12,40,34},{474,12,40,34},ab.onB);
   hits.push_back({{230,12,190,34},-50});hits.push_back({{428,12,40,34},-51});hits.push_back({{474,12,40,34},-52});
   {const float d=prisma::ui::toDb(rack.out.load());outHold.update(d);
    txt({522,11,40,32},"OUT",tinta,13,true);
    // L e R em segmentos horizontais, de -48 a 0 dBFS; a marca branca e o pico retido
    for(int c=0;c<2;c++){juce::Rectangle<float> r(576,14.f+c*14,168,11);const float a=std::clamp((prisma::auditoria::medidor(r,prisma::ui::toDb(lr[c]),false)+48)/48,0.f,1.f);
     g.setColour(col(0x0a070f));g.fillRoundedRectangle(r,2);
     for(int k=0;k<42;k++){const float f=k/42.f;const C cc=col(f>.92f?0xff6b7d:f>.8f?0xffc83a:led);g.setColour(f<a?cc:cc.withAlpha(.12f));g.fillRect(r.getX()+1+k*4,r.getY()+1,3.f,r.getHeight()-2);}
     txt({562,int(r.getY())-1,12,13},c?"R":"L",tinta,11,true);}
    {const float hx=576+168*std::clamp((outHold.v+48)/48,0.f,1.f);g.setColour(col(ink));g.fillRect(hx-1,14.f,2.f,25.f);}
    txt({748,11,58,32},prisma::ui::dbText(d),d>-.5f?0xff6b7d:ink,15,true);hits.push_back({{522,11,284,32},-53});}
   abtn({812,12,95,34},"Match EXT",-6);abtn({914,12,166,34},display(PhaseMode)+(v(Exact)>0?" + HF":"")+"  v",PhaseMode,true);abtn({1088,12,88,34},"Delta",Delta,v(Delta));
   A::visor(g,{20.f,94.f,1160.f,630.f});
   for(int c=0;c<(local(Source)?2:1);c++){
    Path p;float sr=rack.fs;bool first=true;float lastX=52;
    for(int k=1;k<1024;k++){double hz=k*sr/2048;if(hz<20||hz>20000)continue;lastX=xx(hz);const float py=690-6.2*std::clamp(88+db(spectrum[c][k]),0.,90.);
     if(first){p.startNewSubPath(lastX,py);first=false;}else p.lineTo(lastX,py);}
    if(first)continue;
    Path under(p);under.lineTo(lastX,690);under.lineTo(xx(std::ceil(20.*2048/sr)*sr/2048),690);under.closeSubPath();g.setGradientFill(ColourGradient(col(c?gold:0x9a94a6).withAlpha(.40f),0,140,col(c?gold:0x9a94a6).withAlpha(.04f),0,690,false));g.fillPath(under);
    g.setColour(col(c?gold:0xb4b0d8).withAlpha(.68f));g.strokePath(p,PathStrokeType(1.2f));
   }
   for(int f:{20,30,50,70,100,150,200,300,500,700,1000,1500,2000,3000,5000,7000,10000,15000,20000}){
    int x=xx(f);g.setColour(col(f==100||f==1000||f==10000?0x483856:0x282135));g.drawVerticalLine(x,100,690);
    txt({x-24,694,48,22},f>=1000?Str(f/1000.,f==1500?1:0)+"k":Str(f),0xc9bfd6,13,true);}
   // grade fina: frequencias intermediarias e linhas a cada 3 dB
   g.setColour(col(0x1b1528));for(int f:{40,60,80,90,400,600,800,900,4000,6000,8000,9000})g.drawVerticalLine(int(xx(f)),100,690);
   for(int j=-21;j<=21;j+=6)g.drawHorizontalLine(int(yy(j)),52,1148);
   for(int j=-24;j<=24;j+=6)txt({22,int(yy(j))-10,28,20},(j>0?"+":"")+Str(j),0xc9bfd6,13,true,Justification::centredRight);
   for(int j=-24;j<=24;j+=6){g.setColour(col(j?0x233043:0x627089));g.drawHorizontalLine(yy(j),47,1149);txt({1148,int(yy(j))-10,31,20},Str(j),0xc9bfd6,13,true);}
   if(v(Smooth)>0){ // o que o supressor esta tirando agora, pendurado na linha de 0 dB
    Path tira;tira.startNewSubPath(float(xx(Suave::hz(0))),float(yy(0)));for(int b=0;b<rack.suave.bandas;b++)tira.lineTo(float(xx(Suave::hz(b))),float(yy(-rack.suave.mostra[b].load())));
    tira.lineTo(float(xx(Suave::hz(rack.suave.bandas-1))),float(yy(0)));tira.closeSubPath();g.setColour(col(0xff9a4a).withAlpha(.38f));g.fillPath(tira);g.setColour(col(0xff9a4a));g.strokePath(tira,PathStrokeType(1.3f));}
   int active[N],count=0;for(int i=0;i<N;i++)if(v(i*Count+On))active[count++]=i;
   using Z=std::complex<double>;Path path;double sr=rack.fs*(v(PhaseMode)==1?2:1);
   if(rate!=sr){rate=sr;for(int k=0;k<=320;k++){const double turn=3.14159265*20*pow(1000.,k/320.)/sr;flat[k]=turn;bent[k]=tan(std::min(3.14159265*.475,turn));}}
   double totals[5][321]{},motion[5][321]{},limit[321]{};
   int selected=int(local(Chan));bool used[5]{};
   auto& sumBins=totals[selected];auto& live=motion[selected];
   for(int a=0;a<count;a++){
    int i=active[a],j=i*Count;auto&cache=curves[i];
    int channel=int(v(j+Chan));used[channel]=true;double gain=v(j+Gain);
    int type=v(j+Shape),n=type==3||type==4?1+cutSteps(j):1;
    const bool nova=v(Voicing)>0;double hz=v(j+Freq),q0=qReal(nova,type,v(j+Q)),blend=v(j+Parallel)*.01;const bool fine=v(Exact)>0&&(type<5||(nova&&type==6))&&n<5;const double*omega=fine?flat:bent;auto warp=[fine,sr](double f){const double turn=3.14159265*std::min(.475,f/sr);return fine?turn:tan(turn);};
    if(cache.sr!=sr||cache.hz!=hz||cache.q!=q0||cache.gain!=gain||cache.type!=type||cache.n!=n||cache.blend!=blend||cache.fine!=fine){cache.fine=fine;
     cache.sr=sr;cache.hz=hz;cache.q=q0;cache.gain=gain;cache.type=type;cache.n=n;cache.blend=blend;
     double pre=warp(hz),A=amp(.5*gain);
     for(int k=0;k<=320;k++){
      Z u(0,omega[k]/pre),h=1;
     if(n>4)for(const auto& t:walls){const Z a=type==3?1./u:u;h*=(a*a/(t.z*t.z)+1.)/(a*a/(t.w*t.w)+a/(t.w*t.q)+1.);}
     else for(int z=0;z<n;z++){
      double q=n==1?q0:.5/cos((2*z+1)*3.14159265/(4*n))*(nova&&z==n-1?q0*1.41421356:1);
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
    for(int k=0;k<=320;k++)totals[channel][k]+=cache.data[k];
    if(type<3&&v(j+prism::Range)!=0){
     double q=nova?q0:focusedQ(q0),pre=warp(hz);const int forma=nova?type:0;
     double rg=v(j+prism::Range),reduction=std::copysign(double(rack.gr[i].load()),rg);
     double m=amp(.5*rg),now=amp(.5*reduction);
     for(int k=0;k<=320;k++){
      double u=omega[k]/pre,term=(1-u*u)*q/u,t=term*term;
      auto bell=[&](double A){if(!forma)return 10*log10((t+A*A)/(t+1/(A*A)));const double A2=A*A,x=u*u*(forma==1?A:1/A),b=x/(q*q),o=forma==1?A2-x:1-x*A2;return 10*log10((o*o+b*A2)/((1-x)*(1-x)+b));};
      double amount=bell(now);motion[channel][k]+=amount;
      if(channel==selected)limit[k]+=i==s?bell(m):amount;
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
   int legend=55;
   if(!count)used[0]=true;
   for(int c=0;c<5;c++)if(used[c]&&!(aberta&&emCima)){
    // v10.2: rotulo curto e tipo de linha por destino, para ler duas curvas que coincidem
    const char* labels[]={"ST","M","S","L","R"};
    rect({legend,100,79,23},bg,5);{Path sample;sample.startNewSubPath(float(legend+10),111.5f);sample.lineTo(float(legend+40),111.5f);strokeChannel(g,sample,c,2.f);}
    txt({legend+44,100,32,23},labels[c],channelColour(c),14,true);legend+=84;
   }
   for(int i=0;i<5;i++){
    int c=(selected+i+1)%5;if(!used[c])continue;
    Path line;
    for(int k=0;k<=320;k++){
     float x=52+k*3.425f,y=yy(std::clamp(totals[c][k]+motion[c][k],-25.,25.));
     if(!k)line.startNewSubPath(x,y);else line.lineTo(x,y);
    }
    if(c==selected){g.setColour(col(channelColour(c)).withAlpha(.14f));g.strokePath(line,PathStrokeType(6.f));}
    strokeChannel(g,line,c,c==selected?2.8f:2.0f);
   }
   for(int i=0;i<N;i++)if(v(i*Count+On)||(i==s&&!deleted[i])){
    int j=i*Count,x=int(xx(v(j+Freq))),y=int(yy(v(j+Shape)>=3?0:v(j+Gain)));
    int tone=!v(j+On)?grey:bandColour(j);
    if(v(j+prism::Range)&&v(j+Shape)<3){
     int bin=std::clamp(int((x-52)/3.425+.5),0,320);
     int dest=std::clamp(int(Y(bin,i==s?limit[bin]:v(j+prism::Range))),110,690);
     int dx=x>1100?x-29:x+29;
     if(i==s&&aberta){
      g.setColour(col(tone));g.drawLine(x,dest,dx,dest,1.5f);
      rect({dx-9,dest-6,18,12},tone,4);g.setColour(col(bg));g.drawHorizontalLine(dest,dx-5,dx+5);
      hits.push_back({{dx-13,dest-11,26,22},-19});
     }
     g.setColour(col(tone).withAlpha(.52f));g.drawLine(x,y,x,dest,4);g.drawHorizontalLine(dest,x-7,x+7);
     // Setinha: anda do ponto ate o Range conforme a banda comprime ou realca agora; o numero aparece quando ela age.
     if(v(j+On)){const float agora=rack.gr[i].load(),faixa=std::abs(v(j+prism::Range)),a=std::clamp(agora/std::max(.1f,faixa),0.f,1.f),ys=y+(dest-y)*a;
      Path seta;seta.addTriangle(x-6.f,ys,x-19.f,ys-7,x-19.f,ys+7);g.setColour(col(bg));g.strokePath(seta,PathStrokeType(3.f));g.setColour(C(0xffffc83a));g.fillPath(seta);
      if(agora>=.1f){const Box n(x-68,int(ys)-9,46,18);rect(n,bg,4);txt(n,(v(j+prism::Range)>0?"+":"-")+Str(agora,1),0xffc83a,12,true);}}}
    g.setColour(col(tone));g.fillEllipse(x-8.f,y-8.f,16,16);
    if(i==s&&aberta){g.drawEllipse(x-12.f,y-12.f,24,24,1.5f);
     Box tag(std::clamp(x-88,30,984),(local(prism::Range)>0&&y<640)||y<135?y+20:y-49,176,30);rect(tag,0x243244);txt(tag,display(j+Freq)+"   "+((v(j+Shape)==3||v(j+Shape)==4)?display(j+Slope):v(j+Shape)>=3?display(j+Shape):display(j+Gain)),white,15,true);}
    hits.push_back({{x-14,y-14,28,28},-200-i});
   }
   // Leitura sob o cursor: frequencia e ganho exatos do ponto, e o total da curva ali.
   if(Box(52,110,1097,580).contains(hover)&&drag<0&&hint.text.isEmpty()){
    const double hz=20*pow(1000.,std::clamp((hover.x-52)/1096.,0.,1.)),gdb=(400-hover.y)/11.6;
    const int bin=std::clamp(int((hover.x-52)/3.425+.5),0,320);const double curve=sumBins[bin]+live[bin];
    g.setColour(col(white).withAlpha(.16f));g.drawVerticalLine(hover.x,110,690);g.drawHorizontalLine(hover.y,52,1148);
    const Str t=(hz>=1000?Str(hz/1000,2)+" kHz":Str(int(hz+.5))+" Hz")+"   "+(gdb>0?"+":"")+Str(gdb,1)+" dB   "+Str::fromUTF8("·")+"   curve "+(curve>0?"+":"")+Str(curve,1)+" dB";
    Box r(std::clamp(hover.x+12,56,1148-256),std::clamp(hover.y-34,112,664),256,24);rect(r,0x0b1019,5);txt(r,t,white,13,true);}
   // Prisma Analog (v13): faixa curta com Mix, Output, mensagem e latencia; os controles da banda so aparecem com a
   // banda selecionada, numa paleta que fica do lado oposto ao ponto (Escape ou clique vazio fecha).
   for(int k=0;k<2;k++){const Box r(26+k*186,63,180,28);const int id=k?int(Output):int(Wet);A::chip(g,r.toFloat(),false,false);
    txt({r.getX()+10,63,60,28},k?"OUTPUT":"MIX",tinta,12,true,Justification::centredLeft);A::slider(g,{float(r.getX()+66),71.f,54.f,12.f},rack.pars[id]->getValue());txt({r.getX()+122,63,56,28},display(id),led,13,true);hits.push_back({r,id,{r.getX()+122,63,56,28}});}
   {const Str msg=timeout?message:softWall()?pt("Linear Phase: nesta frequência o Brickwall sai mais suave que a curva"):!aberta?pt("Duplo clique cria banda   /   Clique num ponto edita")
     :dyn?pt("Arraste a alça colorida para o Range   /   Escape fecha"):pt("Roda: Slope nos cortes, Q nas demais   /   Shift: fino   /   Escape fecha");
    abtn({404,63,92,28},"SMOOTH",Smooth,v(Smooth)>0);
    if(v(Smooth)>0)for(int k=0;k<2;k++){const Box r(502+k*186,63,180,28);const int id=k?SmoothSharp:SmoothDepth;A::chip(g,r.toFloat(),false,false);
     txt({r.getX()+10,63,60,28},k?"SHARP":"DEPTH",tinta,12,true,Justification::centredLeft);A::slider(g,{float(r.getX()+66),71.f,54.f,12.f},rack.pars[id]->getValue());txt({r.getX()+122,63,56,28},display(id),led,13,true);hits.push_back({r,id,{r.getX()+122,63,56,28}});}
    else txt({504,61,384,32},msg,tinta,13);}
   {const int lag=rack.getLatencySamples();txt({892,61,276,32},Str::fromUTF8("Latency   ")+(lag?Str(lag)+" samples  ("+Str(1000.*lag/std::max(1.,double(rack.fs)),1)+" ms)":Str("0")),tinta,13,true,Justification::centredRight);}
   if(aberta){
    // lugar fixo: centrada, embaixo; sobe so quando o ponto da banda, ao ser escolhido ou solto, cairia sob ela
    const bool livre=dyn&&local(Free);const int pw=dyn?1044:(local(Shape)<3?640:470),ph=livre?200:148;
    const int x0=(W-pw)/2,y0=emCima?126:686-ph;
    A::bandeja(g,{float(x0),float(y0),float(pw),float(ph)},12,false);
    abtn({x0+pw-38,y0+8,28,24},"x",-71);
    abtn({x0+16,y0+12,112,36},local(On)?"Active":"Bypass",b+On,local(On));
    abtn({x0+16,y0+56,112,36},display(b+Shape),b+Shape);
    abtn({x0+16,y0+100,112,36},display(b+Chan),b+Chan,true);
    aknob(x0+194,y0+71,40,b+Freq,"Frequency");
    if(local(Shape)<3)aknob(x0+304,y0+71,40,b+Gain,"Gain");
    else if(local(Shape)==3||local(Shape)==4)afield({x0+254,y0+48,100,52},"Slope",b+Slope);
    if(v(Voicing)>0||!((local(Shape)==3||local(Shape)==4)&&local(Slope)))aknob(x0+414,y0+71,40,b+Q,"Q");
    if(dyn){
     abtn({x0+474,y0+12,130,36},"Dynamic ON",-15,true);
     abtn({x0+474,y0+56,130,36},local(Source)?"Sidechain 3/4":"SC   /   Internal",b+Source,local(Source));
     txt({x0+474,y0+100,130,36},(rack.gr[s].load()<.05f?Str("0.0"):Str((local(prism::Range)>0?1:-1)*rack.gr[s].load(),1))+" dB",0xffc83a,16,true);
     int keys[]={Thresh,prism::Range,Ratio,Parallel,Atk,Rel,Mode,Free};
     const char* labels[]={"Threshold","Range","Ratio","Blend","Attack","Release","Detector","Filter"};
     for(int k=0;k<8;k++)afield({x0+612+k%4*97,y0+34+k/4*54,93,50},labels[k],b+keys[k]);
     if(livre){afield({x0+16,y0+148,140,44},"Low cut",b+Low);afield({x0+162,y0+148,140,44},"High cut",b+High);
      txt({x0+310,y0+152,400,36},"Os cortes afetam apenas o detector",tinta,14);}
    }else if(local(Shape)<3)abtn({x0+474,y0+54,150,40},"Make Dynamic",-15);
   }
  }else{
   button({238,13,112,35},"Compressor",-8,!scPage);
   button({358,13,125,35},v(RouteSC)?"Sidechain *":"Sidechain",-9,scPage);
   if(scPage){
    button({508,13,114,35},pt("Comp only"),RouteSC,!v(RouteSC));
    button({631,13,114,35},pt("SC only"),RouteSC,v(RouteSC)==1);
    button({754,13,122,35},"Comp + SC",RouteSC,v(RouteSC)==2);
    button({900,13,121,35},"Listen SC",-10,rack.monitor==slot);
    button({1030,13,144,35},"SC Delta",-11,rack.monitor==2);
    const char* presets[]={"Kick > 808","Kick > Melody","808 > Melody","Kick + 808 > Melody","Split 3 / 4","Vocal > Beat"};
    for(int i=0;i<6;i++)button({20+i*194,61,186,33},presets[i],-40-i);
   }else{
    button({512,13,172,35},"Mode     "+display(Order),Order,true);
    button({835,13,106,35},"Reset",-20);button({948,13,107,35},"Kick > 808",-24);button({1062,13,112,35},"Mix Bus",-25);
    button({22,61,101,33},v(b+On)?"Active":"Bypass",b+On,v(b+On));
    button({134,61,161,33},v(b+Source)?"External   3 / 4":"Internal",b+Source,v(b+Source),mint);
    button({303,61,133,33},display(b+Mode),b+Mode);
    button({445,61,132,33},display(b+Chan),b+Chan);
    button({587,61,186,33},"Stereo link   "+display(b+Link),b+Link);
    button({784,61,112,33},"Delta",Delta,v(Delta),mint);
    if(v(RouteSC)==1)button({911,61,263,33},pt("SC only    /    Enable main"),-17,true,mint);
    else txt({910,61,264,33},"OUT    "+Str(db(rack.out),1)+" dBFS",rack.out>1?0xff8075:grey,16,true);
   }
   rect({20,105,1160,340},0x111c2b);
   for(int n=0;n<=72;n+=12){g.setColour(col(0x253448));g.drawHorizontalLine(ty(-n),57,1139);
    txt({20,int(ty(-n))-10,36,20},Str(-n),grey,14);}
   int idx=scPage?slot+1:0,h=rack.clockPos.load();
   for(int pass=0;pass<3;pass++){
    Path path;for(int k=0;k<1080;k++){
     float sample=rack.trace[idx][pass][(h+120+k)%1200];
     float y=pass==2?121+std::min(305.f,sample*12.75f):ty(db(sample));
     if(!k)path.startNewSubPath(58,y);else path.lineTo(58+k,y);
    }
    int c=pass==0?0x80a1df:pass==1?mint:gold;
    g.setColour(col(c).withAlpha(pass==1?.8f:1.f));g.strokePath(path,PathStrokeType(pass==2?2.3f:1.25f));
    if(pass!=2){path.lineTo(1137,427);path.lineTo(58,427);path.closeSubPath();g.setColour(col(c).withAlpha(.16f));g.fillPath(path);}
   }
   for(int n=0;n<=24;n+=6)txt({1140,int(121+12.75*n)-10,38,20},Str(n),gold,13);
   float cap=v(b+prism::Range);
   float capY=121+12.75f*std::min(24.f,cap);
   if(cap<=24){
    g.setColour(col(gold).withAlpha(.86f));for(int k=58;k<1130;k+=12)g.drawHorizontalLine(int(capY),k,k+7);
   }
   int y=int(ty(v(b+Thresh)));g.setColour(col(white));g.drawHorizontalLine(y,58,1138);
   Box badge(71,y-14,183,28);rect(badge,white,5);txt(badge,"Threshold   "+display(b+Thresh),bg,15,true);
   Box capBox(921,std::clamp(int(capY)-13,108,415),208,26);
   rect(capBox,0x473324,5);txt(capBox,"Range   /   max. "+Str(cap,1)+" dB",gold,15,true);
   hits.push_back({{55,y-15,1086,30},-18});
   txt({21,450,238,26},v(b+Source)?"External trigger   3 / 4":"Input",0x94b3f2,15,true);
   txt({261,450,143,26},pt("Output"),mint,15,true);
   float red=scPage?rack.reduction[slot].load():rack.gr[int(v(Order))].load();
   txt({421,450,257,26},pt("Reduction    ")+Str(red,1)+" dB",gold,16,true);
   if(scPage){
    button({698,449,123,29},"Band 1",-12,!slot);button({830,449,123,29},"Band 2",-13,slot);
    button({962,449,212,29},v(b+On)?"Band on":"Band off",b+On,v(b+On));
   }else{
    txt({710,450,460,26},"Arraste a linha branca para ajustar o threshold",grey,15);
   }
   rect({20,487,1160,126},0x141f30);
   dial(99,551,b+Thresh,"Threshold");dial(244,551,b+Atk,"Attack");dial(390,551,b+Rel,v(b+prism::Grid)?"Release  /  Sync":"Release",mint);
   if(scPage||v(Order)==2)dial(537,551,b+Ratio,"Ratio");
   else field({475,524,124,51},v(Order)?"Curve":"Ratio",b+Shape);
   dial(680,551,b+prism::Range,"Range");dial(822,551,b+Knee,"Knee");
   if(scPage){dial(961,551,b+Hold,"Hold");dial(1103,551,b+Trim,"Key gain");}
   else{dial(961,551,b+Gain,"Makeup");dial(1103,551,Wet,"Mix");}
   field({20,625,113,50},"Tempo",Clock);
   if(v(Clock))field({140,625,131,50},"BPM",Manual);
   else txt({140,625,131,50},Str(bpm(),1)+" BPM",mint,17,true);
   field({278,625,117,50},"Sync",b+prism::Grid);
   if(scPage){
    int x1=int(fpos(v(b+Freq))),x2=int(fpos(v(b+Q)));
    rect({406,618,576,60},0x111d2b);
    txt({419,619,158,22},display(b+Freq),mint,15,true,Justification::centredLeft);
    txt({583,619,227,22},pt("TARGET RANGE"),grey,13,true);
    txt({808,619,160,22},display(b+Q),mint,15,true,Justification::centredRight);
    rect({434,645,522,25},0x253448,3);rect({x1,645,std::max(1,x2-x1),25},0x236557,3);
    // Rotulo da escala que cairia sob um puxador some (o puxador por cima tirava o contraste do numero).
    for(int f:{50,100,200,500,1000,2000,5000,10000}){const int px=int(fpos(f));if((px+20>x1-15&&px-20<x1+2)||(px+20>x2-2&&px-20<x2+15))continue;txt({px-20,645,40,25},f<1000?Str(f):Str(f/1000)+"k",white,12);}
    hits.push_back({{418,641,555,36},-33});
    for(int side=0;side<2;side++){
     int x=side?x2:x1;int start=side?x:x-13;
     rect({start,642,13,31},mint,4);g.setColour(col(bg));g.drawVerticalLine(start+6,650,665);
     hits.push_back({{start-2,640,17,35},side?-32:-31});
    }
    button({991,619,181,27},"Full range",-14);
    button({991,650,181,27},extra?"Close":"More",-16,extra);
    if(!extra)field({20,682,155,49},"Input",b+Pick);
   }else{
    field({403,625,142,50},"Lookahead",Ahead);field({554,625,141,50},"Output",Output);
    if(!v(b+prism::Grid))field({704,625,143,50},"Release auto",b+AutoR);
    else txt({704,625,143,50},"Fixed time",mint);
    button({855,625,319,50},extra?"Close":"More",-16,extra);
   }
   if(extra){
    if(scPage){
     field({20,683,155,48},"Source",b+Source);field({184,683,155,48},"Key filter",b+Free);
     if(v(b+Free)){field({348,683,153,48},"Low cut",b+Low);field({510,683,153,48},"High cut",b+High);}
     field({672,683,153,48},"Detector",b+Mode);field({834,683,153,48},"Link",b+Link);field({996,683,178,48},"Target",b+Chan);
    }else{
     field({20,683,170,48},pt("Colour"),b+prism::Colour);field({201,683,153,48},"Hold",b+Hold);
     field({365,683,155,48},"Detector gain",b+Trim);field({531,683,155,48},pt("Auto makeup"),b+Makeup);
     if(v(Order)==2)field({697,683,190,48},pt("Action"),b+Action);
     field({898,683,276,48},"Detector channel",b+Pick);
    }
   }else if(scPage){
    txt({188,687,978,39},!v(RouteSC)?pt("SC desligado. Selecione Só SC ou Comp + SC."):!v(b+On)?"Ative a banda selecionada.":v(b+Source)&&rack.detector[slot]<.00003f?"Sem sinal externo. Envie o disparador para 3/4.":pt("Arraste as pontas para definir a faixa. Range limita a redução."),grey,15);
   }else txt({20,687,1154,39},v(b+prism::Grid)?"Sync ativo   /   Arraste Release para voltar ao tempo manual":scPage?pt("Entrada 3/4 dispara a redução somente na faixa selecionada"):"Shift para ajuste fino    /    Clique direito para digitar",grey,15);
  }
  prisma::ui::drawHint(g,hint,{0,0,W,H},col(accent));
 }
 int hit(const MouseEvent&e){for(auto i=hits.rbegin();i!=hits.rend();i++)if(i->b.contains(px(e),py(e)))return i->key;return -1;}
 // Clique parado no numero abre a digitacao; arrastar a partir dele ajusta.
 int digita=-1;Box campoDigita;
 bool noCampo(const MouseEvent&e){for(auto i=hits.rbegin();i!=hits.rend();i++)if(i->b.contains(px(e),py(e))){campoDigita=i->campo;return i->campo.contains(px(e),py(e));}return false;}
 std::unique_ptr<TextEditor> campo;int campoId=-1;
 void digitar(int i,Box r){
  fechaCampo(false);campoId=i;campo=std::make_unique<TextEditor>();addAndMakeVisible(*campo);campo->setJustification(Justification::centred);campo->setInputRestrictions(9,"0123456789.,-");
  const float k=getWidth()/float(W);campo->setFont(Font(16*k,Font::bold));campo->setBounds((r.toFloat()*k).toNearestInt());
  campo->setText(Str(v(i),2),false);campo->onReturnKey=[this]{fechaCampo(true);};campo->onEscapeKey=[this]{fechaCampo(false);};campo->onFocusLost=[this]{fechaCampo(true);};
  if(isShowing()){campo->grabKeyboardFocus();campo->selectAll();}}
 void fechaCampo(bool ok){if(campoId<0)return;const int i=campoId;campoId=-1;const Str s=campo->getText().replaceCharacter(',','.');campo->setVisible(false);
  if(ok&&s.containsAnyOf("0123456789")){float x=s.getFloatValue();if(i==Output&&!IS_EQ)x=std::clamp(x,-24.f,24.f);else if(auto*q=par(i)){const auto& nr=q->getNormalisableRange();x=std::clamp(x,nr.start,nr.end);}set(i,x);}repaint();}
 void mouseDown(const MouseEvent&e)override{
  fechaCampo(true);int i=hit(e),j=base();repaint();hint.clear();digita=-1;
  if(i==-50){presetMenu();return;}
  if(i==-51||i==-52){if(ab.onB!=(i==-52)){ab.toggle(rack);std::fill_n(deleted,N,false);extra=false;}return;}
  if(i==-53){outHold.v=-120;return;}
  if(IS_EQ&&(i==-71||(i==-1&&Box(52,110,1097,580).contains(px(e),py(e))))){aberta=false;return;}
  if(i==-19){drag=j+prism::Range;rangeDrag=true;init=v(drag);gesto(drag,true);return;}
  if(i==-8||i==-9){extra=false;openSC(i==-9);return;}
  if(IS_EQ&&i==j+Source)extra=!v(i);
  if(i==-17){set(RouteSC,0);return;}
  if(i==-18){thresholdDrag=true;drag=j+Thresh;gesto(drag,true);return;}
  if(i==-15){dynamic(j,!local(prism::Range));lugar();extra=false;return;}
  if(i==-16){extra=!extra;return;}
  if(scPage){
   if(i==-31||i==-32||i==-33){
    handle=i==-31?j+Freq:i==-32?j+Q:std::abs(px(e)-fpos(v(j+Freq)))<=std::abs(px(e)-fpos(v(j+Q)))?j+Freq:j+Q;
    paired=handle==j+Freq?j+Q:j+Freq;
    gesto(handle,true);if(i==-33)slideLimit(px(e));return;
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
   drag=j+Freq;second=j+Gain;gesto(drag,true);gesto(second,true);return;
  }
  if(i<=-20){preset(-i-20);extra=false;return;}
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
   editor->setSize(128,32);editor->setText(Str(v(i),3));editor->selectAll();
   auto& call=CallOutBox::launchAsynchronously(std::unique_ptr<Component>(editor),{e.getScreenX(),e.getScreenY(),1,1},nullptr);
   editor->onReturnKey=[safe=SafePointer<Panel>(this),editor,i,&call]{
    if(safe)safe->set(i,editor->getText().replaceCharacter(',', '.').getFloatValue());call.dismiss();};
   editor->onEscapeKey=[&call]{call.dismiss();};editor->grabKeyboardFocus();return;
  }
  if(auto*c=dynamic_cast<AudioParameterChoice*>(p)){
   if(IS_EQ&&i<Wet&&i%Count==Slope){
    PopupMenu m;auto all=c->choices;all.add("Brickwall");for(int k=0;k<all.size();k++)m.addItem(k+1,all[k],true,k==cutSteps(j));
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),[safe=SafePointer<Panel>(this),j](int n){if(safe&&n){safe->pickSlope(j,n-1);safe->repaint();}});return;
   }
   if(c->choices.size()==2){set(i,1-v(i));return;}
   PopupMenu m;int j=0;for(auto t:c->choices){++j;m.addItem(j,t,true,j==int(v(i))+1);}
   m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),[safe=SafePointer<Panel>(this),i](int n){if(safe&&n==99){safe->set(Exact,safe->v(Exact)>0?0:1);safe->repaint();}else if(safe&&n){safe->set(i,n-1);if(i==Order)safe->select(n-1);if(IS_EQ&&i==safe->base()+Shape&&n>=4)safe->dynamic(safe->base(),false);safe->repaint();}});return;
  }
  if(e.getNumberOfClicks()==1&&noCampo(e))digita=i;
  drag=i;init=p->getValue();p->beginChangeGesture();horiz=i==Wet||i==Output||(IS_EQ&&(i==SmoothDepth||i==SmoothSharp));
 }
 void mouseDrag(const MouseEvent&e)override{
  if(handle>=0){slideLimit(px(e)+(handle<paired?6:-6));return;}
  if(drag<0)return;if(e.getDistanceFromDragStart()>2)digita=-1;
  if(horiz){envia(drag,std::clamp(init+e.getDistanceFromDragStartX()*W/(getWidth()*(e.mods.isShiftDown()?266.f:38.f)),0.f,1.f));repaint();return;}
  if(rangeDrag){
   float amount=std::clamp(init-e.getDistanceFromDragStartY()*H/(11.6f*getHeight()),-24.f,24.f);
   if(std::abs(amount)<.1f)amount=std::copysign(.1f,init);
   auto*p=rack.pars[drag];p->setValueNotifyingHost(p->convertTo0to1(amount));
  }else if(thresholdDrag){auto*p=rack.pars[drag];p->setValueNotifyingHost(p->convertTo0to1(std::clamp((121-py(e))/4.25,-72.,0.)));}
  else if(second>=0){auto*p=rack.pars[drag];p->setValueNotifyingHost(p->convertTo0to1(20*pow(1000.,std::clamp((fino(e).x-52)/1096.,0.,1.))));if(local(Shape)<3)envia(second,std::clamp((yy(-24)-fino(e).y)/(yy(-24)-yy(24)),0.f,1.f));}
  else envia(drag,std::clamp(init-e.getDistanceFromDragStartY()/(e.mods.isShiftDown()?1800.f:240.f),0.f,1.f));
  repaint();
 }
 void mouseUp(const MouseEvent&)override{if(IS_EQ&&second>=0)lugar();for(int i:{drag,second,handle})if(i>=0)gesto(i,false);drag=second=handle=-1;thresholdDrag=rangeDrag=horiz=false;if(digita>=0){const int i=digita;digita=-1;digitar(i,campoDigita);}}
 void mouseDoubleClick(const MouseEvent&e)override{
  int i=hit(e);if(i>=0){auto*p=rack.pars[i];if(!dynamic_cast<AudioParameterChoice*>(p))set(i,p->convertFrom0to1(p->getDefaultValue()));}
  if(IS_EQ&&i==-1&&Box(52,110,1097,580).contains(px(e),py(e)))addAt(px(e),py(e));
 }
 float residue=0;int lastWheel=-1;
 void mouseWheelMove(const MouseEvent&e,const MouseWheelDetails&w)override{
  int i=hit(e);
  if(IS_EQ&&i<=-200){
   int n=-i-200,j=n*Count;int type=int(v(j+Shape));
   i=j+((type==3||type==4)?Slope:Q);
   if(i==j+Slope&&s!=n&&w.deltaY!=0&&!w.isInertial)select(n);
  }
  if(IS_EQ&&i>=0&&i<Wet&&i%Count==Slope){
   if(!w.deltaY||w.isInertial)return;
   if(i!=lastWheel||w.deltaY*residue<0)residue=0;
   lastWheel=i;int direction=w.deltaY>0?1:-1;
   if(w.isSmooth){residue+=w.deltaY;if(std::abs(residue)<.12f)return;residue-=.12f*direction;}
   else residue=0;
   const int next=std::clamp(cutSteps(i-Slope)+direction,0,4);
   pickSlope(i-Slope,next);
   repaint();return;
  }
  if(i>=0){auto*p=rack.pars[i];if(!dynamic_cast<AudioParameterChoice*>(p)){
   if(!IS_EQ&&i==base()+Rel&&v(base()+prism::Grid)){set(i,synced(base()));set(base()+prism::Grid,0);}
   set(i,p->convertFrom0to1(std::clamp(p->getValue()+w.deltaY*.12f,0.f,1.f)));repaint();}}
 }
};
AudioProcessorEditor* Rack::createEditor(){return new Panel(*this);}
