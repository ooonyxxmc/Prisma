// SPDX-License-Identifier: GPL-3.0-only
// Familia visual Prisma Analog (v13): aluminio torneado, bandeja violeta escovada, parafusos discretos, LEDs em
// segmentos. Luz fixa do alto a esquerda. Componentes vivos desenhados por codigo (nenhuma imagem colada); a geometria
// de clique continua em cada painel. A base do knob vem do JUCE/PrismaKnob.h do pacote v13, adaptada a
// infraestrutura comum: escala, sombra e face escovada ficam em imagens em cache por raio e escala fisica (a pintura
// e o que limita o ritmo, ver ritmo.h); o aro recortado e o ponteiro giram juntos e sao desenhados a cada quadro.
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
inline void parafuso(Graphics& g,float x,float y,float r=5.5f){
 auto rampa=[&](float k,Colour a,Colour b,float dy=0){g.setGradientFill(ColourGradient(a,0,y-r*k+dy,b,0,y+r*k+dy,false));g.fillEllipse(x-r*k,y-r*k+dy,2*r*k,2*r*k);};
 rampa(1.f,Colour(0xff0a080b),Colour(0x66fff6eb),1.f);rampa(1.f,Colour(0xff171317),Colour(0xff40393a));
 rampa(.82f,Colour(0xffd9d2c8),Colour(0xff423b3d));rampa(.62f,Colour(0xff151316),Colour(0xff2a2529));
 g.setColour(Colour(0xff857c84));g.drawLine(x-r*.36f,y+r*.36f,x+r*.36f,y-r*.36f,std::max(.8f,r*.18f));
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
 g.setGradientFill(ColourGradient(Colour(0xffe8e6ea),cx-r,cy-r,Colour(0xff6c6873),cx+r,cy+r,false));g.fillPath(disco);
 g.setColour(juce::Colours::white.withAlpha(.08f));for(float rr=r*.3f;rr<r;rr+=3.f)g.drawEllipse(cx-rr,cy-rr,2*rr,2*rr,.7f); // torneado
 g.setColour(Colour(0xff2a2430));g.drawEllipse(f.reduced(.5f),1.2f);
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
 for(int i=8;i>0;i--){const float rr=r*(CORPO+.012f*i);g.setColour(juce::Colours::black.withAlpha(.085f));g.fillEllipse(c.x-rr,c.y-rr+r*.05f,2*rr,2*rr);}
 return im;}
// Face de aluminio torneado: os reflexos sao da luz do painel e ficam parados.
inline const juce::Image& face(float r,float escala){
 auto& im=guarda(1,r,escala);if(im.isValid())return im;
 const float raio=FACE*r*escala;const int lado=int(std::ceil(2*raio))+4;im=juce::Image(juce::Image::ARGB,lado,lado,true);
 juce::Image::BitmapData d(im,juce::Image::BitmapData::readWrite);const float c=lado*.5f;
 for(int j=0;j<lado;j++)for(int i=0;i<lado;i++){
  const float x=i+.5f-c,y=j+.5f-c,q=std::sqrt(x*x+y*y);if(q>raio+.5f)continue;
  const float k=q/raio,a=std::atan2(y,x),luz=-std::sin(a+.28f);
  auto pico=[](float v,int n){v=std::abs(v);float o=1;while(n){if(n&1)o*=v;v*=v;n>>=1;}return o;};
  const float brilho=pico(std::sin(a+.055f),12),risco=pico(std::cos(a-.39f),38);
  const float sulco=std::sin(q*3.6f/escala*2)*4+std::sin(q*2.2f/escala)*3;
  float l=134+88*brilho+16*std::cos(6*a+.7f)+20*luz*k+sulco+22*(1-k),v=std::min(1.f,k*3)*(40*risco+44*pico(std::max(0.f,std::cos(a-2.48f)),24));
  if(k>.955f){l=168+76*luz;v=0;}
  auto ch=[](float z){return juce::uint8(juce::jlimit(0,255,int(z)));};
  d.setPixelColour(i,j,Colour(ch(l+3+v*.62f),ch(l-2-v*.29f),ch(l+v)).withAlpha(juce::jlimit(0.f,1.f,raio+.5f-q)));}
 return im;}
