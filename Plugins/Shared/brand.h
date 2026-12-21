// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ui.h"
static void canvas(juce::Graphics& g,juce::Colour accent,int w,int h){
 using namespace juce;
 (void)sizeof(ColourGradient);prisma::ui::backdrop(g,accent,float(w),float(h));
}
static void prism(juce::Graphics& g,juce::Colour c,int x,int y,int w,const char* name){
 using namespace juce;
 Graphics::ScopedSaveState state(g);g.setOrigin(x,y);
 auto face=[&](std::initializer_list<float> xy,juce::Colour col){
 Path p;auto a=xy.begin();p.startNewSubPath(a[0],a[1]);for(a+=2;a!=xy.end();a+=2)p.lineTo(a[0],a[1]);p.closeSubPath();g.setColour(col);g.fillPath(p);};
 face({0,10,17,0,34,10,17,16},c.brighter(.44f));
 face({0,12,7,15,7,24,15.8f,29,15.8f,37,0,27},c);
 face({34,12,34,27,18,37,18,29,27,24,27,15},c.darker(.26f));
 face({9,16,16,19,16,26,9,22},c.darker(.4f));
 face({25,16,25,22,18,26,18,19},c.brighter(.45f));
 g.setFont(Font(11.8f,Font::bold).withExtraKerningFactor(.085f));g.setColour(c);g.drawFittedText("v" JucePlugin_VersionString,44,-1,w-44,15,Justification::centredLeft,1);
 g.setFont(Font(19.f,Font::bold));g.setColour(juce::Colour(0xfff5f6ff));g.drawFittedText(name,43,13,w-43,24,Justification::centredLeft,1,.73f);
}
// Texto com acento: String so aceita ASCII no construtor comum.
inline juce::String pt(const char* s){return juce::String::fromUTF8(s);}
