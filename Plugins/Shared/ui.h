// SPDX-License-Identifier: GPL-3.0-only
// Sistema visual comum dos Prisma (tema v10.2, preto e roxo do OnyxMC): chassi, superficies, teclas, knobs e medidores.
// So desenho: nada aqui le ou grava parametro, e nada roda na thread de audio.
// A geometria (onde se clica) continua em cada painel; estas funcoes so pintam dentro do retangulo dado.
// Luz difusa do alto a esquerda, sombras curtas para baixo e para a direita, texturas fixas (sem animacao).
#pragma once
#include "tema.h"
#include "auditoria.h"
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
  case 0x50724d44:return Material{Colour(0xff2e2860),Colour(0xff0e0c22),Colour(0xff272250),Colour(0xffa9b4ff),0}; // Delay: indigo escovado
  case 0x50724d45:return Material{Colour(0xff2a2d33),Colour(0xff111317),Colour(0xff24272d),Colour(0xffb8c0cc),1}; // Reverb: ardosia
  case 0x50724d46:return Material{Colour(0xff26303d),Colour(0xff0d1118),Colour(0xff222b37),Colour(0xffaecbe6),0}; // Clip: aco azulado
  case 0x50724d47:return Material{Colour(0xff17171c),Colour(0xff050507),Colour(0xff141418),Colour(0xffd8d8e4),2}; // Limit: preto polido
  case 0x50724d41:return Material{Colour(0xff4a4c54),Colour(0xff23242a),Colour(0xff3d3f47),Colour(0xffeef0f6),3}; // Air: titanio acetinado
  case 0x50724d42:return Material{Colour(0xff26262b),Colour(0xff111114),Colour(0xff1f1f24),Colour(0xffd8d8e0),3}; // De-Esser: aluminio preto (o seletor e o violeta do tema)
  case 0x50724d43:return Material{Colour(0xff3a2240),Colour(0xff120a16),Colour(0xff311c38),Colour(0xffd6b48a),0}; // Saturation / Tape: ameixa sobre grafite, como a referencia
  case 0x4f495431:return Material{Colour(0xff2a1a40),Colour(0xff0f0a18),Colour(0xff24173a),Colour(0xffdf91ff),0}; // Autotune: violeta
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

// Escovado horizontal fino, gerado uma vez por tamanho e guardado: a pintura so copia a imagem.
inline juce::Image escovado(int w,int h){
 static juce::Image cache;static int cw=-1,ch=-1;
 if(w<=0||h<=0)return {};
 if(cache.isValid()&&cw==w&&ch==h)return cache;
 cache=juce::Image(juce::Image::ARGB,w,h,true);cw=w;ch=h;
 juce::Image::BitmapData d(cache,juce::Image::BitmapData::writeOnly);
 juce::uint32 s=0x9e3779b9u; // semente fixa: a textura e sempre a mesma
 for(int y=0;y<h;y++){
  s=s*1664525u+1013904223u;const float row=float((s>>8)&0xffff)/65535.f;
  float run=0;
  for(int x=0;x<w;x++){
   if((x&15)==0){s=s*1664525u+1013904223u;run=float((s>>8)&0xff)/255.f;}
   const float v=(row*.7f+run*.3f-.5f)*2.f; // -1..1
   const float a=std::abs(v)*tema::material::grao*255.f;
   d.setPixelColour(x,y,(v>0?juce::Colours::white:juce::Colours::black).withAlpha(juce::uint8(juce::jlimit(0.f,255.f,a))));
  }}
 return cache;}

