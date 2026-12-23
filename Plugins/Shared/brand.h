// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ui.h"
static void canvas(juce::Graphics& g,juce::Colour accent,int w,int h){
 (void)accent;prisma::ui::backdrop(g,prisma::tema::ativo,float(w),float(h));
}
// Cabecalho: triangulo Prisma, "PRISMA" e o nome do produto. A assinatura OnyxMC nao vira segundo titulo.
// name vem no formato antigo ("PRISMA    DELAY"): a primeira palavra e a marca, o resto e o produto.
static void prism(juce::Graphics& g,juce::Colour c,int x,int y,int w,const char* name){
 using namespace juce;namespace t=prisma::tema;(void)c;
 Graphics::ScopedSaveState state(g);g.setOrigin(x,y);
 // triangulo violeta com o recorte escuro na base direita (prancha v10.2)
 {Path p;p.startNewSubPath(17,1);p.lineTo(34,35);p.lineTo(0,35);p.closeSubPath();
  g.setGradientFill(ColourGradient(t::foco,6,4,t::ativo.darker(.15f),28,35,false));g.fillPath(p);
  Path cut;cut.startNewSubPath(17,19);cut.lineTo(25.5f,35.5f);cut.lineTo(14,35.5f);cut.lineTo(20.2f,29.5f);cut.closeSubPath();
  g.setColour(t::vazio);g.fillPath(cut);}
 String s=String::fromUTF8(name).trim();const String brand=s.upToFirstOccurrenceOf(" ",false,false),product=s.fromFirstOccurrenceOf(" ",false,false).trim();
 g.setFont(Font(11.f).withExtraKerningFactor(.06f));g.setColour(t::legenda);prisma::ui::texto(g,String("v" JucePlugin_VersionString),Rectangle<int>(44,-1,w-44,14),Justification::centredLeft,t::legenda,.9f);
 // marca e produto cabem juntos: se faltar espaco, os dois encolhem na mesma proporcao (nunca "..")
 Font big(19.f,Font::bold);big=big.withExtraKerningFactor(.16f);Font f2(17.f);f2=f2.withExtraKerningFactor(.08f);
 const float need=float(big.getStringWidth(brand)+(product.isNotEmpty()?10+f2.getStringWidth(product):0)),k=juce::jlimit(.55f,1.f,float(w-44)/std::max(1.f,need));
 big=big.withHeight(19.f*k);f2=f2.withHeight(17.f*k);
 g.setFont(big);g.setColour(t::texto);const int bw=big.getStringWidth(brand)+2;prisma::ui::texto(g,brand,Rectangle<int>(43,13,bw,24),Justification::centredLeft,t::texto);
 if(product.isNotEmpty()){g.setFont(f2);g.setColour(t::foco);prisma::ui::texto(g,product,Rectangle<int>(43+bw+int(10*k),14,std::max(10,w-43-bw-int(10*k)),23),Justification::centredLeft,t::foco,.9f);}
}
// Texto com acento: String so aceita ASCII no construtor comum.
inline juce::String pt(const char* s){return juce::String::fromUTF8(s);}
