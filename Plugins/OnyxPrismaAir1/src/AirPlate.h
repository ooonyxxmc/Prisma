// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <juce_graphics/juce_graphics.h>
#include "auditoria.h"

namespace airplate {
using namespace juce;
using Rect = Rectangle<float>;
inline Colour c(unsigned rgb) { return Colour(0xff000000u | rgb); }
inline void ramp(Graphics& g, Rect r, unsigned a, unsigned b, float radius) {
    g.setGradientFill(ColourGradient(c(a),0,r.getY(),c(b),0,r.getBottom(),false));
    g.fillRoundedRectangle(r,radius);
}
inline void recess(Graphics& g, Rect r, bool pressed=false) {
    ramp(g,r.translated(0,1),0x372e36,0xfff7f0,6);
    ramp(g,r,0x050407,0x655a61,6);
    ramp(g,r.reduced(1.5f),pressed?0x74428a:0x433e44,0x070608,5);
    ramp(g,r.reduced(3),pressed?0x9642ca:0x0d0b10,pressed?0x762196:0x221e24,4);
}
inline void screw(Graphics& g,float x,float y,float radius) {
    auto r=Rect(2*radius,2*radius).withCentre({x,y});
    ramp(g,r.translated(0,1),0x211c20,0xfff6eb,radius);
    ramp(g,r,0x171317,0x40393a,radius);
    ramp(g,r.reduced(radius*.18f),0xfff9e8,0x423b3d,radius*.8f);
    g.setColour(c(0x151316));g.fillEllipse(r.reduced(radius*.32f));
    g.setColour(c(0x696168));g.drawLine(x-radius*.36f,y+radius*.36f,x+radius*.36f,y-radius*.36f,1);
}
inline float angle(float t) { return (t-.5f)*MathConstants<float>::pi*1.5f; }
inline void pointer(Graphics& g,float x,float y,float radius,float t) {
    Graphics::ScopedSaveState save(g);
    g.addTransform(AffineTransform::rotation(angle(t)).translated(x,y));
    const float w=radius>60?9.f:6.f;
    Rect slot(-w*.5f,-radius*.99f,w,radius*.48f);
    g.setColour(c(0x140d19));g.fillRoundedRectangle(slot.expanded(1),w*.5f);
    for(int i=6;i>0;--i){
        g.setColour(c(0xcd44ff).withAlpha(.085f));
        g.fillRoundedRectangle(slot.expanded(float(i)),w*.5f+i);
    }
    ramp(g,slot,0xee98ff,0x9320c5,w*.5f);
    g.setColour(c(0xffeeff));g.fillRoundedRectangle(slot.reduced(w*.31f,2),2);
}
// A usinagem, as sombras e os reflexos permanecem fixos sob a luz do painel.
struct Plate {
    Image normal;
    Image image{Image::RGB,1920,860,false};
    static Colour metal(float l,float violet=0) {
        auto ch=[](float v){return (uint8)jlimit(0,255,int(v));};
        return Colour(ch(l+3+violet*.62f),ch(l-2-violet*.29f),ch(l+violet));
    }
    void dial(Graphics& g,float x,float y,float radius) {
        bool small=radius<60;
        for(int i=0;i<=32;++i){
            float a=angle(i/32.f),len=(i%4?10.f:16.f)*(small?.56f:1);
            float start=radius+(small?6:10);
            Point<float> v(std::sin(a),-std::cos(a)),o(x,y);
            auto p=o+v*start,q=o+v*(start+len);
            float w=small?2.f:3.5f;
            g.setColour(c(0x73696a));g.drawLine({p.translated(.4f,.9f),q.translated(.4f,.9f)},w+1);
            g.setColour(c(0xfff8e1));g.drawLine({p,q},w);
        }
        for(int i=18;i>0;--i){
            float r=radius+i*.59f;
            g.setColour(Colours::black.withAlpha(.043f));
            g.fillEllipse(x-r,y-r+radius*.09f,2*r,2*r);
        }
        Image::BitmapData data(image,Image::BitmapData::readWrite);
        const int n=int(radius*2);
        for(int j=-n;j<=n;j++)for(int i=-n;i<=n;i++){
            float r=std::sqrt(float(i*i+j*j))/n;
            if(r>1)continue;
            float a=std::atan2(float(j),float(i)), light=-std::sin(a+.28f);
            float cut=std::max(0.f,std::cos(12*a)*.61f+.39f);
            float edge=.98f-.104f*cut;
            float l=0,v=0;
            if(r<.788f){
                float shine=std::pow(std::abs(std::sin(a+.055f)),12.f);
                float streak=std::pow(std::abs(std::cos(a-.39f)),38.f);
                float turn=std::sin(r*radius*3.6f)*6+std::sin(r*radius*2.2f)*3;
                l=128+93*shine+17*std::cos(6*a+.7f)+21*light*r+turn+22*(1-r);
                v=std::min(1.f,r*3)*(48*streak+51*std::pow(std::max(0.f,std::cos(a-2.48f)),24.f));
                if(r>.75f)l-=24;
            } else if(r<.803f)l=176+73*light;
            else if(r<.825f)l=18-14*light;
            else if(r<edge-.014f)l=29+light*12+9*std::cos(12*a)+37*std::pow(std::abs(std::sin(a+.3f)),26.f);
            else if(r<edge)l=108+light*83+28*std::sin(12*a);
            else if(r<.983f)l=16+cut*(14+13*light);
            else l=70+light*67;
            data.setPixelColour(int(2*x)+i,int(2*y)+j,metal(l,v));
        }
    }
    Plate(){
        {
            Image::BitmapData data(image,Image::BitmapData::writeOnly);
            Random grain(7821);
            for(int y=0;y<860;++y){
                float row=grain.nextFloat()-.5f;
                for(int x=0;x<1920;++x){
                    float noise=grain.nextFloat()-.5f;
                    float l=y<116?24-y*.095f+row*6+noise*5:
                        224-(y-116)*.056f-14*std::abs(x-900)/960.f+noise*22+row*2;
                    data.setPixelColour(x,y,metal(l,y<116?0.f:5.f));
                }
            }
        }
        Graphics g(image);g.addTransform(AffineTransform::scale(2));
        ramp(g,{0,54,960,5},0x09080a,0xfff6f7,0);
        g.setColour(c(0x84787f));g.drawRoundedRectangle(2,61,956,367,6,2);
        g.setColour(c(0xfff6fd));g.drawRoundedRectangle(4,63,952,363,5,1);
        for(float x:{330.f,531.f,787.f}){
            g.setColour(c(0x736970));g.fillRect(x,98.f,1.f,300.f);
            g.setColour(c(0xfff9fa));g.fillRect(x+1,98.f,1.f,300.f);
        }
        for(float x:{22.f,938.f})for(float y:{82.f,407.f})screw(g,x,y,8);
        screw(g,22,28,8);
        dial(g,182,235,99);dial(g,650,235,99);dial(g,870,231,50);
        normal=image.rescaled(960,430,Graphics::highResamplingQuality);
    }
};
}