// Chassi: aluminio preto anodizado, escovado, luz do alto a esquerda e chanfro discreto na borda.
// accent so tinge a linha fina do topo (a cor do produto e a mesma em todos os modos).
inline void backdrop(Graphics& g,Colour accent,float w,float h){
 const auto& m=material();
 g.setColour(tema::vazio);g.fillAll();
 g.setGradientFill(ColourGradient(m.alto,0,0,m.baixo,w*.8f,h,false));g.fillRect(0.f,0.f,w,h);
 if(!economico()){g.drawImageAt(escovado(int(w),int(h)),0,0);
  if(m.textura==2){g.setGradientFill(ColourGradient(juce::Colours::white.withAlpha(.07f),0,0,juce::Colours::transparentWhite,w*.45f,h*.5f,false));g.fillRect(0.f,0.f,w,h);}
  for(auto q:{juce::Point<float>(9,9),{w-9,9},{9,h-9},{w-9,h-9}})analog::parafuso(g,q.x,q.y,4.f);}
 // chanfro: luz em cima e a esquerda, sombra embaixo e a direita
 g.setColour(juce::Colours::white.withAlpha(.07f));g.fillRect(0.f,0.f,w,1.f);g.fillRect(0.f,0.f,1.f,h);
 g.setColour(juce::Colours::black.withAlpha(.55f));g.fillRect(0.f,h-1.f,w,1.f);g.fillRect(w-1.f,0.f,1.f,h);
 g.setGradientFill(ColourGradient(accent.withAlpha(.85f),0,0,accent.withAlpha(0.f),w*.6f,0,false));g.fillRect(1.f,1.f,w-2,1.f);
}
// Superficie. tone: 0 visor (vidro fume preto com sombra interna), 1 painel do chassi, 2 relevo.
inline void card(Graphics& g,juce::Rectangle<float> r,float rad=8,int tone=1,Colour tint=Colour()){
 auditoria::superficie(g,r);
 if(tone==0){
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
// Knob fisico. a em 0..1; origin: de onde o arco parte (0 normal, .5 bipolar). Giro de 270 graus.
// Base rebaixada, escala gravada fixa, arco violeta, aro de titanio escuro, face acetinada com sulcos
// concentricos, reflexo parado no alto a esquerda e ponteiro lavanda: so o ponteiro e o arco se movem.
inline void knob(Graphics& g,float x,float y,float track,float body,float a,Colour accent,float origin=0,float width=4){
 // v13: trilho e arco do valor como antes (cor do canal), corpo de aluminio torneado da familia analogica em cache
 // por raio e escala fisica, e ponteiro LED violeta. So o arco e o ponteiro mudam de um quadro para outro.
 auditoria::controle(g,{x-track,y-track,2*track,2*track},true);
 using juce::PathStrokeType;constexpr float from=-2.35619449f,span=4.71238898f;a=juce::jlimit(0.f,1.f,a);
 auto arc=[&](float r,float a0,float a1,Colour c,float w){if(std::abs(a1-a0)<1e-4f)return;Path t;t.addCentredArc(x,y,r,r,0,from+span*std::min(a0,a1),from+span*std::max(a0,a1),true);g.setColour(c);g.strokePath(t,PathStrokeType(w,PathStrokeType::curved,PathStrokeType::rounded));};
 arc(track,0,1,tema::vazio,width+3);arc(track,0,1,Colour(0xff2e2840),width);
 const Colour arco=accent==tema::foco?tema::ativo:accent;
 if(!economico())arc(track,origin,a,arco.withAlpha(.18f),width+4);
 arc(track,origin,a,arco,width);
 const float r=std::min(body+2.f,track-width*.5f-1.f),escala=std::max(1.f,g.getInternalContext().getPhysicalPixelScaleFactor());
 const auto im=analog::detalhe::corpo(r,escala);const float lado=im.getWidth()/escala;
 g.drawImage(im,{x-lado*.5f,y-lado*.5f,lado,lado});
 const float ang=from+span*a;const juce::Point<float> c(x,y);auto at=[&](float k){return c.getPointOnCircumference(k*r,ang);};
 g.setColour(Colour(0xff190f20));g.drawLine({at(.30f),at(.77f)},std::max(3.f,r*.124f));
 g.setColour(analog::cor::led);g.drawLine({at(.36f),at(.75f)},std::max(1.6f,r*.066f));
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
