// SPDX-License-Identifier: GPL-3.0-only
// Sistema visual comum dos Prisma (tema v10.2, preto e roxo do OnyxMC): chassi, superficies, teclas, knobs e medidores.
// So desenho: nada aqui le ou grava parametro, e nada roda na thread de audio.
// A geometria (onde se clica) continua em cada painel; estas funcoes so pintam dentro do retangulo dado.
// Luz difusa do alto a esquerda, sombras curtas para baixo e para a direita, texturas fixas (sem animacao).
#pragma once
#include "tema.h"
#include "auditoria.h"
#include <map>
#include <tuple>
namespace prisma::ui {
using juce::Colour;using juce::Graphics;using juce::Path;using juce::ColourGradient;
// Nomes antigos, agora apontando para o tema (os paineis continuam usando estes).
inline const Colour ink=tema::texto,dim=tema::legenda,muted=tema::aro,line{0xff2e2840},
 base=tema::vazio,deep{0xff0e0c15},surface=tema::chassi,raised=tema::relevo,edge{0xff3a3349};
// Modo de baixo custo visual: menos textura e nenhum brilho. Nao muda o audio.
inline bool& economico(){static bool e=false;return e;}
}
#include "analog.h"
namespace prisma::ui {
// Material de cada produto (v13, Prisma Analog): a mesma linguagem de interacao, com acabamento proprio.
// textura: 0 escovado, 1 ardosia com poucos veios, 2 preto polido, 3 titanio acetinado.
struct Material{Colour alto,baixo,painel,brilho;int textura;};
inline const Material& material(){
#ifdef JucePlugin_PluginCode
 constexpr long codigo=JucePlugin_PluginCode;
#else
 constexpr long codigo=0;
#endif
 static const Material m=[]{switch(codigo){
  case 0x50724d44:return Material{Colour(0xff4b408a),Colour(0xff2a2355),Colour(0xff352c66),Colour(0xffa9b4ff),0}; // Delay: indigo escovado
  case 0x50724d45:return Material{Colour(0xff3d3a45),Colour(0xff201e26),Colour(0xff2a2831),Colour(0xffb8c0cc),1}; // Reverb: ardosia
  case 0x50724d46:return Material{Colour(0xff45587a),Colour(0xff222d42),Colour(0xff2d3a52),Colour(0xffaecbe6),0}; // Clip: aco azulado
  case 0x50724d47:return Material{Colour(0xff2b2b30),Colour(0xff121215),Colour(0xff1c1c20),Colour(0xffd8d8e4),2}; // Limit: preto polido
  case 0x50724d41:return Material{Colour(0xffe6dfe6),Colour(0xffbdb5bd),Colour(0xffd2cad2),Colour(0xffffffff),3}; // Air: titanio acetinado
  case 0x50724d42:return Material{Colour(0xff45424a),Colour(0xff232126),Colour(0xff2d2b31),Colour(0xffd8d8e0),3}; // De-Esser: aluminio preto (o seletor e o violeta do tema)
  case 0x50724d54:return Material{Colour(0xff4d3a4a),Colour(0xff241a26),Colour(0xff32253a),Colour(0xffd6b48a),0}; // Tape: grafite ameixa, para as bobinas de aluminio saltarem
  case 0x50724d43:return Material{Colour(0xff59355c),Colour(0xff2d182f),Colour(0xff3c2340),Colour(0xffd6b48a),0}; // Saturation / Tape: ameixa sobre grafite, como a referencia
  case 0x4f495431:return Material{Colour(0xff6a4585),Colour(0xff3a2350),Colour(0xff452b5e),Colour(0xffdf91ff),0}; // Autotune: violeta
  default:return Material{Colour(0xff1e1a2b),Colour(0xff0d0b14),Colour(0xff1b1727),Colour(0xffdf91ff),0};}}();
 return m;}
// Azulejo de 512 px com a textura do material, gerado uma vez: superficies pintam com preenchimento em mosaico.
inline const juce::Image& azulejo(){
 static const juce::Image im=[]{const int n=512;juce::Image a(juce::Image::ARGB,n,n,true);juce::Image::BitmapData d(a,juce::Image::BitmapData::writeOnly);
  const int tx=material().textura;juce::uint32 s=0x51ed270bu;
  for(int y=0;y<n;y++){s=s*1664525u+1013904223u;const float row=float((s>>8)&0xffff)/65535.f;float run=0;
   for(int x=0;x<n;x++){if((x&15)==0){s=s*1664525u+1013904223u;run=float((s>>8)&0xff)/255.f;}
    float v=tx==1?(row*.25f+run*.25f-.25f)*2.f:(row*.7f+run*.3f-.5f)*2.f;float al=std::abs(v)*(tx==2?.025f:tx==3?.05f:.07f);
    if(tx==1){const float veio=std::sin(x*.011f+y*.004f+3.f*std::sin(y*.013f))*std::sin(y*.0047f+x*.002f);if(veio>.93f){v=1;al=.07f*(veio-.93f)/.07f+al;}}
    d.setPixelColour(x,y,(v>0?juce::Colours::white:juce::Colours::black).withAlpha(juce::uint8(juce::jlimit(0.f,255.f,al*255.f))));}}
  return a;}();
 return im;}

// Chassi da familia: cabecalho de metal preto escovado e, abaixo, a chapa do produto com chanfro e quatro parafusos.
// Nada de parafuso no cabecalho, ao lado da marca (pedido de 24/12/2026). Pintado uma vez por tamanho e escala fisica:
// a pintura do painel so copia a imagem.
inline const juce::Image& chassi(int w,int h,int cabeca,float escala){
 static std::map<std::tuple<int,int,int,int>,juce::Image> guarda;if(guarda.size()>6)guarda.clear();
 auto& im=guarda[{w,h,cabeca,int(escala*100)}];if(im.isValid())return im;
 im=juce::Image(juce::Image::RGB,std::max(1,juce::roundToInt(w*escala)),std::max(1,juce::roundToInt(h*escala)),false);const auto& m=material();
 {juce::Image::BitmapData d(im,juce::Image::BitmapData::writeOnly);const int W=im.getWidth(),H=im.getHeight(),corte=juce::roundToInt(cabeca*escala);
  juce::uint32 s=0x9e3779b9u;auto sorte=[&]{s=s*1664525u+1013904223u;return float((s>>8)&0xffff)/65535.f-.5f;};
  const float grao=economico()?0.f:m.textura==2?.55f:m.textura==3?.8f:1.f;float corrida=0;
  for(int y=0;y<H;y++){const float linha=sorte(),v=float(y-corte)/std::max(1,H-corte);
   for(int x=0;x<W;x++){if((x&15)==0)corrida=sorte();const float ruido=sorte();
    if(y<corte){const float l=26-9.f*y/std::max(1,corte)+(linha*7+corrida*4+ruido*4)*grao;const auto c=juce::uint8(juce::jlimit(0.f,255.f,l));d.setPixelColour(x,y,Colour(c,c,juce::uint8(std::min(255,c+2))));continue;}
    const float u=float(x)/W,t=juce::jlimit(0.f,1.f,.72f*v+.35f*std::abs(u-.42f));const Colour b=m.alto.interpolatedWith(m.baixo,t);
    float l=(linha*13+corrida*7+ruido*6)*grao;
    if(m.textura==1&&!economico()){const float X=x/escala,Y=y/escala,z=std::sin(X*.013f+Y*.021f+2.6f*std::sin(Y*.017f+X*.006f)+1.1f*std::sin(X*.05f));const float veio=std::max(0.f,1-std::abs(z)*26)*std::max(0.f,std::sin(X*.007f-Y*.011f+1.f));
     l=(linha*3+ruido*9)+0*corrida;const auto q=[&](float a,float e){return juce::uint8(juce::jlimit(0.f,255.f,a+l+veio*e));};d.setPixelColour(x,y,Colour(q(b.getRed(),58),q(b.getGreen(),26),q(b.getBlue(),84)));continue;}
    const auto q=[&](int a){return juce::uint8(juce::jlimit(0.f,255.f,a+l));};d.setPixelColour(x,y,Colour(q(b.getRed()),q(b.getGreen()),q(b.getBlue())));}}}
 Graphics g(im);g.addTransform(juce::AffineTransform::scale(escala));const float W=float(w),H=float(h),c=float(cabeca);
 if(cabeca>0){g.setColour(juce::Colours::white.withAlpha(.10f));g.fillRect(0.f,0.f,W,1.f);
  g.setGradientFill(ColourGradient(Colour(0xff050406),0,c-3,m.brilho.withAlpha(.55f),0,c+1,false));g.fillRect(0.f,c-3,W,4.f);}
 const juce::Rectangle<float> r(1.5f,c+2.f,W-3,H-c-3.5f);
 g.setColour(juce::Colours::black.withAlpha(.6f));g.drawRoundedRectangle(r,6,2.f);g.setColour(juce::Colours::white.withAlpha(.20f));g.drawRoundedRectangle(r.reduced(1.4f),5,1.f);
 for(float x:{11.f,W-11})for(float y:{c+12,H-11})analog::parafuso(g,x,y,5.f);
 return im;}
inline void backdrop(Graphics& g,Colour accent,float w,float h,int cabeca=58){
 (void)accent;const float escala=std::max(1.f,g.getInternalContext().getPhysicalPixelScaleFactor());
 g.drawImage(chassi(int(w),int(h),cabeca,escala),{0.f,0.f,w,h});
}
// Superficie. tone: 0 visor (vidro fume preto com sombra interna), 1 painel do chassi, 2 relevo.
inline void card(Graphics& g,juce::Rectangle<float> r,float rad=8,int tone=1,Colour tint=Colour()){
 auditoria::superficie(g,r);
 if(tone==0){
  if(r.getWidth()>=150&&r.getHeight()>=90){analog::moldura(g,r.reduced(5),rad);return;}
  g.setColour(tema::vazio);g.fillRoundedRectangle(r,rad);
  if(!tint.isTransparent()){g.setColour(tint.withAlpha(.10f));g.fillRoundedRectangle(r,rad);}
  // sombra interna curta no alto (vidro rebaixado) e brilho fino na borda de baixo
  g.setGradientFill(ColourGradient(juce::Colours::black.withAlpha(.55f),0,r.getY(),juce::Colours::black.withAlpha(0.f),0,r.getY()+std::min(10.f,r.getHeight()*.3f),false));
  g.fillRoundedRectangle(r.withHeight(std::min(10.f,r.getHeight()*.3f)+1),rad);
  g.setColour(Colour(0xff2a2438));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);
  g.setColour(juce::Colours::white.withAlpha(.05f));g.drawLine(r.getX()+rad,r.getBottom()-.5f,r.getRight()-rad,r.getBottom()-.5f,1.f);
  return;}
 const auto& mt=material();
 Colour top=tone==1?mt.painel.brighter(.06f):mt.painel.brighter(.35f),bottom=tone==1?mt.painel.darker(.45f):mt.painel.darker(.1f);
 if(!tint.isTransparent()){top=top.interpolatedWith(tint,.18f);bottom=bottom.interpolatedWith(tint,.12f);}
 g.setColour(juce::Colours::black.withAlpha(.35f));g.fillRoundedRectangle(r.translated(1.f,1.5f),rad); // sombra curta, baixo e direita
 g.setGradientFill(ColourGradient(top,r.getX(),r.getY(),bottom,r.getX()+r.getWidth()*.35f,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
 if(!economico()){g.setTiledImageFill(azulejo(),0,0,1.f);g.fillRoundedRectangle(r,rad);}
 g.setColour(edge.withAlpha(tone==1?.8f:1.f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);
 g.setColour(juce::Colours::white.withAlpha(tone==1?.045f:.07f));g.drawLine(r.getX()+rad,r.getY()+1.f,r.getRight()-rad,r.getY()+1.f,1.f);
}
inline void card(Graphics& g,juce::Rectangle<int> r,float rad=8,int tone=1,Colour tint=Colour()){card(g,r.toFloat(),rad,tone,tint);}
// Superficie de cor (o painel pede uma cor exata): mesma luz e borda, sem trocar o tom pedido.
inline void tinted(Graphics& g,juce::Rectangle<float> r,Colour c,float rad=8){
 if(c.getAlpha()==0)return;
 if(r.getWidth()>=14&&r.getHeight()>=14)auditoria::superficie(g,r);
 g.setGradientFill(ColourGradient(c.brighter(.05f),r.getX(),r.getY(),c.darker(.16f),r.getX()+r.getWidth()*.35f,r.getBottom(),false));g.fillRoundedRectangle(r,rad);
 if(r.getHeight()>6&&r.getWidth()>6){g.setColour(juce::Colours::white.withAlpha(.04f));g.drawRoundedRectangle(r.reduced(.5f),rad,1.f);}
}
// LED da tecla: faixa curta no alto. Apagado: vazado, com contorno. Aceso: violeta com halo curto.
inline void led(Graphics& g,juce::Rectangle<float> r,bool on){
 const float w=juce::jlimit(8.f,22.f,r.getWidth()*.22f),x=r.getCentreX()-w*.5f,y=r.getY()+3.f;
 if(r.getHeight()<20||r.getWidth()<34)return;
 if(on){if(!economico()){g.setColour(tema::ativo.withAlpha(.25f));g.fillRoundedRectangle(x-2,y-1.5f,w+4,5.f,2.5f);}
  g.setColour(tema::foco);g.fillRoundedRectangle(x,y,w,2.f,1.f);}
 else{g.setColour(tema::aro.withAlpha(.55f));g.drawRoundedRectangle(x,y,w,2.f,1.f,.8f);}
}
// Tecla. lit: rebaixada 1 px, face Ametista e LED aceso; apagada: relevo curto e LED vazado.
// O texto e desenhado pelo painel na mesma posicao: o deslocamento e so da face, a area de clique nao muda.
inline void button(Graphics& g,juce::Rectangle<float> r,Colour accent,bool lit,float rad=7){
 // v13: tecla fisica da familia analogica (bisel, sombra, face metalica; acesa, face violeta e borda LED)
 (void)accent;(void)rad;auditoria::superficie(g,r);analog::chip(g,r,lit);
}
// Para paineis que pintam tudo com uma so funcao de caixa: decide o estilo pela cor pedida.
// Cor de acento = tecla acesa; cor de painel = superficie; cor escura = visor; cor translucida ou caixa
// pequena (segmento de medidor) = preenchimento simples, como antes.
inline void boxAuto(Graphics& g,juce::Rectangle<int> r,Colour c,float rad,std::initializer_list<Colour> lit,Colour panelC,Colour darkC){
 const auto f=r.toFloat();
 if(!c.isOpaque()||r.getWidth()<14||r.getHeight()<14){g.setColour(c);g.fillRoundedRectangle(f,rad);return;}
 for(auto a:lit)if(c==a){button(g,f,c,true,rad);return;}
 if(c==panelC){card(g,f,rad,1);return;}
 if(c==darkC){card(g,f,rad,0);return;}
 tinted(g,f,c,rad);
}
// Texto sobre tecla acesa: sempre Perola (a face acesa e Ametista). Nunca texto branco sobre Violeta claro.
inline Colour onLit(Colour){return tema::texto;}
// Knob dos paineis que passam trilho e corpo: desde a 2.1 o corpo da familia ocupa a area toda (o arco do valor saiu,
// como nas telas de referencia), entao o knob fica cerca de um quarto maior no mesmo lugar.
inline void knob(Graphics& g,float x,float y,float track,float body,float a,Colour accent,float origin=0,float width=4){
 (void)body;(void)origin;(void)width;(void)accent;analog::knob(g,x,y,track+2,a);
}
// Medidor vertical em segmentos: violeta na regiao normal, ambar e coral no topo. level em 0..1.
inline void meter(Graphics& g,juce::Rectangle<float> r,float level,Colour low,Colour high,float hold=-1){
 (void)low;(void)high;level=juce::jlimit(0.f,1.f,level);
 g.setColour(tema::vazio);g.fillRoundedRectangle(r,2.5f);
 auto fill=r.withTop(r.getBottom()-r.getHeight()*level);
 ColourGradient cg(tema::erro,0,r.getY(),tema::marca,0,r.getBottom(),false);cg.addColour(.08,tema::aviso);cg.addColour(.2,tema::ativo);
 g.setGradientFill(cg);g.fillRoundedRectangle(fill,2.5f);
 for(float yy=r.getY()+4;yy<r.getBottom();yy+=4){g.setColour(tema::vazio.withAlpha(.6f));g.drawHorizontalLine(int(yy),r.getX(),r.getRight());}
 if(hold>=0){float hy=r.getBottom()-r.getHeight()*juce::jlimit(0.f,1.f,hold);g.setColour(tema::texto.withAlpha(.9f));g.fillRect(r.getX(),hy-1,r.getWidth(),2.f);}
}
}
