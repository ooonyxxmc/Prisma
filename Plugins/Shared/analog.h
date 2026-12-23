// SPDX-License-Identifier: GPL-3.0-only
// Familia visual Prisma Analog (v13): aluminio torneado, bandeja violeta escovada, parafusos discretos, LEDs em
// segmentos. Luz fixa do alto a esquerda. Componentes vivos desenhados por codigo (nenhuma imagem colada); a geometria
// de clique continua em cada painel. A base do knob vem do JUCE/PrismaKnob.h do pacote v13, adaptada a
// infraestrutura comum: escala, sombra, aro recortado e face escovada ficam numa imagem em cache por raio e escala
// fisica (a pintura e o que limita o ritmo, ver ritmo.h); so o ponteiro e desenhado a cada quadro.
#pragma once
// Incluido pelo ui.h (depois de economico()); quem inclui so este arquivo recebe o ui.h inteiro.
#include "ui.h"
#include <map>
#include <cstdint>
namespace prisma::analog {
using juce::Colour;using juce::Graphics;using juce::Path;using juce::ColourGradient;
namespace cor {
inline const Colour led{0xffdf91ff},ink{0xffece6dc},tinta{0xffb9adc9},bandeja{0xff3b2150},bandejaFundo{0xff1c0f2a},
 lavanda{0xffc7a6ff},coral{0xffff6b7d},ouro{0xffffc83a},gr{0xffff9a2e},fundo{0xff0e0b14};
}
inline void parafuso(Graphics& g,float x,float y,float r=5.5f){
 g.setColour(juce::Colours::black.withAlpha(.55f));g.fillEllipse(x-r,y-r+1,2*r,2*r);
 g.setGradientFill(ColourGradient(Colour(0xff9a929e),x-r,y-r,Colour(0xff2a2530),x+r,y+r,false));g.fillEllipse(x-r,y-r,2*r,2*r);
 g.setColour(Colour(0xff15121a));g.drawLine(x-r*.6f,y+r*.6f,x+r*.6f,y-r*.6f,1.3f);
 g.setColour(juce::Colours::black.withAlpha(.6f));g.drawEllipse(x-r,y-r,2*r,2*r,.8f);
}
// Bandeja violeta escovada com chanfro e quatro parafusos.
inline void bandeja(Graphics& g,juce::Rectangle<float> r,float rad=14,bool parafusos=true){
 auditoria::superficie(g,r);
 g.setColour(juce::Colours::black.withAlpha(.5f));g.fillRoundedRectangle(r.translated(0,3),rad);
 g.setGradientFill(ColourGradient(cor::bandeja.brighter(.12f),r.getX(),r.getY(),cor::bandejaFundo,r.getX()+r.getWidth()*.3f,r.getBottom(),false));
 g.fillRoundedRectangle(r,rad);
 if(!ui::economico()){Graphics::ScopedSaveState s(g);g.reduceClipRegion(r.toNearestInt());uint32_t q=7;
  for(float y=r.getY()+1;y<r.getBottom();y+=1.5f){q=q*1664525u+1013904223u;g.setColour(((q>>16)&1?juce::Colours::white:juce::Colours::black).withAlpha(.018f+.02f*((q>>8)&3)/3.f));g.drawHorizontalLine(int(y),r.getX(),r.getRight());}}
 g.setColour(cor::lavanda.withAlpha(.35f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.2f);
 g.setColour(juce::Colours::white.withAlpha(.09f));g.drawLine(r.getX()+rad,r.getY()+1.5f,r.getRight()-rad,r.getY()+1.5f,1.f);
 if(parafusos)for(auto p:{juce::Point<float>(r.getX()+16,r.getY()+16),{r.getRight()-16,r.getY()+16},{r.getX()+16,r.getBottom()-16},{r.getRight()-16,r.getBottom()-16}})parafuso(g,p.x,p.y);
}
// Visor de vidro fume onde corre o historico.
inline void visor(Graphics& g,juce::Rectangle<float> r,float rad=8){
 auditoria::superficie(g,r);
 g.setGradientFill(ColourGradient(Colour(0xff1d1430),r.getX(),r.getY(),Colour(0xff0b0812),r.getX(),r.getBottom(),false));g.fillRoundedRectangle(r,rad);
 g.setColour(Colour(0xff2c2140));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);
}
// Cantos do visor de leitura (marcas em L, como a moldura de um mostrador). So desenho.
inline void cantos(Graphics& g,juce::Rectangle<float> r,float t=12){
 r=r.reduced(10);g.setColour(cor::led.withAlpha(.55f));
 for(int k=0;k<4;k++){const float x=k&1?r.getRight():r.getX(),y=k&2?r.getBottom():r.getY(),sx=k&1?-1.f:1.f,sy=k&2?-1.f:1.f;
  g.drawLine(x,y,x+sx*t,y,1.6f);g.drawLine(x,y,x,y+sy*t,1.6f);}
}
// Bobina de fita: flange de aluminio torneado com tres janelas (a fita marrom aparece por elas), cubo e parafusos.
// ang gira as janelas (fixo por painel; nada anima). So desenho.
inline void bobina(Graphics& g,float cx,float cy,float r,float ang=0){
 const juce::Rectangle<float> f(cx-r,cy-r,2*r,2*r);
 g.setColour(juce::Colours::black.withAlpha(.5f));g.fillEllipse(f.translated(2,4));
 g.setColour(Colour(0xff3b2a20));g.fillEllipse(f.reduced(r*.06f)); // fita enrolada
 Path disco;disco.addEllipse(f);
 for(int k=0;k<3;k++){const float a=ang+k*2.0943951f;Path j;j.addPieSegment(f.reduced(r*.22f),a-.62f,a+.62f,.42f);disco.setUsingNonZeroWinding(false);disco.addPath(j);}
 g.setGradientFill(ColourGradient(Colour(0xffe8e6ea),cx-r,cy-r,Colour(0xff6c6873),cx+r,cy+r,false));g.fillPath(disco);
 g.setColour(juce::Colours::white.withAlpha(.08f));for(float rr=r*.3f;rr<r;rr+=3.f)g.drawEllipse(cx-rr,cy-rr,2*rr,2*rr,.7f); // torneado
 g.setColour(Colour(0xff2a2430));g.drawEllipse(f.reduced(.5f),1.2f);
 g.setGradientFill(ColourGradient(Colour(0xfff2f0f4),cx,cy-r*.2f,Colour(0xff5d5964),cx,cy+r*.2f,false));g.fillEllipse(cx-r*.2f,cy-r*.2f,r*.4f,r*.4f);
 g.setColour(Colour(0xff1c1820));g.fillEllipse(cx-r*.07f,cy-r*.07f,r*.14f,r*.14f);
 for(int k=0;k<3;k++){const float a=ang+1.0471976f+k*2.0943951f;parafuso(g,cx+std::cos(a)*r*.13f,cy+std::sin(a)*r*.13f,std::max(1.5f,r*.025f));}
}
namespace detalhe {
inline juce::Image corpo(float r,float escala){
 static std::map<std::pair<int,int>,juce::Image> cache;const auto chave=std::make_pair(int(r*4),int(escala*100));
 if(auto i=cache.find(chave);i!=cache.end())return i->second;
 const int lado=int(std::ceil(2.2f*r*escala))+4;juce::Image im(juce::Image::ARGB,lado,lado,true);Graphics g(im);
 g.addTransform(juce::AffineTransform::scale(escala));const juce::Point<float> c(lado*.5f/escala,lado*.5f/escala);
 using juce::MathConstants;constexpr float start=-2.35619449f,end=2.35619449f;
 auto at=[&](float a,float k){return c.getPointOnCircumference(k*r,a);};
 auto linha=[&](float a,float k,float l,float w){g.drawLine(juce::Line<float>(at(a,k),at(a,l)),w);};
 auto disco=[&](float f){return juce::Rectangle<float>(r*f*2,r*f*2).withCentre(c);};
 const int n=r<33?10:30;g.setColour(cor::ink.withAlpha(.85f));
 for(int i=0;i<=n;i++)linha(start+(end-start)*i/n,i%5?.90f:.84f,1.f,std::max(.8f,r*.02f));
 g.setColour(Colour(0x77000000));g.fillEllipse(disco(.806f).translated(0,r*.055f));
 Path grip;for(int i=0;i<144;i++){const float a=i*MathConstants<float>::twoPi/144;auto p=at(a,.761f+.033f*std::cos(12*a));if(!i)grip.startNewSubPath(p);else grip.lineTo(p);}grip.closeSubPath();
 auto tl=at(-.75f,.8f),br=at(2.39f,.8f);ColourGradient aro(Colour(0xff6d646c),tl,Colour(0xff08070b),br,false);aro.addColour(.49,Colour(0xff141118));
 g.setGradientFill(aro);g.fillPath(grip);g.setColour(juce::Colours::black);g.strokePath(grip,juce::PathStrokeType(1.f));
 ColourGradient aco(Colour(0xfffcf7ed),tl,Colour(0xff817980),br,false);aco.addColour(.38,Colour(0xff908b8a));aco.addColour(.7,Colour(0xffdfdbd3));
 g.setGradientFill(aco);g.fillEllipse(disco(.63f));
 if(r>22){for(int i=0;i<180;i++){const float a=i*MathConstants<float>::twoPi/180,t=std::cos(4*a+.9f);
   g.setColour((t>0?juce::Colours::white:juce::Colours::black).withAlpha(.19f*std::abs(t)));linha(a,.03f,.61f,r*.023f);}
  g.setColour(Colour(0x20000000));for(float i=2;i<r*.62f;i+=2)g.drawEllipse(disco(i/r),.5f);}
 cache[chave]=im;return im;}
}
// Knob de aluminio: escala gravada, aro recortado escuro, face escovada e ponteiro violeta. a em 0..1.
inline void knob(Graphics& g,float x,float y,float r,float a,bool ativo=true,bool foco=false){
 auditoria::controle(g,{x-r,y-r,2*r,2*r},true);
 const float escala=std::max(1.f,g.getInternalContext().getPhysicalPixelScaleFactor());
 const auto im=detalhe::corpo(r,escala);const float lado=im.getWidth()/escala;
 g.drawImage(im,{x-lado*.5f,y-lado*.5f,lado,lado});
 constexpr float start=-2.35619449f,end=2.35619449f;const float ang=start+(end-start)*juce::jlimit(0.f,1.f,a);
 const juce::Point<float> c(x,y);auto at=[&](float k){return c.getPointOnCircumference(k*r,ang);};
 g.setColour(Colour(0xff190f20));g.drawLine({at(.30f),at(.77f)},std::max(3.f,r*.124f));
 g.setColour(ativo?cor::led:juce::Colours::grey);g.drawLine({at(.36f),at(.75f)},std::max(1.6f,r*.066f));
 if(foco){g.setColour(cor::led);g.drawEllipse(juce::Rectangle<float>(r*1.64f,r*1.64f).withCentre(c),1.3f);}
}
// Medidor de LEDs em segmentos. a em 0..1; deCima: a reducao cresce de cima para baixo.
inline void leds(Graphics& g,juce::Rectangle<float> r,float a,Colour acesa,bool deCima=false,float pico=-1){
 auditoria::superficie(g,r);a=juce::jlimit(0.f,1.f,a);
 g.setColour(Colour(0xff0a070f));g.fillRoundedRectangle(r,2.f);
 const float passo=4.f,h=3.f;const int n=int(r.getHeight()/passo);const int acesos=int(std::round(a*n));
 for(int i=0;i<n;i++){const float yy=deCima?r.getY()+1+i*passo:r.getBottom()-1-h-i*passo;const bool on=i<acesos;
  const float topo=deCima?0.f:float(i)/n;Colour c=deCima?acesa:topo>.92f?cor::coral:topo>.8f?cor::ouro:acesa;
  g.setColour(on?c:c.withAlpha(.13f));g.fillRect(r.getX()+1,yy,r.getWidth()-2,h);}
 if(pico>=0){const float yy=r.getBottom()-r.getHeight()*juce::jlimit(0.f,1.f,pico);g.setColour(cor::ink);g.fillRect(r.getX()+1,yy-1,r.getWidth()-2,2.f);}
}
// Slider horizontal compacto: canal escuro, trecho violeta aceso e capa de aluminio. a em 0..1.
inline void slider(Graphics& g,juce::Rectangle<float> r,float a){
 auditoria::controle(g,r,false,true);a=juce::jlimit(0.f,1.f,a);
 auto canal=r.withSizeKeepingCentre(r.getWidth(),8.f);
 g.setColour(Colour(0xff0d0812));g.fillRoundedRectangle(canal,4);g.setColour(juce::Colours::black.withAlpha(.6f));g.drawRoundedRectangle(canal,4,1);
 const float xc=canal.getX()+8+(canal.getWidth()-16)*a;
 g.setGradientFill(ColourGradient(cor::led,canal.getX(),0,Colour(0xff8a3fd0),xc,0,false));g.fillRoundedRectangle(canal.withRight(xc),4);
 auto capa=juce::Rectangle<float>(20,r.getHeight()).withCentre({xc,r.getCentreY()});
 g.setColour(juce::Colours::black.withAlpha(.5f));g.fillRoundedRectangle(capa.translated(1,2),3);
 g.setGradientFill(ColourGradient(Colour(0xffe9e4dc),capa.getX(),capa.getY(),Colour(0xff6f6870),capa.getRight(),capa.getBottom(),false));g.fillRoundedRectangle(capa,3);
 g.setColour(Colour(0xff2a2430));g.drawLine(xc,capa.getY()+3,xc,capa.getBottom()-3,1.2f);
}
// Chip. aro=true: botao fisico (bisel claro em cima, sombra embaixo, face de metal escovado; aceso, face violeta com
// borda LED). aro=false: campo rebaixado no painel, onde se le um valor.
inline void chip(Graphics& g,juce::Rectangle<float> r,bool lit,bool aro=true){
 auditoria::controle(g,r,false,lit);const float rad=std::min(9.f,r.getHeight()*.32f);
 if(!aro){
  g.setColour(Colour(0xff0c0911));g.fillRoundedRectangle(r,rad);
  g.setGradientFill(ColourGradient(juce::Colours::black.withAlpha(.6f),0,r.getY(),juce::Colours::transparentBlack,0,r.getY()+7,false));g.fillRoundedRectangle(r.withHeight(8),rad);
  g.setColour(Colour(0xff2f2640));g.drawRoundedRectangle(r.reduced(.5f),rad,1);
  g.setColour(juce::Colours::white.withAlpha(.06f));g.drawLine(r.getX()+rad,r.getBottom()-.5f,r.getRight()-rad,r.getBottom()-.5f,1);
  return;}
 g.setColour(juce::Colours::black.withAlpha(.6f));g.fillRoundedRectangle(r.translated(0,2.5f).expanded(.5f),rad);
 // bisel: anel claro no alto e escuro embaixo
 ColourGradient bisel(Colour(0xffe4dcec),0,r.getY(),Colour(0xff0f0c14),0,r.getBottom(),false);bisel.addColour(.4,Colour(0xffa199ad));bisel.addColour(.75,Colour(0xff4a4356));g.setGradientFill(bisel);g.fillRoundedRectangle(r,rad);
 const auto f=r.reduced(1.6f);
 Colour a=lit?Colour(0xff6a35a0):Colour(0xff4a4454),z=lit?Colour(0xff32164e):Colour(0xff1d1a23);
 ColourGradient face(a,0,f.getY(),z,0,f.getBottom(),false);face.addColour(.45,lit?Colour(0xff4e2479):Colour(0xff34303b));
 g.setGradientFill(face);g.fillRoundedRectangle(f,rad-1);
 if(!ui::economico()){Graphics::ScopedSaveState s(g);g.reduceClipRegion(f.toNearestInt());uint32_t q=11u+uint32_t(r.getX());
  for(float y=f.getY()+1;y<f.getBottom();y+=1.5f){q=q*1664525u+1013904223u;g.setColour(((q>>16)&1?juce::Colours::white:juce::Colours::black).withAlpha(.03f));g.drawHorizontalLine(int(y),f.getX(),f.getRight());}}
 g.setColour(juce::Colours::white.withAlpha(lit?.45f:.4f));g.drawLine(f.getX()+rad,f.getY()+.8f,f.getRight()-rad,f.getY()+.8f,1.2f);
 if(lit){g.setColour(cor::led.withAlpha(.9f));g.drawRoundedRectangle(r.reduced(.6f),rad,1.3f);g.setColour(cor::led.withAlpha(.18f));g.drawRoundedRectangle(r.expanded(1.5f),rad+1.5f,2.f);}
 else{g.setColour(juce::Colours::black.withAlpha(.7f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);}
}
}
