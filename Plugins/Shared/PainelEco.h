// Geometria, desenho e mouse do Prisma Delay e do Prisma Reverb, incluido dentro do Panel de cada um. Os dois tem a mesma disposicao:
// modos a esquerda, visor com os tempos no meio, roteamento ou tamanho e BPM a direita, knobs embaixo. DELAY=1 ou 0 escolhe o plugin.
static constexpr int CW=131,TOPO=72,VH=DELAY?192:230;
R knob(int k){return DELAY?R(21+CW*k,276,CW,196):R(21+CW*(k%7),312+152*(k/7),CW,150);}
static constexpr float RAIO=DELAY?58.f:46.f;
juce::Point<float> eixo(int k){const auto r=knob(k);return {r.getCentreX()+.5f,r.getY()+(DELAY?92.f:67.f)};}
R campoBox(int k){const auto r=knob(k);return DELAY?R(r.getX()+8,r.getY()+160,115,30):R(r.getX()+10,r.getY()+118,111,27);}
R choice(int j){constexpr int h=(VH-12)/3;return {j<6?20+108*(j%2):724,TOPO+(h+6)*(j<6?j/2:j-6),104,h};}
int group(int i){return i<6?0:1;}
int pick(int i){return group(i)==0?i:i%3;}
int index(int i){return group(i)?Size:Type;}
R bpmBox(){return {836,TOPO,104,VH};}
R visorBox(){return {250,TOPO+5,460,VH-10};}
R presetBox(){return {318,11,214,36};}
R abBox(int k){return {542+48*k,11,42,36};}
R meterBox(){return {648,8,292,42};}
bool center(){return DELAY&&int(val(Size))==2;}
int cells(){return DELAY&&!center()?3:2;}
R cell(int i){const auto v=visorBox();const int w=v.getWidth()/cells();return {v.getX()+w*i,DELAY?v.getY()+4:v.getBottom()-104,w,102};}
R leitura(int i){const auto r=cell(i);return {r.getX()+4,r.getY()+22,r.getWidth()-8,40};}
R ficha(int i){const auto r=cell(i);const int w=std::min(176,r.getWidth()-14);return {r.getCentreX()-w/2,r.getY()+68,w,30};}
float bpmAtual(){const float b=fx.tempo.load();return b>0?b:val(Manual);}
#if DELAY
static R linkBox(){return {259,274,46,24};}
R relogio(int k){return {bpmBox().getX()+6+47*k,bpmBox().getBottom()-40,45,32};}
int param(int i){if(i==cells()-1)return Life;return val(Sync)>0?Pre+i:ox::Time+i;}
float esquerda(){return secs(bpmAtual(),val(Sync)?int(val(Pre)):0,val(ox::Time));}
float direita(){return center()?esquerda():std::clamp(secs(bpmAtual(),val(Sync)?int(val(Decay)):0,val(Amount))+.001f*val(Offset),.005f,8.f);}
// Tempo ate -60 dB de verdade: o feedback para em 92%, entao eco curto com cauda longa termina antes do pedido.
float alcance(float fb){return fb<=.0001f?0:std::max(esquerda(),direita())*6.907755f/-std::log(std::min(.92f,fb));}
#else
R chaveBox(int k){const auto r=knob(13);return {r.getX()+4,r.getY()+34+48*k,CW-8,38};}
int param(int i){return Pre+i;}
#endif
static bool aoContrario(int id){return !DELAY&&id==Low;}
float norma(int id){float n=fx.par[id]->convertTo0to1(val(id));
#if DELAY
 const float life=lifeTime(bpmAtual(),int(val(Life)));if(id==Mid&&life>0)n=100*feedback(esquerda(),life,0)/92;
#endif
 return aoContrario(id)?1-n:n;}

// ---- digitar ----
int digita=-1; // clique parado num numero digita; arrastar a partir dele ajusta
void abre(int codigo,R r,const String& s){edit=codigo;field.setBounds(r.reduced(1));field.setFont(Font(16,Font::bold));field.setText(s,false);field.setVisible(true);if(isShowing()){field.grabKeyboardFocus();field.selectAll();}}
void number(int i,R r){float x=val(i);
#if !DELAY
 if(i>=Low&&i<=High)x*=.24f;
#endif
 abre(i,r,String(x,spec[i].step<.1f?2:spec[i].step<1||(!DELAY&&i>=Low&&i<=High)?1:0));}
