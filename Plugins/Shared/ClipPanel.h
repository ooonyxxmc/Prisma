// Painel do Soft Clip, incluido dentro do Board. Um arquivo so para os dois plugins: sozinho no Prisma Clip (solo) e na gaveta do
// Prisma Limit, com os mesmos controles e a mesma linguagem. A geometria muda; o desenho e os cliques sao os mesmos.
static constexpr int SW=1000,SH=520,GH=582;
static Rect tile(int i){return solo?Rect(24+119*i+(i>3?2:0),394,113,42):Rect(13+83*(i%4),430+43*(i/4),79,38);}
static Rect card(int i){
 if(solo)return i==Protect?Rect(600,448,184,56):Rect(i==Drive?24:696,66,280,318);
 return i==Protect?Rect(13,522,328,48):Rect(i==Drive?13:180,60,161,156);}
static Rect clipBounds(){return solo?Rect(0,0,SW,SH):Rect(18,61,354,GH);}
static Rect clipOn(){return solo?Rect(898,11,80,36):Rect(203,11,82,38);}
static Rect clipOs(){return solo?Rect(792,448,184,56):Rect(290,11,51,38);}
static Rect visorClip(){return solo?Rect(324,72,352,306):Rect(18,228,318,190);}
// Area do grafico da curva: x da entrada 0..1 na largura, saida 0..1 na altura (base = fundo do retangulo).
static Rect curvaPlot(){return solo?Rect(342,104,212,196):Rect(150,254,174,112);}
static Rect medidorClip(){return solo?Rect(572,96,92,212):Rect(32,248,100,126);}
static Rect campoClip(int id){const auto r=card(id);return solo?Rect(r.getX()+48,340,184,40):Rect(r.getX()+16,188,129,28);}
static float positionDb(float d){d=std::clamp(d,-36.f,24.f);const auto m=medidorClip();const float a=float(m.getY()+4),h=float(m.getHeight()-12);return a+(24-d)*h/60;}
static float dbAt(int y){const auto m=medidorClip();return 24-(y-m.getY()-4)*60.f/(m.getHeight()-12);}
static float nodeAt(int y){auto c=curvaPlot();return (c.getBottom()-y)*100.f/c.getHeight();}
int clipHit(Point<int> q)const{
 if(clipOn().contains(q))return Clip;
 if(clipOs().contains(q))return solo?OS:-2;
 for(int i=0;i<8;i++)if(tile(i).contains(q))return 100+i;
 for(int i:{Drive,Threshold,Protect})if(card(i).contains(q))return i;
 if(solo)for(int i=Wet;i<=Route;i++)if(control(i).contains(q))return i;
 if(medidorClip().contains(q))return Threshold;
 const auto c=curvaPlot();if(c.expanded(10,10).contains(q))return NodeA+std::clamp(int(std::round((q.x-c.getX())*3.f/c.getWidth()))-1,0,2);
 return -1;}
// Barra horizontal: nome e numero em cima, canal embaixo. O curso do arraste e a largura do canal, entao a capa anda junto com o mouse.
static Rect canal(Rect r){return {r.getX()+12,r.getBottom()-19,r.getWidth()-24,12};}
void barra(Graphics& g,Rect r,const String& nome,const String& valor,float norm){
 prisma::analog::chip(g,r.toFloat(),false,false);
 prisma::ui::rotulo(g,nome,r.reduced(12,0).withHeight(r.getHeight()-20),13,grey,.03f,Justification::centredLeft);
 prisma::ui::rotulo(g,valor,r.reduced(12,0).withHeight(r.getHeight()-20),16,mint.brighter(.45f),0,Justification::centredRight);
 prisma::analog::slider(g,canal(r).toFloat(),norm);}
