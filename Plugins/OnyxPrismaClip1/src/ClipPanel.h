static Rect tile(int i){return i>=6?Rect(i==7?13:180,576,161,40):Rect(13+111*(i%3),486+45*(i/3),106,39);}
static Rect card(int i){return i==Protect?Rect(163,327,178,68):Rect(i==Drive?13:180,63,161,70);}
static Rect clipBounds(){return solo?Rect(0,0,354,630):Rect(18,61,354,630);}
static float positionDb(float d){return 177+4.3f*(24-std::clamp(d,-36.f,24.f));}
int clipHit(Point<int> q)const{
 if(Rect(203,11,82,41).contains(q))return Clip;
 if(Rect(290,11,51,41).contains(q))return solo?OS:-2;
 for(int i=0;i<8;i++)if(tile(i).contains(q))return 100+i;
 for(int i:{Drive,Threshold,Protect})if(card(i).contains(q))return i;
 if(Rect(13,166,140,282).contains(q))return Threshold;
 if(Rect(174,169,165,144).contains(q))return NodeA+std::clamp(int(std::round((q.x-180)/48.f))-1,0,2);
 return -1;}
void drawClip(Graphics& g){
 Graphics::ScopedSaveState state(g);auto bounds=clipBounds();g.setOrigin(bounds.getX(),bounds.getY());
 auto block=[&](Rect r,Colour c,int rad=7){prisma::ui::boxAuto(g,r,c,float(rad),{mint,gold},panel,dark);};
 auto txt=[&](String s,Rect r,float h,Colour c,int align=Justification::centred){g.setFont(Font(h,Font::bold));g.setColour(c);g.drawText(s,r,align,false);};
 bool on=val(Clip)>.5f;int mode=int(val(Curve));float threshold=val(Threshold),th=amp(threshold);
 Knots knots(val(NodeA),val(NodeB),val(NodeC));
 block({0,0,354,630},bg,10);g.setColour(Colour(0xff435356));g.drawRoundedRectangle(1,1,352,628,10,1);
 prism(g,mint,13,12,181,solo?"PRISMA  CLIP":"SOFT CLIP");
 block({203,11,82,41},on?mint:panel);txt(on?"ON":"BYPASS",{203,11,82,41},15,on?dark:grey);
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
 for(int i=0;i<8;i++){auto r=tile(i);block(r,i==mode?mint:panel);txt(curves[i],r,16,i==mode?dark:ink);}
}