void numeroTempo(int i){
#if DELAY
 const bool cauda=i==cells()-1;const float life=lifeTime(bpmAtual(),int(val(Life)));
 abre(1000+i,leitura(i),cauda?String(life>0?std::min(life,alcance(.92f)):alcance(.01f*val(Mid)),2):String(1000*(i?direita():esquerda()),0));
#else
 abre(1000+i,leitura(i),i?String(rt(bpmAtual(),int(val(Decay)),val(ox::Time)),2):String(1000*preSec(bpmAtual(),int(val(Pre))),1));
#endif
}
// Aceita numero (ms nos tempos, segundos na cauda) ou divisao escrita, como 1/8 ou 1/8T.
void aplicaTempo(int i,String s){
 s=s.removeCharacters(" ").toUpperCase();const int id=param(i);
 if(s.contains("/")){
#if DELAY
  const int alvo=id==Life?Life:Pre+i;for(int k=0;k<=int(spec[alvo].hi);k++)if(fmt(alvo,float(k)).toUpperCase()==s){if(alvo!=Life&&!(val(Sync)>0))put(Sync,1);put(alvo,float(k));return;}
#else
  for(int k=0;k<=int(spec[id].hi);k++)if(fmt(id,float(k)).toUpperCase()==s){put(id,float(k));return;}
#endif
  return;}
 float x=s.replaceCharacter(',','.').getFloatValue();if(!s.containsAnyOf("0123456789")||x<0)return;const bool ms=s.contains("MS"),seg=!ms&&s.contains("S");
#if DELAY
 if(id==Life){if(ms)x*=.001f;put(Mid,100*feedback(esquerda(),std::max(.01f,x),0));put(Life,0);return;}
 if(seg)x*=1000;const float l=1000*esquerda(),r=1000*direita()-val(Offset);
 if(val(Sync)>0){put(ox::Time,l);put(Amount,r);put(Sync,0);}
 put(ox::Time+i,i?x-val(Offset):x);
#else
 const float b=bpmAtual();
 if(i==0){if(seg)x*=1000;int melhor=0;for(int k=0;k<=int(spec[Pre].hi);k++)if(std::abs(1000*preSec(b,k)-x)<std::abs(1000*preSec(b,melhor)-x))melhor=k;put(Pre,float(melhor));return;}
 if(ms)x*=.001f;x=std::max(.02f,x);int melhor=0;auto escala=[&](int k){return x/(60/b*beats[k]);};
 for(int k=0;k<=int(spec[Decay].hi);k++)if(std::abs(std::log(escala(k)))<std::abs(std::log(escala(melhor))))melhor=k;
 put(Decay,float(melhor));put(ox::Time,jlimit(spec[ox::Time].lo,spec[ox::Time].hi,100*escala(melhor)));
#endif
}
void finish(bool accept){const int i=edit;if(i<0)return;edit=-1;auto s=field.getText();field.setVisible(false);if(!accept)return;
 if(i>=1000){aplicaTempo(i-1000,s);repaint();return;}
 s=s.replaceCharacter(',','.');if(s.containsAnyOf("0123456789")){float x=s.getFloatValue();
#if !DELAY
  if(i>=Low&&i<=High)x/=.24f;
#endif
  change(i,x);}
 repaint();}

