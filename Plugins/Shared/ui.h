// SPDX-License-Identifier: GPL-3.0-only
// Sistema visual comum dos Prisma: cores, superficies, botoes, knobs e medidores.
// So desenho: nada aqui le ou grava parametro, e nada roda na thread de audio.
// A geometria (onde se clica) continua em cada painel; estas funcoes so pintam dentro do retangulo dado.
#pragma once
namespace prisma::ui {
using juce::Colour;using juce::Graphics;using juce::Path;using juce::ColourGradient;
// Paleta base, igual nos oito; o acento de cada plugin vem do painel.
inline const Colour ink{0xfff2f5fb},dim{0xffa3b0c4},muted{0xff6c7a90},line{0xff2a3446},
 base{0xff0a0e16},deep{0xff0e131d},surface{0xff182131},raised{0xff1f2a3d},edge{0xff313e55};

// Fundo do painel: vinheta suave e faixa fina do acento no topo.
inline void backdrop(Graphics& g,Colour accent,float w,float h){
 g.setGradientFill(ColourGradient(Colour(0xff161c2a),w*.18f,0,Colour(0xff080b12),w*.75f,h,false));g.fillAll();
 g.setGradientFill(ColourGradient(accent.withAlpha(.07f),w*.5f,-h*.2f,accent.withAlpha(0.f),w*.5f,h*.55f,true));g.fillRect(0.f,0.f,w,h);
 g.setGradientFill(ColourGradient(accent,0,0,accent.withAlpha(0.f),w*.85f,0,false));g.fillRect(0.f,0.f,w,2.f);
}
// Superficie: gradiente vertical discreto, borda de 1 px e luz no alto. tone: 0 fundo, 1 normal, 2 elevada.
inline void card(Graphics& g,juce::Rectangle<float> r,float rad=8,int tone=1,Colour tint=Colour()){
 Colour top=tone==0?deep:tone==1?surface:raised;if(!tint.isTransparent())top=top.interpolatedWith(tint,.22f);
 const Colour bottom=top.darker(tone==0?.08f:.22f);
 g.setColour(juce::Colours::black.withAlpha(.28f));g.fillRoundedRectangle(r.translated(0,1.5f),rad);
 g.setGradientFill(ColourGradient(top,0,r.getY(),bottom,0,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
 g.setColour(edge.withAlpha(tone==0?.45f:.7f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);
 g.setColour(juce::Colours::white.withAlpha(tone==0?.025f:.05f));g.drawLine(r.getX()+rad,r.getY()+1.2f,r.getRight()-rad,r.getY()+1.2f,1.f);
}
inline void card(Graphics& g,juce::Rectangle<int> r,float rad=8,int tone=1,Colour tint=Colour()){card(g,r.toFloat(),rad,tone,tint);}
// Superficie de cor (o painel pede uma cor exata): mesma luz e borda, sem trocar o tom pedido.
inline void tinted(Graphics& g,juce::Rectangle<float> r,Colour c,float rad=8){
 if(c.getAlpha()==0)return;
 g.setGradientFill(ColourGradient(c.brighter(.06f),0,r.getY(),c.darker(.14f),0,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
 if(r.getHeight()>6&&r.getWidth()>6){g.setColour(juce::Colours::white.withAlpha(.045f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);}
}
// Botao. lit: aceso no acento, texto escuro, brilho em volta.
inline void button(Graphics& g,juce::Rectangle<float> r,Colour accent,bool lit,float rad=7){
 if(lit){
  for(int k=3;k>0;k--){g.setColour(accent.withAlpha(.05f*k));g.fillRoundedRectangle(r.expanded(k*1.4f),rad+k);}
  g.setGradientFill(ColourGradient(accent.brighter(.18f),0,r.getY(),accent.darker(.1f),0,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
  g.setColour(juce::Colours::white.withAlpha(.22f));g.drawLine(r.getX()+rad,r.getY()+1.2f,r.getRight()-rad,r.getY()+1.2f,1.f);
 }else{
  g.setGradientFill(ColourGradient(raised,0,r.getY(),surface,0,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
  g.setColour(edge);g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);
  g.setColour(juce::Colours::white.withAlpha(.05f));g.drawLine(r.getX()+rad,r.getY()+1.2f,r.getRight()-rad,r.getY()+1.2f,1.f);
 }
}
// Para paineis que pintam tudo com uma so funcao de caixa: decide o estilo pela cor pedida.
// Cor de acento = botao aceso; cor de painel = superficie; cor escura = poco; cor translucida ou caixa
// pequena (segmento de medidor) = preenchimento simples, como antes.
inline void boxAuto(Graphics& g,juce::Rectangle<int> r,Colour c,float rad,std::initializer_list<Colour> lit,Colour panelC,Colour darkC){
 const auto f=r.toFloat();
 if(!c.isOpaque()||r.getWidth()<14||r.getHeight()<14){g.setColour(c);g.fillRoundedRectangle(f,rad);return;}
 for(auto a:lit)if(c==a){button(g,f,c,true,rad);return;}
 if(c==panelC){card(g,f,rad,1);return;}
 if(c==darkC){card(g,f,rad,0);return;}
 tinted(g,f,c,rad);
}
inline Colour onLit(Colour accent){return accent.getPerceivedBrightness()>.55f?Colour(0xff0b0f17):ink;}
// Knob: sulco, arco do valor com brilho, corpo usinado e ponteiro. a em 0..1; origin: de onde o arco parte (0 normal, .5 bipolar).
inline void knob(Graphics& g,float x,float y,float track,float body,float a,Colour accent,float origin=0,float width=4){
 using juce::PathStrokeType;constexpr float from=-2.42f,span=4.84f;a=juce::jlimit(0.f,1.f,a);
 auto arc=[&](float r,float a0,float a1,Colour c,float w){if(std::abs(a1-a0)<1e-4f)return;Path t;t.addCentredArc(x,y,r,r,0,from+span*std::min(a0,a1),from+span*std::max(a0,a1),true);g.setColour(c);g.strokePath(t,PathStrokeType(w,PathStrokeType::curved,PathStrokeType::rounded));};
 arc(track,0,1,Colour(0xff0b1019),width+3);arc(track,0,1,Colour(0xff2b3649),width);
 arc(track,origin,a,accent.withAlpha(.22f),width+5);arc(track,origin,a,accent,width);
 // corpo: sombra, aro e face com luz de cima
 g.setColour(juce::Colours::black.withAlpha(.45f));g.fillEllipse(x-body,y-body+2.5f,2*body,2*body);
 g.setGradientFill(ColourGradient(Colour(0xff3a465c),x,y-body,Colour(0xff121824),x,y+body,false));g.fillEllipse(x-body,y-body,2*body,2*body);
 const float face=body*.84f;
 g.setGradientFill(ColourGradient(Colour(0xff2c374b),x-face*.5f,y-face*.7f,Colour(0xff161d2a),x+face*.4f,y+face,true));g.fillEllipse(x-face,y-face,2*face,2*face);
 g.setColour(juce::Colours::white.withAlpha(.07f));g.drawEllipse(x-face,y-face,2*face,2*face,1.f);
 const float ang=from+span*a,s=std::sin(ang),c=-std::cos(ang);
 g.setColour(accent.withAlpha(.35f));g.drawLine(x+face*.28f*s,y+face*.28f*c,x+face*.92f*s,y+face*.92f*c,width+1.5f);
 g.setColour(accent.brighter(.25f));g.drawLine(x+face*.3f*s,y+face*.3f*c,x+face*.9f*s,y+face*.9f*c,std::max(2.f,width*.7f));
}
// Medidor vertical em segmentos finos com gradiente do acento ao quente no topo. level em 0..1.
inline void meter(Graphics& g,juce::Rectangle<float> r,float level,Colour low,Colour high,float hold=-1){
 level=juce::jlimit(0.f,1.f,level);
 g.setColour(Colour(0xff0b1019));g.fillRoundedRectangle(r,2.5f);
 auto fill=r.withTop(r.getBottom()-r.getHeight()*level);
 g.setGradientFill(ColourGradient(high,0,r.getY(),low,0,r.getBottom(),false));g.fillRoundedRectangle(fill,2.5f);
 for(float yy=r.getY()+4;yy<r.getBottom();yy+=4){g.setColour(Colour(0xff0b1019).withAlpha(.55f));g.drawHorizontalLine(int(yy),r.getX(),r.getRight());}
 if(hold>=0){float hy=r.getBottom()-r.getHeight()*juce::jlimit(0.f,1.f,hold);g.setColour(ink.withAlpha(.85f));g.fillRect(r.getX(),hy-1,r.getWidth(),2.f);}
}
}