void drawClip(Graphics& g){
 Graphics::ScopedSaveState state(g);auto bounds=clipBounds();g.setOrigin(bounds.getX(),bounds.getY());
 auto txt=[&](const String& s,Rect r,float h,Colour c,float espaco=0){prisma::ui::rotulo(g,s,r,h,c,espaco);};
 const bool on=val(Clip)>.5f;const int mode=int(val(Curve));const float threshold=val(Threshold),th=amp(threshold);
 Knots knots(val(NodeA),val(NodeB),val(NodeC));
 if(solo)prism(g,mint,21,12,181,"PRISMA  CLIP");
 else{prisma::analog::rebaixo(g,Rect(0,0,354,GH).toFloat(),10);prisma::analog::bandeja(g,Rect(4,4,346,GH-8).toFloat(),8,true);txt("SOFT CLIP",{16,11,180,38},19,ink,.05f);}
 prisma::ui::tecla(g,clipOn(),on?"ON":"BYPASS",on,14);
 if(!solo)prisma::ui::tecla(g,clipOs(),"X",false,15);
 for(int id:{Drive,Threshold}){const auto r=card(id);const float R=solo?104.f:50.f;
  prisma::ui::peca(g,{r.getX(),r.getY(),r.getWidth(),solo?30:22},String(spec[id].name).toUpperCase(),float(r.getCentreX()),solo?218.f:134.f,R,fx.par[id]->convertTo0to1(val(id)),campoClip(id),(val(id)>0?"+":String())+String(val(id),1)+" dB",solo?20.f:15.f);}
 // visor: curva editavel e, ao lado, entrada e saida do clip com a linha do threshold
 const Rect v=visorClip();prisma::analog::moldura(g,v.toFloat(),10);
 const auto c=curvaPlot();const float x0=float(c.getX()),yb=float(c.getBottom()),cw=float(c.getWidth()),chh=float(c.getHeight());
 txt("CURVE",{c.getX(),v.getY()+3,c.getWidth(),solo?24:20},13,grey);
 const bool nova=val(Voicing)>.5f;const float hardness=nova?0.f:val(Hardness)*.01f,ini=nova?th*comeco(mode,val(Hardness)*.01f):th,h=nova?th-ini:room(th,mode);
 g.setColour(prisma::tema::texto.withAlpha(.10f));for(int i=0;i<=6;i++){g.drawVerticalLine(int(x0+cw*i/6),float(c.getY()),yb);g.drawHorizontalLine(int(yb-chh*i/6),x0,x0+cw);}
 // Referencia linear antes da dobra. A escala horizontal vai ate 1,25.
 g.setColour(ink.withAlpha(.34f));
 for(int i=0;i<16;++i){const float t=i/16.f;g.drawLine(x0+.8f*cw*t,yb-chh*t,x0+.8f*cw*(t+.03f),yb-chh*(t+.03f),1.f);}
 Path curve;for(int i=0;i<=144;i++){const float u=i/144.f,z=h>1.e-6f?(dobra(ini+u*1.25f*h,ini,h,mode,knots)-ini)/h:0,px=x0+cw*u,py=yb-chh*z*(1-hardness);if(i==0)curve.startNewSubPath(px,yb);else curve.lineTo(px,py);}
 Path chao(curve);chao.lineTo(x0+cw,yb);chao.closeSubPath();g.setGradientFill(ColourGradient(mint.withAlpha(.30f),0,yb-chh,mint.withAlpha(.03f),0,yb,false));g.fillPath(chao);
 g.setColour(mint.withAlpha(.25f));g.strokePath(curve,PathStrokeType(solo?7.f:5.f));g.setColour(mint.brighter(.3f));g.strokePath(curve,PathStrokeType(solo?2.6f:2.f));
 for(int i=1;i<=3;i++){const float z=h>1.e-6f?(dobra(ini+i*1.25f*h/3,ini,h,mode,knots)-ini)/h:0,d=solo?12.f:10.f;const float px=x0+cw*i/3,py=yb-chh*z*(1-hardness);
  g.setColour(Colour(0xff100b18));g.fillEllipse(px-d*.5f-1,py-d*.5f-1,d+2,d+2);
  g.setColour(mode==6?gold:ink);g.fillEllipse(px-d/2,py-d/2,d,d);
  if(mode==6)g.drawEllipse(px-d*.5f-3,py-d*.5f-3,d+6,d+6,1.f);}
 const int ry=c.getBottom()+(solo?14:4),meio=c.getWidth()/2;
 txt("REDUCTION",{c.getX(),ry,meio,16},11,grey);txt("CEILING",{c.getX()+meio,ry,meio,16},11,grey);
 txt(String(std::max(0.f,float(-db(1-meter.clip.load()))),1)+" dB",{c.getX(),ry+16,meio,solo?30:24},solo?19:15,mint.brighter(.45f));
 txt(on?String(db(ini+h*(1-hardness)*(mode==6?knots.y[3]:1)),1)+" dB":String("--"),{c.getX()+meio,ry+16,meio,solo?30:24},solo?19:15,ink);
 const auto m=medidorClip();const int hw=m.getWidth()/2;
 txt("IN",{m.getX(),v.getY()+3,hw,solo?22:18},12,grey);txt("CLIP",{m.getX()+hw,v.getY()+3,hw,solo?22:18},12,grey);
 for(int i=0;i<2;i++){const float d=db(i?meter.bent.load():meter.driven.load());
  const juce::Rectangle<float> b(float(m.getX()+hw*i+hw/2-12),positionDb(24),24.f,positionDb(-36)-positionDb(24));
  prisma::analog::leds(g,b,(std::clamp(d,-36.f,24.f)+36)/60.f,mint);
  txt((d>0?"+":String())+number(d),{m.getX()+hw*i,m.getBottom()+(solo?8:2),hw,22},solo?14:13,ink);}
 const int y=int(positionDb(threshold));g.setColour(red);g.fillRect(m.getX(),y-1,m.getWidth(),2);g.fillRoundedRectangle(float(m.getRight()-8),float(y-5),12,10,3);
 // modos da curva, Protect e, no Clip, Mix, Hardness, Canais e oversampling (no Limit eles ja estao na bandeja de baixo)
 for(int i=0;i<8;i++)prisma::ui::tecla(g,tile(i),curves[i],i==mode,solo?15:14);
 barra(g,card(Protect),"PROTECT",String(int(val(Protect)))+"%",fx.par[Protect]->convertTo0to1(val(Protect)));
 if(!solo)return;
 for(int i:{Wet,Hardness})barra(g,control(i),i==Wet?"MIX":"HARDNESS",String(int(val(i)))+"%",fx.par[i]->convertTo0to1(val(i)));
 prisma::ui::tecla(g,control(Route),"CHANNELS   "+String(routing[int(val(Route))]),false,14);
 prisma::ui::tecla(g,clipOs(),"OVERSAMPLING   "+String(1<<int(val(OS)))+"x",false,14);
}
