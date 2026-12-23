// Clip sozinho (v13, referencia Prisma-Clip): horizontal, Drive e Threshold grandes ladeando a curva editavel.
// Dentro do Limit (gaveta Soft Clip) a geometria e a de antes: todo ramo novo depende de solo.
static constexpr int SW=1000,SH=520;
static Rect tile(int i){if(solo)return Rect(52+112*i,396,106,40);return i>=6?Rect(i==7?13:180,576,161,40):Rect(13+111*(i%3),486+45*(i/3),106,39);}
static Rect card(int i){if(solo)return i==Protect?Rect(586,452,170,52):Rect(i==Drive?40:710,66,250,310);return i==Protect?Rect(163,327,178,68):Rect(i==Drive?13:180,63,161,70);}
static Rect clipBounds(){return solo?Rect(0,0,SW,SH):Rect(18,61,354,630);}
static Rect clipOn(){return solo?Rect(866,11,80,36):Rect(203,11,82,41);}
static Rect clipOs(){return solo?Rect(764,452,184,52):Rect(290,11,51,41);}
// Area do grafico da curva: x da entrada 0..1 na largura, saida 0..1 na altura (base = fundo do retangulo).
static Rect curvaPlot(){return solo?Rect(330,104,252,196):Rect(180,178,144,123);}
static Rect medidorClip(){return solo?Rect(598,96,86,212):Rect(13,166,140,282);}
static float positionDb(float d){d=std::clamp(d,-36.f,24.f);return solo?100+(24-d)*200.f/60:177+4.3f*(24-d);}
static float dbAt(int y){return solo?24-(y-100)*60.f/200:24-(y-177)/4.3f;}
static float nodeAt(int y){auto c=curvaPlot();return (c.getBottom()-y)*100.f/c.getHeight();}
int clipHit(Point<int> q)const{
 if(solo){
  if(clipOn().contains(q))return Clip;
  if(clipOs().contains(q))return OS;
  for(int i=0;i<8;i++)if(tile(i).contains(q))return 100+i;
  for(int i:{Drive,Threshold,Protect})if(card(i).contains(q))return i;
  for(int i=Wet;i<=Route;i++)if(control(i).contains(q))return i;
  if(medidorClip().contains(q))return Threshold;
  const auto c=curvaPlot();if(c.expanded(10,10).contains(q))return NodeA+std::clamp(int(std::round((q.x-c.getX())*3.f/c.getWidth()))-1,0,2);
  return -1;}
 if(Rect(203,11,82,41).contains(q))return Clip;
 if(Rect(290,11,51,41).contains(q))return solo?OS:-2;
 for(int i=0;i<8;i++)if(tile(i).contains(q))return 100+i;
 for(int i:{Drive,Threshold,Protect})if(card(i).contains(q))return i;
 if(Rect(13,166,140,282).contains(q))return Threshold;
 if(Rect(174,169,165,144).contains(q))return NodeA+std::clamp(int(std::round((q.x-180)/48.f))-1,0,2);
 return -1;}