// ---- desenho ----
void paint(Graphics& g)override{auto cronometro_=ritmo.mede();
 namespace A=prisma::analog;canvas(g,mint,getWidth(),getHeight());const Colour lilas=mint.brighter(.45f);
 auto label=[&](const String& s,R r,float h,Colour c,float espaco=0){prisma::ui::rotulo(g,s,r,h,c,espaco);};
 prism(g,mint,21,12,250,DELAY?"PRISMA    DELAY":"PRISMA    REVERB");
 prisma::ui::topo(g,presetBox(),presets.current,abBox(0),abBox(1),ab.onB);
 {const R m=meterBox();A::rebaixo(g,m.toFloat(),7);
  for(int k=0;k<2;k++){const float d=k?outDb:inDb;auto& h=k?outHold:inHold;h.update(d);
   label(k?"OUT":"IN",{m.getX()+6,m.getY()+4+k*18,34,16},11,grey);
   prisma::ui::meterBar(g,juce::Rectangle<float>(m.getX()+42.f,m.getY()+6.f+k*18,184,12),d,h.v,k?gold:mint,false,48,false);
   label(prisma::ui::dbText(d),{m.getRight()-62,m.getY()+4+k*18,58,16},12,d>-.5f?prisma::tema::erro:ink);}}
#if !DELAY
 if(reversa){paintReverso(g);prisma::ui::drawHint(g,hint,getLocalBounds(),mint);return;}
#endif
 for(int j=0;j<9;j++)prisma::ui::tecla(g,choice(j),DELAY&&j==8?String("Center"):fmt(index(j),pick(j)),int(val(index(j)))==pick(j),15);
 const float b=bpmAtual();const bool host=fx.tempo.load()>0;const R bp=bpmBox();A::chip(g,bp.toFloat(),false,false);
 label(host?"HOST BPM":"BPM",{bp.getX(),bp.getY()+(DELAY?20:52),bp.getWidth(),20},13,grey);label(String(b,1),{bp.getX(),bp.getY()+(DELAY?44:80),bp.getWidth(),44},27,lilas);
 const R v=visorBox();A::moldura(g,v.toFloat(),10);
#if !DELAY
 prisma::ui::tecla(g,entradaReversa(),"REVERSE",val(RevOn)>.5f&&fx.reverso.clip.n()>0,13);
#endif
#if DELAY
 for(int k=0;k<2;k++)prisma::ui::tecla(g,relogio(k),k?"BPM":"MS",int(val(Sync))==k,13);
 const float left=esquerda(),right=direita(),life=lifeTime(b,int(val(Life))),reach=alcance(.92f);const bool capped=life>reach;
#else
 const float asked[]={60/b*pred[int(val(Pre))],60/b*beats[int(val(Decay))]*val(ox::Time)*.01f};
#endif
 for(int i=0;i<cells();i++){const auto r=cell(i);const int id=param(i);const bool ultimo=i==cells()-1;
  if(i){g.setColour(ink.withAlpha(.14f));g.drawVerticalLine(r.getX(),float(r.getY()+8),float(r.getBottom()-4));}
#if DELAY
  const String nome=id==Life?capped?String::fromUTF8("DECAY  (MAX)"):"DECAY":center()?"ECHO TIME":i?"RIGHT TIME":"LEFT TIME";
  const String valor=id==Life?String(life>0?std::min(life,reach):alcance(.01f*val(Mid)),2)+" s":String(1000*(i?right:left),1)+" ms";
#else
  const String nome=String(i?"DECAY":"PRE-DELAY")+((i?asked[1]>16:asked[0]>.5f)?String::fromUTF8("  (MAX)"):String());
  const String valor=i?String(rt(b,int(val(Decay)),val(ox::Time)),2)+" s":String(1000*preSec(b,int(val(Pre))),1)+" ms";
#endif
  label(nome,{r.getX()+4,r.getY()+2,r.getWidth()-8,20},12,grey,.03f);label(valor,leitura(i),cells()==3?25:31,ultimo?ink:lilas);
  const R f=ficha(i);A::chip(g,f.toFloat(),false,false);label(fmt(id,val(id)),f.reduced(34,0),16,ink);label("-",f.withWidth(34),20,lilas);label("+",f.withLeft(f.getRight()-34),20,lilas);}
#if DELAY
 {// As repeticoes no tempo: lado esquerdo para cima, direito para baixo. So leitura.
  const float x0=v.getX()+14.f,x1=v.getRight()-14.f,y=v.getBottom()-34.f,h=26,span=std::max(left,right)*8.5f;
  const float fl=feedback(left,life,val(Mid)),fr=feedback(right,life,val(Mid));const int rota=int(val(Size));
  g.setColour(ink.withAlpha(.10f));
  for(int i=1;i<=8;++i)g.drawVerticalLine(int(x0+(x1-x0)*i/8.5f),y-h,y+h);
  g.setColour(ink.withAlpha(.28f));g.drawHorizontalLine(int(y),x0,x1);
  auto pancada=[&](float t,float a,int lado){if(t>span||a<.01f)return;const float x=x0+(x1-x0)*t/span,k=h*std::sqrt(a);
   auto barra=juce::Rectangle<float>(x-2,lado<0?y-k:lado>0?y:y-k,4,lado==0?2*k:k);g.setColour((lado>0?gold:mint).withAlpha(.20f));g.fillRoundedRectangle(barra.expanded(3,2),3);g.setColour((lado>0?gold:mint).brighter(.25f).withAlpha(.35f+.65f*std::sqrt(a)));g.fillRoundedRectangle(barra,2);};
  g.setColour(ink);g.fillRoundedRectangle(x0-2,y-h,4,2*h,2);
  if(rota==2){float a=1;for(int n=1;n<=16;n++){pancada(n*left,a,0);a*=fl;}}
  else if(rota==1){float a=1,t=0;for(int n=0;n<16;n++){t+=n&1?right:left;pancada(t,a,n&1?1:-1);a*=n&1?fr:fl;}}
  else{float a=1,c=1;for(int n=1;n<=16;n++){pancada(n*left,a,-1);pancada(n*right,c,1);a*=fl;c*=fr;}}}
#else
 {// Envelope: espera do pre-delay e queda ate -60 dB, em camadas como numa cascata. So leitura.
  const float pre=preSec(b,int(val(Pre))),dec=std::max(.05f,rt(b,int(val(Decay)),val(ox::Time))),total=pre+dec*1.08f;
  const float x0=v.getX()+16.f,x1=v.getRight()-16.f,y0=v.getY()+14.f,y1=v.getY()+106.f;auto px=[&](float t){return x0+(x1-x0)*t/total;};
  g.setColour(ink.withAlpha(.08f));for(int k=0;k<5;k++)g.drawHorizontalLine(int(y0+(y1-y0)*k/4),x0,x1);
  g.setColour(gold.withAlpha(.65f));g.drawVerticalLine(int(px(pre)),y0,y1);
  g.setColour(gold);g.fillEllipse(px(pre)-3,y1-3,6,6);
  g.setColour(mint.withAlpha(.7f));g.drawVerticalLine(int(px(pre+dec)),y0,y1);
  for(int camada=5;camada>=0;camada--){const float curto=1-.12f*camada,alto=1-.10f*camada;Path env;env.startNewSubPath(px(pre),y1);
   for(int k=0;k<=80;k++){const float u=k/80.f,q=std::min(1.f,u/.025f);env.lineTo(px(pre+dec*curto*u),y1-(y1-y0)*alto*q*(1-std::pow(u,.55f)));} // cada camada acaba no proprio fim, sem degrau
   Path fill(env);fill.closeSubPath();g.setGradientFill(ColourGradient(mint.withAlpha(.16f),0,y0,mint.withAlpha(.02f),0,y1,false));g.fillPath(fill);
   g.setColour(mint.brighter(.3f).withAlpha(camada?.22f+.05f*(5-camada):1.f));g.strokePath(env,PathStrokeType(camada?1.f:2.f));}
  if(pre>0){g.setColour(gold.withAlpha(.6f));for(float y=y0;y<y1;y+=6)g.fillRect(px(pre)-.5f,y,1.f,3.f);}
 }
 for(int k=0;k<2;k++){const int id=k?Dense:Return;prisma::ui::tecla(g,chaveBox(k),k?"DENSE":"RETURN",val(id)>.5f,14);}
 if(val(Return)<=0&&val(Amount)<100&&val(Mix)>=100)label("Amount < 100: dry passes",{knob(13).getX()-4,knob(13).getBottom()-22,CW+8,18},11,gold);
#endif
 for(int k=0;k<num;k++){const int id=order[k];const auto r=knob(k);const auto c=eixo(k);
  String nome=String(keys[k]).toUpperCase(),valor=fmt(id,val(id));
#if DELAY
  if(id==Mix)nome="MIX";
  if(id==Mid&&life>0){valor=String(100*feedback(left,life,0),1)+"%";if(!center()&&left!=right)valor=String(100*feedback(left,life,0),0)+" / "+String(100*feedback(right,life,0),0)+"%";}
#else
  if(id==Low)nome="LOW";
#endif
  prisma::ui::peca(g,{r.getX(),r.getY(),r.getWidth(),20},nome,c.x,c.y,RAIO,norma(id),campoBox(k),valor,DELAY?16.f:14.f);}
#if DELAY
 prisma::ui::tecla(g,linkBox(),"LINK",val(Link)>.5f,11);
#endif
 prisma::ui::drawHint(g,hint,getLocalBounds(),mint);
}

