// SPDX-License-Identifier: GPL-3.0-only
// Familia visual Prisma Analog (v13): aluminio torneado, bandeja violeta escovada, parafusos discretos, LEDs em
// segmentos. Luz fixa do alto a esquerda. Componentes vivos desenhados por codigo (nenhuma imagem colada); a geometria
// de clique continua em cada painel. A base do knob vem do JUCE/PrismaKnob.h do pacote v13, adaptada a
// infraestrutura comum: escala, sombra e face escovada ficam em imagens em cache por raio e escala fisica (a pintura
// e o que limita o ritmo, ver ritmo.h); a luz e o aro ficam fixos, apenas o indicador gira.
#pragma once
// Incluido pelo ui.h (depois de economico()); quem inclui so este arquivo recebe o ui.h inteiro.
#include "ui.h"
#include <map>
#include <tuple>
#include <cstdint>
namespace prisma::analog {
using juce::Colour;using juce::Graphics;using juce::Path;using juce::ColourGradient;
namespace cor {
inline const Colour led{0xffdf91ff},ink{0xffece6dc},tinta{0xffb9adc9},bandeja{0xff3b2150},bandejaFundo{0xff1c0f2a},
 lavanda{0xffc7a6ff},coral{0xffff6b7d},ouro{0xffffc83a},gr{0xffff9a2e},fundo{0xff0e0b14};
}
// Microgrão com semente fixa para as faces das teclas e as bandejas.
inline const juce::Image& satinado(){
 static const juce::Image tile=[]{
  const int n=256;
  juce::Image im(juce::Image::ARGB,n,n,true);
  juce::Image::BitmapData px(im,juce::Image::BitmapData::writeOnly);
  juce::uint32 seed=17283;
  auto rnd=[&]{seed=1664525u*seed+1013904223u;return float(seed>>8)/16777216.f-.5f;};
  for(int y=0;y<n;y++){
   float run=0;
   for(int x=0;x<n;x++){
    run=.8f*run+.2f*rnd();
    const float t=run*1.6f+rnd()*.52f;
    px.setPixelColour(x,y,(t>0?juce::Colours::white:juce::Colours::black).withAlpha(std::abs(t)*.049f));
   }
  }
  return im;}();
 return tile;
}
inline void parafuso(Graphics& g,float x,float y,float r=5.5f){
 auto aro=[&](float k,Colour a,Colour b,float dy=0){
  g.setGradientFill(ColourGradient(a,x-r*.65f,y-r*k+dy,b,x+r*.46f,y+r*k+dy,false));
  g.fillEllipse(x-r*k,y-r*k+dy,2*r*k,2*r*k);};
 aro(1,Colour(0xff050407),Colour(0x80fff4ee),.65f);
 aro(.86f,Colour(0xff050506),Colour(0xff16121a));
 aro(.72f,Colour(0xffe4ded6),Colour(0xff48444c));
 aro(.57f,Colour(0xff7c7981),Colour(0xff27252a));
 const float a=r>=3.f?-.72f:-.35f;
 const float dx=.49f*r*std::cos(a),dy=.49f*r*std::sin(a),w=std::max(.9f,.26f*r);
 g.setColour(Colour(0x70ffffff));g.drawLine(x-dx,y-dy+.68f,x+dx,y+dy+.68f,w);
 g.setColour(Colour(0xff0e0b12));g.drawLine(x-dx,y-dy,x+dx,y+dy,w);
}
// Bandeja violeta escovada com chanfro e quatro parafusos.
inline void bandeja(Graphics& g,juce::Rectangle<float> r,float rad=14,bool parafusos=true){
 auditoria::superficie(g,r);
 g.setColour(juce::Colours::black.withAlpha(.5f));g.fillRoundedRectangle(r.translated(0,3),rad);
 g.setGradientFill(ColourGradient(cor::bandeja.brighter(.12f),r.getX(),r.getY(),cor::bandejaFundo,r.getX()+r.getWidth()*.3f,r.getBottom(),false));
 g.fillRoundedRectangle(r,rad);
 if(!ui::economico()){g.setTiledImageFill(satinado(),0,0,.72f);g.fillRoundedRectangle(r,rad);}
 g.setColour(cor::lavanda.withAlpha(.35f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.2f);
 g.setColour(juce::Colours::white.withAlpha(.09f));g.drawLine(r.getX()+rad,r.getY()+1.5f,r.getRight()-rad,r.getY()+1.5f,1.f);
 if(parafusos)for(auto p:{juce::Point<float>(r.getX()+16,r.getY()+16),{r.getRight()-16,r.getY()+16},{r.getX()+16,r.getBottom()-16},{r.getRight()-16,r.getBottom()-16}})parafuso(g,p.x,p.y);
}
// Visor de vidro fume onde corre o historico.
inline void moldura(Graphics& g,juce::Rectangle<float> r,float rad);
inline void visor(Graphics& g,juce::Rectangle<float> r,float rad=8){
 auditoria::superficie(g,r);moldura(g,r.reduced(5),rad);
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
 g.setColour(Colour(0xff171015));g.strokePath(disco,juce::PathStrokeType(3.f));
 g.setGradientFill(ColourGradient(Colour(0xffe8e6ea),cx-r,cy-r,Colour(0xff6c6873),cx+r,cy+r,false));g.fillPath(disco);
 g.setGradientFill(ColourGradient(Colour(0xff6c626e),cx,cy-r,Colour(0xffeae5eb),cx,cy+r,false));
 g.strokePath(disco,juce::PathStrokeType(1.3f));
 if(!ui::economico()){
  g.setTiledImageFill(satinado(),0,0,1.f);g.fillPath(disco);
  ColourGradient reflexo(Colour(0x66fffdfa),cx-r,cy-r,Colour(0x220e0c16),cx+r,cy+r,false);
  reflexo.addColour(.31,Colour(0x10ffffff));reflexo.addColour(.61,Colour(0x33ffffff));
  g.setGradientFill(reflexo);g.fillPath(disco);
 }
 g.setColour(Colour(0xff2a2430));g.drawEllipse(f.reduced(.5f),1.2f);
 g.setColour(Colour(0xbafaf5ff));g.drawEllipse(f.reduced(2.f),1.4f);
 g.setColour(Colour(0x82433848));g.drawEllipse(f.reduced(r*.12f),1.f);
 for(int k=0;k<3;++k){
  const float a=ang+1.0471976f+k*2.0943951f;
  const auto pt=f.getCentre().getPointOnCircumference(r*.56f,a);
  parafuso(g,pt.x,pt.y,r*.043f);
 }
 g.setGradientFill(ColourGradient(Colour(0xfff2f0f4),cx,cy-r*.2f,Colour(0xff5d5964),cx,cy+r*.2f,false));g.fillEllipse(cx-r*.2f,cy-r*.2f,r*.4f,r*.4f);
 g.setColour(Colour(0xff1c1820));g.fillEllipse(cx-r*.07f,cy-r*.07f,r*.14f,r*.14f);
 for(int k=0;k<3;k++){const float a=ang+1.0471976f+k*2.0943951f;parafuso(g,cx+std::cos(a)*r*.13f,cy+std::sin(a)*r*.13f,std::max(1.5f,r*.025f));}
}
namespace detalhe {
constexpr float inicio=-2.35619449f,fim=2.35619449f,CORPO=.80f,FACE=.655f; // raios relativos ao raio pedido (que inclui a escala)
inline juce::Image& guarda(int peca,float r,float escala){static std::map<std::tuple<int,int,int>,juce::Image> c;return c[{peca,int(r*4),int(escala*100)}];}
// Partes paradas: escala gravada e sombra do corpo no painel.
inline const juce::Image& fundo(float r,float escala){
 auto& im=guarda(0,r,escala);if(im.isValid())return im;
 const int lado=int(std::ceil(2.3f*r*escala))+4;im=juce::Image(juce::Image::ARGB,lado,lado,true);Graphics g(im);
 g.addTransform(juce::AffineTransform::scale(escala));const juce::Point<float> c(lado*.5f/escala,lado*.5f/escala);
 const int n=r<34?20:32,maior=r<34?5:4;const float w=std::max(1.f,r*.026f);
 for(int i=0;i<=n;i++){const float a=inicio+(fim-inicio)*i/n;const float k0=.865f,k1=i%maior?.945f:1.f;
  const auto p=c.getPointOnCircumference(k0*r,a),q=c.getPointOnCircumference(k1*r,a);
  g.setColour(Colour(0xcc0c090e));g.drawLine({p.translated(.5f,.9f),q.translated(.5f,.9f)},w+.9f);
  g.setColour(Colour(0xfff3ecdc));g.drawLine({p,q},w);}
 // Oclusão de contato e sombra difusa, projetadas para baixo e para a direita.
 for(int i=12;i>0;--i){
  const float t=i/12.f,rr=r*(.77f+.18f*t);
  g.setColour(juce::Colours::black.withAlpha(.17f-.145f*t));
  g.fillEllipse(c.x-rr+r*.042f,c.y-rr+r*.092f,2*rr,2*rr);
 }
 return im;}
// Uma peça por escala. Face torneada, bisel diamantado e coroa de alumínio escuro.
// Amostragem subpixel para manter a serrilha fina também nos controles menores.
inline const juce::Image& face(float r,float escala){
 auto& im=guarda(1,r,escala);if(im.isValid())return im;
 const float rad=CORPO*r*escala;
 const int lado=int(std::ceil(2*rad))+4;
 im=juce::Image(juce::Image::ARGB,lado,lado,true);
 juce::Image::BitmapData d(im,juce::Image::BitmapData::writeOnly);
 const float c=lado*.5f;
 const int dentes=r<28?32:r<47?48:r<75?64:88;
 auto byte=[](float v){return juce::uint8(juce::jlimit(0.f,255.f,v+.5f));};
 auto lobo=[](float v){return 1.f/(1.f+v*v);};
 juce::uint32 seed=99773;
 for(int j=0;j<lado;j++)for(int i=0;i<lado;i++){
  float red=0,green=0,blue=0;int n=0;
  for(float sy:{.25f,.75f})for(float sx:{.25f,.75f}){
   const float x=(i+sx-c)/rad,y=(j+sy-c)/rad,k=std::sqrt(x*x+y*y);
   if(k>1)continue;
   const float a=std::atan2(y,x),lx=-.52f*std::cos(a)-.85f*std::sin(a);
   const float soft=std::max(0.f,lx),spec=soft*soft*soft;
   const float bright=std::sin(a+.96f),cross=std::sin(a-.38f);
   const float env=90*lobo(bright*2.2f)+48*lobo(cross*4.7f)+33*lx;
   float l=0,warm=0,purple=0;
   if(k<.742f){
    const float polish=std::min(1.f,k*12);
    const float cut=std::sin(k*rad*2.76f/escala+.5f*std::sin(k*100));
    l=154+(env-44)*polish+10*std::cos(4*a+.3f)*polish+cut*2.4f-17*k*k;
    warm=4*spec;
    purple=16*lobo((cross+.05f)*5)*polish+5*k;
   }else if(k<.758f)l=98+51*lx;
   else if(k<.801f){l=148+98*lx+22*std::cos(a*5+.2f);warm=7*spec;}
   else if(k<.82f)l=45+15*lx;
   else if(k<.85f)l=12-7*lx;
   else if(k<.956f){
    const float t=a*dentes+.45f;
    l=28+15*lx+(9+10*soft)*std::sin(t)+5*std::sin(2*t)+12*spec;
    if(k<.878f)l=42+28*lx;
    purple=4;
   }else if(k<.98f)l=52+45*lx;
   else l=9;
   red+=l+warm+.47f*purple;green+=l-.5f*purple;blue+=l+purple+3-warm;
   ++n;
  }
  if(!n)continue;
  seed=1664525u*seed+1013904223u;
  const float grain=(float(seed>>8)/16777216.f-.5f)*5;
  d.setPixelColour(i,j,Colour(byte(red/n+grain),byte(green/n+grain),byte(blue/n+grain)).withAlpha(.25f*n));
 }
 return im;
}
inline void cola(Graphics& g,const juce::Image& im,float x,float y,float escala){const float l=im.getWidth()/escala;g.drawImage(im,{x-l*.5f,y-l*.5f,l,l});}
inline void ponteiro(Graphics& g,float x,float y,float r,float ang,Colour cor){
 Graphics::ScopedSaveState s(g);g.addTransform(juce::AffineTransform::rotation(ang).translated(x,y));
 const float w=std::max(2.6f,r*.064f);const juce::Rectangle<float> f(-w*.5f,-r*.735f,w,r*.33f);
 g.setColour(Colour(0xff140d19));g.fillRoundedRectangle(f.expanded(std::max(1.f,r*.02f)),w*.6f);
 if(!ui::economico())for(int i=4;i>0;i--){g.setColour(cor.withAlpha(.077f));g.fillRoundedRectangle(f.expanded(i*r*.014f),w*.5f+i*r*.014f);}
 g.setGradientFill(ColourGradient(cor.brighter(.25f),0,f.getY(),cor.withMultipliedSaturation(1.5f).darker(.25f),0,f.getBottom(),false));g.fillRoundedRectangle(f,w*.5f);
 g.setColour(Colour(0xffffeeff));g.fillRoundedRectangle(f.reduced(w*.32f,w*.3f),w*.2f);
}
}
// Knob da familia. r inclui a escala gravada. O aro recortado e o ponteiro giram juntos; escala, sombra e reflexos ficam
// parados, como num equipamento sob uma luz fixa. a em 0..1.
inline void knob(Graphics& g,float x,float y,float r,float a,bool ativo=true,bool foco=false,Colour cor=cor::led){
 auditoria::controle(g,{x-r,y-r,2*r,2*r},true);
 const float escala=std::max(1.f,g.getInternalContext().getPhysicalPixelScaleFactor()),ang=detalhe::inicio+(detalhe::fim-detalhe::inicio)*juce::jlimit(0.f,1.f,a);
 detalhe::cola(g,detalhe::fundo(r,escala),x,y,escala);detalhe::cola(g,detalhe::face(r,escala),x,y,escala);
 detalhe::ponteiro(g,x,y,r,ang,ativo?cor:juce::Colours::grey);
 if(foco){g.setColour(cor::led.withAlpha(.8f));g.drawEllipse(juce::Rectangle<float>(r*1.64f,r*1.64f).withCentre({x,y}),1.3f);}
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
// Tampa acetinada compartilhada pelos faders e pelas chaves.
inline void tampa(Graphics& g,juce::Rectangle<float> r){
 ColourGradient bevel(Colour(0xfff9f8f3),r.getX(),r.getY(),Colour(0xff4c4851),r.getRight(),r.getBottom(),false);
 bevel.addColour(.48,Colour(0xff969097));
 g.setGradientFill(bevel);g.fillRoundedRectangle(r,3);
 ColourGradient cap(Colour(0xffe8e5e1),0,r.getY(),Colour(0xffaaa5ab),0,r.getBottom(),false);
 cap.addColour(.2,Colour(0xffc9c7c8));cap.addColour(.74,Colour(0xffaaa6ad));
 cap.addColour(.88,Colour(0xff8c8992));
 g.setGradientFill(cap);g.fillRoundedRectangle(r.reduced(1),2);
 if(!ui::economico()){g.setTiledImageFill(satinado(),0,0,1.f);g.fillRoundedRectangle(r.reduced(1),2);}
}
inline void slider(Graphics& g,juce::Rectangle<float> r,float a){
 auditoria::controle(g,r,false,true);a=juce::jlimit(0.f,1.f,a);
 auto canal=r.withSizeKeepingCentre(r.getWidth(),8.f);
 g.setColour(Colour(0xff0d0812));g.fillRoundedRectangle(canal,4);g.setColour(juce::Colours::black.withAlpha(.6f));g.drawRoundedRectangle(canal,4,1);
 const float xc=canal.getX()+8+(canal.getWidth()-16)*a;
 g.setGradientFill(ColourGradient(cor::led,canal.getX(),0,Colour(0xff8a3fd0),xc,0,false));g.fillRoundedRectangle(canal.withRight(xc),4);
 auto capa=juce::Rectangle<float>(20,r.getHeight()).withCentre({xc,r.getCentreY()});
 g.setColour(juce::Colours::black.withAlpha(.5f));g.fillRoundedRectangle(capa.translated(1,2),3);
 tampa(g,capa);
 g.setColour(Colour(0xff2a2430));g.drawLine(xc,capa.getY()+3,xc,capa.getBottom()-3,1.2f);
}
// Peca rebaixada com bisel claro embaixo: base das teclas e dos campos de valor.
inline void rebaixo(Graphics& g,juce::Rectangle<float> r,float rad,bool aceso=false){
 auto rampa=[&](juce::Rectangle<float> q,Colour a,Colour b,float k){g.setGradientFill(ColourGradient(a,0,q.getY(),b,0,q.getBottom(),false));g.fillRoundedRectangle(q,k);};
 rampa(r.translated(0,1),Colour(0x99100c12),Colour(0x55fff7f0),rad);rampa(r,Colour(0xff070609),Colour(0xff6d636b),rad);
 rampa(r.reduced(1.4f),aceso?Colour(0xff8a4fb0):Colour(0xff4a444c),Colour(0xff0a080b),rad-1);
 rampa(r.reduced(2.6f),aceso?Colour(0xff602885):Colour(0xff111016),aceso?Colour(0xff2d1145):Colour(0xff1c1921),rad-2);
}
// Chip. aro=true: tecla (acesa, borda e halo de LED). aro=false: campo rebaixado, onde se le um valor.
inline void chip(Graphics& g,juce::Rectangle<float> r,bool lit,bool aro=true){
 auditoria::controle(g,r,false,lit);const float rad=std::min(7.f,r.getHeight()*.25f);
 if(!aro || r.getHeight()<15 || r.getWidth()<12){rebaixo(g,r,rad,lit&&aro);return;}
 // Carcaça, sombra sob a borda e face anodizada. LED embutido só na tecla ativa.
 const auto f=r.reduced(2.4f);const float k=std::max(1.f,rad-2);
 g.setGradientFill(ColourGradient(Colour(0xff070609),0,r.getY(),Colour(0xff645b69),0,r.getBottom(),false));
 g.fillRoundedRectangle(r,rad);
 g.setColour(Colour(0xff0a0810));g.fillRoundedRectangle(r.reduced(1),rad-1);
 ColourGradient a(lit?Colour(0xff8243ac):Colour(0xff48464d),0,f.getY(),
                   lit?Colour(0xff3c1557):Colour(0xff1b191f),0,f.getBottom(),false);
 a.addColour(.12,lit?Colour(0xff703490):Colour(0xff37343c));
 a.addColour(.70,lit?Colour(0xff4e2069):Colour(0xff232128));
 a.addColour(.94,lit?Colour(0xff602979):Colour(0xff2e2b32));
 g.setGradientFill(a);g.fillRoundedRectangle(f,k);
 if(!ui::economico()){
  g.setTiledImageFill(satinado(),0,0,.82f);g.fillRoundedRectangle(f,k);
 }
 ColourGradient rim(lit?Colour(0xffffd6ff):Colour(0xff9b979c),0,f.getY(),
                    lit?Colour(0xffb778e0):Colour(0xff110e15),0,f.getBottom(),false);
 rim.addColour(.24,lit?Colour(0xffd492ff):Colour(0xff4c4950));
 g.setGradientFill(rim);g.drawRoundedRectangle(f,k,lit?1.35f:.92f);
 if(lit&&!ui::economico()){
  g.setColour(cor::led.withAlpha(.19f));g.drawRoundedRectangle(f,k,3.6f);
 }
}
// Campo de valor sob um knob: rebaixo com um parafuso miudo de cada lado, como nas placas da familia.
inline void campo(Graphics& g,juce::Rectangle<float> r){
 auditoria::superficie(g,r);rebaixo(g,r,std::min(6.f,r.getHeight()*.25f));
 if(r.getWidth()>=100)for(float x:{r.getX()+10,r.getRight()-10})parafuso(g,x,r.getCentreY(),3.4f);
}
// Moldura metalica de um visor: r e o vidro; o metal fica 5 px por fora.
inline void moldura(Graphics& g,juce::Rectangle<float> r,float rad){
 auto anel=[&](float e,Colour a,Colour b){const auto q=r.expanded(e);g.setGradientFill(ColourGradient(a,0,q.getY(),b,0,q.getBottom(),false));g.fillRoundedRectangle(q,rad+e);};
 anel(5,Colour(0xff0b090c),Colour(0xff57505a));anel(4,Colour(0xffd3cbc6),Colour(0xff736c70));anel(3,Colour(0xff58515a),Colour(0xffb9b1ae));anel(1.4f,Colour(0xff050407),Colour(0xff3a343b));
 g.setGradientFill(ColourGradient(Colour(0xff171121),0,r.getY(),Colour(0xff09070f),0,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
 ColourGradient vidro(Colour(0x0ef6efff),r.getX(),r.getY(),Colour(0x00f6efff),r.getX()+r.getWidth()*.56f,r.getBottom(),false);
 vidro.addColour(.37,Colour(0x04f6efff));vidro.addColour(.42,Colour(0x00f6efff));
 g.setGradientFill(vidro);g.fillRoundedRectangle(r,rad);
 g.setColour(Colour(0x389f8cc0));g.drawRoundedRectangle(r.reduced(.6f),rad,.9f);
}
// Mostrador VU: a agulha anda pela amplitude, como no medidor de bobina. vu em unidades VU (0 = referencia). So desenho.
inline void vu(Graphics& g,juce::Rectangle<float> r,float vu,const juce::String& canal){
 auditoria::superficie(g,r);moldura(g,r.reduced(5),6);const auto v=r.reduced(5);
 g.setGradientFill(ColourGradient(Colour(0xfff1e6ff),v.getCentreX(),v.getBottom(),Colour(0xffa98bd0),v.getX(),v.getY(),true));g.fillRoundedRectangle(v,6);
 const float cx=v.getCentreX(),cy=v.getBottom()-v.getHeight()*.10f,raio=v.getHeight()*.56f;
 auto lugar=[](float d){return juce::jlimit(-.02f,1.04f,std::pow(10.f,(d-3)/20));};auto ang=[&](float p){return -.76f+1.52f*p;};
 auto ponto=[&](float a,float q){return juce::Point<float>(cx+std::sin(a)*q,cy-std::cos(a)*q);};
 const Colour tinta(0xff24142f),alto(0xff86101d);
 for(int s=0;s<2;s++){Path a;a.addCentredArc(cx,cy,raio,raio,0,ang(s?lugar(0):lugar(-20)),ang(s?1.f:lugar(0)),true);g.setColour(s?alto:tinta);g.strokePath(a,juce::PathStrokeType(s?3.2f:1.6f));}
 const float marca[]={-20,-10,-7,-5,-3,-2,-1,0,1,2,3};
 for(float d:marca){const float a=ang(lugar(d));const auto p=ponto(a,raio),q=ponto(a,raio+7);g.setColour(d>0?alto:tinta);g.drawLine(p.x,p.y,q.x,q.y,1.5f);
  if(d==-2||d==1||d==2||d==-1)continue;const auto k=ponto(a,raio+15);const juce::Rectangle<float> c(k.x-14,k.y-7,28,14);g.setFont(juce::Font(11.f,juce::Font::bold));g.setColour(d>0?alto:tinta);ui::texto(g,juce::String(d>0?"+":"")+juce::String(int(d)),c,juce::Justification::centred,d>0?alto:tinta);}
 g.setFont(juce::Font(15.f,juce::Font::bold));g.setColour(tinta);ui::texto(g,"VU",juce::Rectangle<float>(cx-24,cy-raio*.62f,48,18),juce::Justification::centred,tinta);
 g.setFont(juce::Font(12.f,juce::Font::bold));ui::texto(g,canal,juce::Rectangle<float>(v.getX()+8,v.getBottom()-22,30,16),juce::Justification::centredLeft,tinta);
 {Graphics::ScopedSaveState guarda(g);g.reduceClipRegion(v.toNearestInt());const float a=ang(lugar(vu));const auto p=ponto(a,raio+5),q=ponto(a,raio*.10f);g.setColour(juce::Colours::black.withAlpha(.22f));g.drawLine(q.x+2,q.y+3,p.x+2,p.y+3,2.f);g.setColour(Colour(0xff120a18));g.drawLine(q.x,q.y,p.x,p.y,1.7f);}
 g.setColour(tinta);g.fillEllipse(cx-5,cy-5,10,10);
 g.setColour(Colour(0xffb7a4cd));g.fillEllipse(cx-2.5f,cy-2.5f,5,5);
 g.setGradientFill(ColourGradient(juce::Colours::white.withAlpha(.28f),0,v.getY(),juce::Colours::transparentWhite,0,v.getY()+v.getHeight()*.4f,false));g.fillRoundedRectangle(v,6);
}
// Chave deslizante: capa de metal e luz do lado ligado.
inline void chave(Graphics& g,juce::Rectangle<float> r,bool on){
 rebaixo(g,r,std::min(5.f,r.getHeight()*.25f));const float w=r.getWidth()*.52f;auto capa=juce::Rectangle<float>(on?r.getRight()-w-3:r.getX()+3,r.getY()+3,w,r.getHeight()-6);
 if(on){const float d=r.getHeight()*.36f,cx=r.getX()+(r.getWidth()-w)*.5f,cy=r.getCentreY();g.setColour(cor::led.withAlpha(.25f));g.fillEllipse(cx-d*.8f,cy-d*.8f,1.6f*d,1.6f*d);g.setColour(cor::led);g.fillEllipse(cx-d*.5f,cy-d*.5f,d,d);}
 tampa(g,capa);
 for(int i=-1;i<=1;i++){
  const float x=capa.getCentreX()+i*4;
  g.setColour(Colour(0xaffffdf9));g.fillRect(x+.65f,capa.getY()+4.5f,1.f,capa.getHeight()-8);
  g.setColour(Colour(0xff4a454e));g.fillRect(x-.5f,capa.getY()+4,1.1f,capa.getHeight()-8);
 }
}
}