void drawClipSolo(Graphics& g){
 auto block=[&](Rect r,Colour c,int rad=7){prisma::ui::boxAuto(g,r,c,float(rad),{mint,gold},panel,dark);};
 auto txt=[&](String s,Rect r,float h,Colour c,int align=Justification::centred){g.setFont(Font(h,Font::bold));g.setColour(c);prisma::ui::texto(g,s,r,align,c);};
 bool on=val(Clip)>.5f;int mode=int(val(Curve));float threshold=val(Threshold),th=amp(threshold);
 Knots knots(val(NodeA),val(NodeB),val(NodeC));
 prism(g,mint,21,12,181,"PRISMA  CLIP");
 block(clipOn(),on?mint:panel);txt(on?"ON":"BYPASS",clipOn(),15,on?onlit:grey);
 // os dois controles grandes
 for(int id:{Drive,Threshold}){auto r=card(id);const float cx=float(r.getCentreX()),cy=212;
  txt(String(spec[id].name).toUpperCase(),{r.getX(),r.getY()+2,r.getWidth(),28},19,ink);
  prisma::ui::knob(g,cx,cy,82,62,fx.par[id]->convertTo0to1(val(id)),id==Drive?gold:mint,0,5);
  const Rect f(int(cx)-82,322,164,40);prisma::analog::chip(g,f.toFloat(),false,false);
  txt((val(id)>0?"+":String())+String(val(id),1)+" dB",f,21,id==Drive?gold:red);}
 // visor: curva editavel e, a direita, entrada e saida do clip com a linha do threshold
 const Rect v(310,66,380,310);prisma::analog::visor(g,v.toFloat(),12);prisma::analog::cantos(g,v.toFloat(),10);
 txt("CURVA",{330,70,252,26},14,grey);
 const auto c=curvaPlot();const float x0=float(c.getX()),yb=float(c.getBottom()),cw=float(c.getWidth()),chh=float(c.getHeight());
 float hardness=val(Hardness)*.01f;float h=room(th,mode);
 g.setColour(panel);for(int i=0;i<=6;i++){g.drawVerticalLine(int(x0+cw*i/6),float(c.getY()),yb);g.drawHorizontalLine(int(yb-chh*i/6),x0,x0+cw);}
 g.setColour(grey.withAlpha(.55f));g.drawVerticalLine(int(x0+cw/2),float(c.getY()),yb);g.drawHorizontalLine(int(yb-chh/2),x0,x0+cw);
 Path curve;for(int i=0;i<=144;i++){float u=i/144.f,z=h>1.e-6f?(shape(th+u*1.25f*h,th,mode,knots)-th)/h:0;
  const float px=x0+cw*u,py=yb-chh*z*(1-hardness);if(i==0)curve.startNewSubPath(px,yb);else curve.lineTo(px,py);}
 g.setColour(mint.withAlpha(.25f));g.strokePath(curve,PathStrokeType(7.f));g.setColour(mint);g.strokePath(curve,PathStrokeType(2.6f));
 for(int i=1;i<=3;i++){float z=h>1.e-6f?(shape(th+i*1.25f*h/3,th,mode,knots)-th)/h:0;
  g.setColour(mode==6?gold:ink);g.fillEllipse(x0+cw*i/3-6,yb-chh*z*(1-hardness)-6,12,12);}
 txt("REDUCTION",{330,312,124,18},12,grey);txt("CEILING",{458,312,124,18},12,grey);
 txt(String(-db(1-meter.clip.load()),1)+" dB",{330,330,124,30},18,gold);txt(on?String(db(th+h*(1-hardness)*(mode==6?knots.y[3]:1)),1)+" dB":String("--"),{458,330,124,30},18,ink);
 const auto m=medidorClip();txt("IN",{m.getX(),72,43,22},12,gold);txt("CLIP",{m.getX()+43,72,43,22},12,mint);
 g.setColour(panel);g.drawHorizontalLine(int(positionDb(0)),float(m.getX()+4),float(m.getRight()-4));
 for(int i=0;i<2;i++){float d=db(i?meter.bent.load():meter.driven.load());const auto col=i?mint:gold;
  const juce::Rectangle<float> barra(float(m.getX()+10+43*i),positionDb(24),24.f,positionDb(-36)-positionDb(24));
  prisma::analog::leds(g,barra,(std::clamp(d,-36.f,24.f)+36)/60.f,col);
  txt((d>0?"+":String())+number(d),{m.getX()+43*i,312,43,22},13,col);}
 const int y=int(positionDb(threshold));g.setColour(red);g.fillRect(m.getX()+4,y-1,m.getWidth()-8,2);block({m.getRight()-14,y-5,12,10},red,3);
 // bandeja de baixo: modos da curva, Mix, Hardness, Canais, Protect e oversampling
 for(int i=0;i<8;i++){auto r=tile(i);block(r,i==mode?mint:panel);txt(curves[i],r,15,i==mode?onlit:ink);}
 {auto r=card(Protect);block(r,panel);txt("PROTECT",r.withHeight(24),12,grey);txt(String(int(val(Protect)))+"%",r.withTrimmedTop(16).withHeight(22),17,mint);
  prisma::analog::slider(g,{float(r.getX()+12),float(r.getBottom()-14),float(r.getWidth()-24),10.f},fx.par[Protect]->convertTo0to1(val(Protect)));}
 block(clipOs(),panel);txt("OVERSAMPLING   "+String(1<<int(val(OS)))+"x",clipOs(),14,ink);
}
void drawClip(Graphics& g){
 if(solo){drawClipSolo(g);return;}
 Graphics::ScopedSaveState state(g);auto bounds=clipBounds();g.setOrigin(bounds.getX(),bounds.getY());
 auto block=[&](Rect r,Colour c,int rad=7){prisma::ui::boxAuto(g,r,c,float(rad),{mint,gold},panel,dark);};
 auto txt=[&](String s,Rect r,float h,Colour c,int align=Justification::centred){g.setFont(Font(h,Font::bold));g.setColour(c);prisma::ui::texto(g,s,r,align,c);};
 bool on=val(Clip)>.5f;int mode=int(val(Curve));float threshold=val(Threshold),th=amp(threshold);
 Knots knots(val(NodeA),val(NodeB),val(NodeC));
 block({0,0,354,630},bg,10);g.setColour(prisma::tema::neutro(0xff435356));g.drawRoundedRectangle(1,1,352,628,10,1);
 prism(g,mint,13,12,181,solo?"PRISMA  CLIP":"SOFT CLIP");
 block({203,11,82,41},on?mint:panel);txt(on?"ON":"BYPASS",{203,11,82,41},15,on?onlit:grey);
 block({290,11,51,41},panel);txt(solo?String(1<<int(val(OS)))+"x":"X",{290,11,51,41},16,ink);
 block({13,144,140,331},dark);
 txt("IN",{51,146,45,25},13,gold);txt("CLIP",{97,146,55,25},13,mint);
 for(int i=-36;i<=24;i+=6){int y=int(positionDb(i));g.setColour(i==0?grey:panel);g.drawHorizontalLine(y,47,146);
 txt((i>0?"+":String())+String(i),{14,y-7,29,14},12,i==0?ink:grey,Justification::centredRight);}
 for(int i=0;i<2;i++){float v=db(i?meter.bent.load():meter.driven.load());float top=positionDb(v);int x=58+51*i;
 auto col=i?mint:gold;g.setGradientFill(ColourGradient(col,0,top,col.withAlpha(.12f),0,448,false));
 g.fillRect(float(x),top,29.f,435-top);g.setColour(col);g.fillRect(float(x),top,29.f,2.f);
 txt((v>0?"+":String())+number(v),{x-11,444,51,27},14,col);}
 int y=int(positionDb(threshold));g.setColour(red);g.fillRect(46,y-1,101,2);block({135,y-5,14,10},red,3);
 for(int id:{Drive,Threshold,Protect}){
 auto r=card(id);block(r,panel);auto c=id==Drive?gold:id==Protect?mint:red;
 txt(String(spec[id].name).toUpperCase(),r.withHeight(24),13,grey);
 txt(id==Protect?String(int(val(id)))+"%":(val(id)>0?"+":String())+String(val(id),1)+" dB",r.withTrimmedTop(18).withHeight(39),24,c);
 g.setColour(dark);g.fillRect(r.getX()+12,r.getBottom()-10,r.getWidth()-24,3);g.setColour(c);g.fillRect(float(r.getX()+12),float(r.getBottom()-10),(r.getWidth()-24)*fx.par[id]->convertTo0to1(val(id)),3.f);}
 block({163,144,178,173},dark);
 txt("CURVA",{165,145,174,25},14,grey);
 float hardness=val(Hardness)*.01f;float h=room(th,mode);g.setColour(panel);for(int i=0;i<=3;i++){g.drawVerticalLine(180+48*i,178,302);g.drawHorizontalLine(178+i*41,180,324);}
 Path curve;for(int i=0;i<=144;i++){float u=i/144.f,z=h>1.e-6f?(shape(th+u*1.25f*h,th,mode,knots)-th)/h:0;
 if(i==0)curve.startNewSubPath(180,301);else curve.lineTo(180+i,301-123*z*(1-hardness));}
 g.setColour(mint);g.strokePath(curve,PathStrokeType(2.4f));
 for(int i=1;i<=3;i++){float z=h>1.e-6f?(shape(th+i*1.25f*h/3,th,mode,knots)-th)/h:0;
 g.setColour(mode==6?gold:ink);g.fillEllipse(float(175+48*i),296-123*z*(1-hardness),10,10);}
 block({163,404,178,71},panel);txt("REDUCTION",{165,412,88,18},12,grey);txt("CEILING",{255,412,84,18},12,grey);
 txt(String(-db(1-meter.clip.load()),1)+" dB",{164,431,88,33},17,gold);txt(on?String(db(th+h*(1-hardness)*(mode==6?knots.y[3]:1)),1)+" dB":String("--"),{252,431,87,33},17,ink);
 for(int i=0;i<8;i++){auto r=tile(i);block(r,i==mode?mint:panel);txt(curves[i],r,16,i==mode?onlit:ink);}
}