inline void cola(Graphics& g,const juce::Image& im,float x,float y,float escala){const float l=im.getWidth()/escala;g.drawImage(im,{x-l*.5f,y-l*.5f,l,l});}
// Aro recortado: doze gomos que giram com o valor. A luz (degrade) vem sempre do alto a esquerda.
inline void aro(Graphics& g,float x,float y,float r,float ang){
 const juce::Point<float> c(x,y);auto forma=[&](float k){Path p;for(int i=0;i<96;i++){const float a=i*juce::MathConstants<float>::twoPi/96;
   const float corte=std::max(0.f,std::cos(12*a)*.61f+.39f);const auto q=c.getPointOnCircumference(r*k*(1-.105f*corte),a+ang+.2618f);if(!i)p.startNewSubPath(q);else p.lineTo(q);}p.closeSubPath();return p;};
 const float R=CORPO*r;auto luz=[&](Colour a,Colour b,float k){return ColourGradient(a,x-R*.62f*k,y-R*.78f*k,b,x+R*.5f*k,y+R*.8f*k,false);};
 g.setColour(Colour(0xff060507));g.fillEllipse(c.x-R*.97f,c.y-R*.97f,2*R*.97f,2*R*.97f);
 g.setGradientFill(luz(Colour(0xffa39ba4),Colour(0xff17141a),1));g.fillPath(forma(CORPO));
 {auto q=luz(Colour(0xff4a444c),Colour(0xff0b090d),1);q.addColour(.45,Colour(0xff201c23));g.setGradientFill(q);g.fillPath(forma(CORPO-.022f));}
 // vinco de cada gomo: mais claro no lado voltado para a luz
 for(int i=0;i<12;i++){const float a=ang+.2618f+(i+.5f)*.5235988f;const float l=.5f+.5f*std::cos(a+.6f);
  const auto p=c.getPointOnCircumference(R*.86f,a),q=c.getPointOnCircumference(R*.965f,a);
  g.setColour(Colour(0xffd6cfd8).withAlpha(.10f+.42f*l*l));g.drawLine({p,q},std::max(.8f,r*.022f));}
 const float f=FACE*r+std::max(1.2f,r*.025f);g.setGradientFill(luz(Colour(0xff0a080c),Colour(0xff5b545d),.8f));g.fillEllipse(x-f,y-f,2*f,2*f);
}
inline void ponteiro(Graphics& g,float x,float y,float r,float ang,Colour cor){
 Graphics::ScopedSaveState s(g);g.addTransform(juce::AffineTransform::rotation(ang).translated(x,y));
 const float w=std::max(2.6f,r*.072f);const juce::Rectangle<float> f(-w*.5f,-r*.735f,w,r*.36f);
 g.setColour(Colour(0xff140d19));g.fillRoundedRectangle(f.expanded(std::max(1.f,r*.02f)),w*.6f);
 if(!ui::economico())for(int i=4;i>0;i--){g.setColour(cor.withAlpha(.10f));g.fillRoundedRectangle(f.expanded(i*r*.014f),w*.5f+i*r*.014f);}
 g.setGradientFill(ColourGradient(cor.brighter(.25f),0,f.getY(),cor.withMultipliedSaturation(1.5f).darker(.25f),0,f.getBottom(),false));g.fillRoundedRectangle(f,w*.5f);
 g.setColour(Colour(0xffffeeff));g.fillRoundedRectangle(f.reduced(w*.32f,w*.3f),w*.2f);
}
}
// Knob da familia. r inclui a escala gravada. O aro recortado e o ponteiro giram juntos; escala, sombra e reflexos ficam
// parados, como num equipamento sob uma luz fixa. a em 0..1.
inline void knob(Graphics& g,float x,float y,float r,float a,bool ativo=true,bool foco=false,Colour cor=cor::led){
 auditoria::controle(g,{x-r,y-r,2*r,2*r},true);
 const float escala=std::max(1.f,g.getInternalContext().getPhysicalPixelScaleFactor()),ang=detalhe::inicio+(detalhe::fim-detalhe::inicio)*juce::jlimit(0.f,1.f,a);
 detalhe::cola(g,detalhe::fundo(r,escala),x,y,escala);detalhe::aro(g,x,y,r,ang);detalhe::cola(g,detalhe::face(r,escala),x,y,escala);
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
// Peca rebaixada com bisel claro embaixo: base das teclas e dos campos de valor.
inline void rebaixo(Graphics& g,juce::Rectangle<float> r,float rad,bool aceso=false){
 auto rampa=[&](juce::Rectangle<float> q,Colour a,Colour b,float k){g.setGradientFill(ColourGradient(a,0,q.getY(),b,0,q.getBottom(),false));g.fillRoundedRectangle(q,k);};
 rampa(r.translated(0,1),Colour(0x99100c12),Colour(0x55fff7f0),rad);rampa(r,Colour(0xff070609),Colour(0xff6d636b),rad);
 rampa(r.reduced(1.4f),aceso?Colour(0xff8a4fb0):Colour(0xff4a444c),Colour(0xff0a080b),rad-1);
 rampa(r.reduced(2.6f),aceso?Colour(0xff4b2170):Colour(0xff17141a),aceso?Colour(0xff220f36):Colour(0xff211d24),rad-2);
}
// Chip. aro=true: tecla (acesa, borda e halo de LED). aro=false: campo rebaixado, onde se le um valor.
inline void chip(Graphics& g,juce::Rectangle<float> r,bool lit,bool aro=true){
 auditoria::controle(g,r,false,lit);const float rad=std::min(7.f,r.getHeight()*.25f);
 rebaixo(g,r,rad,lit&&aro);
 if(aro&&!lit){g.setGradientFill(ColourGradient(juce::Colours::white.withAlpha(.10f),0,r.getY()+2.6f,juce::Colours::transparentWhite,0,r.getCentreY(),false));g.fillRoundedRectangle(r.reduced(2.6f),rad-2);}
 if(aro&&lit){for(int i=3;i>0;i--){g.setColour(cor::led.withAlpha(.10f));g.drawRoundedRectangle(r.expanded(i-.5f),rad+i,1.6f);}
  g.setColour(cor::led);g.drawRoundedRectangle(r.reduced(1.f),rad,1.6f);}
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
 g.setGradientFill(ColourGradient(Colour(0xff08060b),0,r.getY(),Colour(0xff15101b),0,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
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
 g.setGradientFill(ColourGradient(juce::Colours::white.withAlpha(.28f),0,v.getY(),juce::Colours::transparentWhite,0,v.getY()+v.getHeight()*.4f,false));g.fillRoundedRectangle(v,6);
}
// Chave deslizante: capa de metal e luz do lado ligado.
inline void chave(Graphics& g,juce::Rectangle<float> r,bool on){
 rebaixo(g,r,std::min(5.f,r.getHeight()*.25f));const float w=r.getWidth()*.52f;auto capa=juce::Rectangle<float>(on?r.getRight()-w-3:r.getX()+3,r.getY()+3,w,r.getHeight()-6);
 if(on){const float d=r.getHeight()*.36f,cx=r.getX()+(r.getWidth()-w)*.5f,cy=r.getCentreY();g.setColour(cor::led.withAlpha(.25f));g.fillEllipse(cx-d*.8f,cy-d*.8f,1.6f*d,1.6f*d);g.setColour(cor::led);g.fillEllipse(cx-d*.5f,cy-d*.5f,d,d);}
 g.setGradientFill(ColourGradient(Colour(0xfff0e9e4),0,capa.getY(),Colour(0xff756d70),0,capa.getBottom(),false));g.fillRoundedRectangle(capa,3);
 g.setColour(Colour(0xff514952));for(int i=-1;i<2;i++)g.fillRect(capa.getCentreX()+i*4-.5f,capa.getY()+4,1.f,capa.getHeight()-8);
}
}