// ---- mouse ----
void mouseDown(const MouseEvent&e)override{
 finish(true);auto q=e.getPosition();hint.clear();digita=-1;
#if !DELAY
 if(reversa&&q.y>=TOPO){mouseReverso(e);return;}
 if(!e.mods.isPopupMenu()&&!reversa&&entradaReversa().contains(q)){reversa=true;return;}
#endif
 if(e.mods.isPopupMenu()){for(int k=0;k<num;k++)if(knob(k).contains(q)){const int id=order[k];const R r=campoBox(k);prisma::ui::controlMenu(this,fx.par[id],[this,id,r]{number(id,r);});return;}
  for(int i=0;i<cells();i++)if(cell(i).contains(q)){prisma::ui::controlMenu(this,fx.par[param(i)],[this,i]{numeroTempo(i);});return;}return;}
 if(presetBox().contains(q)){presetMenu();return;}
 for(int k=0;k<2;k++)if(abBox(k).contains(q)){if(ab.onB!=(k==1))ab.toggle(fx);return;}
 for(int j=0;j<9;j++)if(choice(j).contains(q)){put(index(j),float(pick(j)));return;}
 int id=-1;
#if DELAY
 if(linkBox().contains(q)){put(Link,1-val(Link));return;}
 for(int k=0;k<2;k++)if(relogio(k).contains(q)){put(Sync,float(k));return;}
#else
 for(int k=0;k<2;k++)if(chaveBox(k).contains(q)){const int t=k?Dense:Return;put(t,1-val(t));return;}
#endif
 if(fx.tempo.load()<=0&&bpmBox().contains(q)){number(Manual,{bpmBox().getX()+6,bpmBox().getY()+(DELAY?48:84),bpmBox().getWidth()-12,36});return;}
 for(int i=0;i<cells();i++)if(cell(i).contains(q)){
  id=param(i);const R f=ficha(i);
  if(f.contains(q)){
   if(q.x<f.getX()+34||q.x>=f.getRight()-34){put(id,val(id)+(q.x>f.getCentreX()?1:-1));return;}
#if DELAY
   if(id==ox::Time||id==Amount){numeroTempo(i);return;}
#endif
   PopupMenu menu;for(int k=int(spec[id].lo);k<=spec[id].hi;k++)menu.addItem(k+1,fmt(id,float(k)),true,int(val(id))==k);
   menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withMousePosition(),[safe=Component::SafePointer<Panel>(this),id](int k){if(safe&&k)safe->put(id,float(k-1));});return;}
  if(leitura(i).contains(q)&&e.getNumberOfClicks()==1)digita=1000+i;}
 for(int k=0;k<num;k++)if(knob(k).contains(q)){id=order[k];if(campoBox(k).contains(q)&&e.getNumberOfClicks()==1)digita=k;}
 if(id<0)return;
 if(e.getNumberOfClicks()==2){
#if !DELAY
  if(id==Low)put(LowHz,spec[LowHz].def);if(id==Drive)put(Clean,spec[Clean].def);
#endif
  change(id,spec[id].def);return;}
 inicio=norma(id);drag=id;solto=false;
}
float inicio=0;bool solto=false;
void mouseDrag(const MouseEvent&e)override{
#if !DELAY
 if(alca||levar){arrastaReverso(e);return;}
#endif
 if(drag<0)return;if(!solto&&e.getDistanceFromDragStart()<3)return;
#if DELAY
 if(!solto&&drag==Mid&&val(Life)>0){put(Mid,100*feedback(esquerda(),lifeTime(bpmAtual(),int(val(Life))),0));put(Life,0);}
#endif
 solto=true;digita=-1;float n=prisma::ui::arraste(e,inicio,false,240);if(aoContrario(drag))n=1-n;
 change(drag,fx.par[drag]->convertFrom0to1(n));}
void mouseUp(const MouseEvent&)override{drag=-1;
#if !DELAY
 alca=0;levar=false;if(digita>=100&&digita<1000){number(revIds[digita-100],revCampo(digita-100));digita=-1;}
#endif
 if(digita>=1000)numeroTempo(digita-1000);else if(digita>=0)number(order[digita],campoBox(digita));digita=-1;}
void mouseWheelMove(const MouseEvent&e,const MouseWheelDetails&w)override{
 auto q=e.getPosition();int id=-1;
#if !DELAY
 if(reversa){for(int k=0;k<4;k++)if(revKnob(k).contains(q)&&w.deltaY!=0)change(revIds[k],val(revIds[k])+(w.deltaY>0?1:-1)*spec[revIds[k]].step);return;}
#endif
 for(int i=0;i<cells();i++)if(cell(i).contains(q))id=param(i);
 for(int i=0;i<num;i++)if(knob(i).contains(q))id=order[i];
 if(id>=0&&w.deltaY!=0)change(id,val(id)+(w.deltaY>0?1:-1)*spec[id].step);
}
