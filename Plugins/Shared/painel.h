// SPDX-License-Identifier: GPL-3.0-only
// Interacao comum dos Prisma: dicas, menu de controle, presets por finalidade, comparacao A/B e medidores em dB.
// Tudo roda na thread da interface. Parametros so mudam por setValueNotifyingHost com gesto, como um arraste:
// o host grava a automacao normalmente e o estado salvo continua o mesmo formato.
#pragma once
#include "ui.h"
#include <functional>
#include <vector>
namespace prisma::ui {
using juce::String;

// ---------- Dicas ----------
// O painel informa, a cada movimento do mouse, o texto da area sob o cursor. A dica aparece depois de 600 ms parado.
// Formato do texto: primeira linha e o titulo; as seguintes, a explicacao.
struct Hint{
 juce::Point<int> at{-1,-1};juce::uint32 since=0;String text;
 void move(juce::Point<int> p,const String& t){if(t!=text||p.getDistanceFrom(at)>6)since=juce::Time::getMillisecondCounter();text=t;at=p;}
 void clear(){text={};}
 bool ready()const{return text.isNotEmpty()&&juce::Time::getMillisecondCounter()-since>600;}
};
inline void drawHint(Graphics& g,const Hint& h,juce::Rectangle<int> bounds,Colour accent){
 if(!h.ready())return;
 const String title=h.text.upToFirstOccurrenceOf("\n",false,false),body=h.text.fromFirstOccurrenceOf("\n",false,false);
 juce::AttributedString s;s.setWordWrap(juce::AttributedString::byWord);
 s.append(title,juce::Font(14.5f,juce::Font::bold),ink);
 if(body.isNotEmpty())s.append("\n"+body,juce::Font(13.5f),dim);
 juce::TextLayout t;t.createLayout(s,300);
 const float w=std::min(300.f,t.getWidth())+22,hh=t.getHeight()+16;
 float x=float(h.at.x+16),y=float(h.at.y+20);
 if(x+w>bounds.getRight()-6)x=float(h.at.x)-w-10;if(y+hh>bounds.getBottom()-6)y=float(h.at.y)-hh-10;
 x=std::max(x,float(bounds.getX()+6));y=std::max(y,float(bounds.getY()+6));
 const juce::Rectangle<float> r(x,y,w,hh);
 g.setColour(juce::Colours::black.withAlpha(.45f));g.fillRoundedRectangle(r.translated(0,3),7);
 g.setColour(tema::chassi.withAlpha(.97f));g.fillRoundedRectangle(r,7);
 g.setColour(tema::aro.withAlpha(.8f));g.drawRoundedRectangle(r.reduced(.5f),7,1.f);g.setColour(tema::ativo);
 g.fillRect(r.getX()+1,r.getY()+7,2.f,r.getHeight()-14);
 t.draw(g,r.reduced(11,8));
}
// Linha final comum das dicas de controle.
inline String usage(bool type=true){return type?String::fromUTF8("Arraste: ajusta  ·  Shift: fino  ·  Duplo clique: padrão  ·  Clique no valor ou botão direito: digitar"):String::fromUTF8("Clique: alterna  ·  Botão direito: opções");}

// ---------- Valores de todos os parametros ----------
inline std::vector<float> snapshot(juce::AudioProcessor& p){std::vector<float> v;for(auto*a:p.getParameters())v.push_back(a->getValue());return v;}
inline void set(juce::AudioProcessorParameter* a,float norm){norm=juce::jlimit(0.f,1.f,norm);if(a->getValue()==norm)return;a->beginChangeGesture();a->setValueNotifyingHost(norm);a->endChangeGesture();}
inline void applyValues(juce::AudioProcessor& p,const std::vector<float>& v){auto& ps=p.getParameters();for(int i=0;i<std::min(ps.size(),int(v.size()));i++)set(ps[i],v[size_t(i)]);}

// ---------- Presets por finalidade ----------
// Um preset parte do padrao de fabrica e muda so os parametros listados (indice, valor real).
// Sao sugestoes de ponto de partida: nao mudam o padrao de instancia nova nem o programa "Padrao" do host.
struct Preset{const char* group;const char* name;const char* note;std::vector<std::pair<int,float>> set;};
inline const char* const groups[]={"Produção","Mixagem","Masterização"};
// lookup: para plugins cujo indice do preset nao e a posicao na lista do host (o Clip so registra parte dos parametros).
using Lookup=std::function<juce::AudioProcessorParameter*(int)>;
// keep: parte dos valores atuais em vez do padrao (o Autotune preserva tom, escala e notas do usuario).
inline void applyPreset(juce::AudioProcessor& p,const Preset* preset,const Lookup& lookup={},bool keep=false){
 auto& ps=p.getParameters();std::vector<float> v;for(auto*a:ps)v.push_back(keep&&preset?a->getValue():a->getDefaultValue());
 if(preset)for(auto [i,x]:preset->set){juce::AudioProcessorParameter* a=lookup?lookup(i):i>=0&&i<ps.size()?ps[i]:nullptr;
  const int at=a?a->getParameterIndex():-1;if(at>=0&&at<int(v.size()))if(auto*r=dynamic_cast<juce::RangedAudioParameter*>(a))v[size_t(at)]=r->convertTo0to1(r->getNormalisableRange().snapToLegalValue(x));}
 applyValues(p,v);}
// Projeto salvo antes da 2.2 abre com o parametro Voicing em Legacy; o menu de presets oferece o som novo.
inline juce::AudioProcessorParameter* somAntigo(juce::AudioProcessor& p){for(auto* a:p.getParameters())if(a->getName(20)=="Voicing"&&a->getValue()<.5f)return a;return nullptr;}
struct Presets{
 std::vector<float> undo;String current;Lookup lookup;bool keep=false;
 // Menu: um submenu por finalidade, desfazer e padrao de fabrica. after() roda depois de aplicar (para o painel se ajustar).
 void menu(juce::Component* owner,juce::AudioProcessor& p,const std::vector<Preset>& list,std::function<void()> after={}){
  juce::PopupMenu m;m.addSectionHeader(String::fromUTF8("Presets  ·  ponto de partida"));
  for(int gi=0;gi<3;gi++){juce::PopupMenu sub;for(size_t k=0;k<list.size();k++)if(String::fromUTF8(list[k].group)==String::fromUTF8(groups[gi]))
   sub.addItem(int(k)+1,String::fromUTF8(list[k].name)+String::fromUTF8("  —  ")+String::fromUTF8(list[k].note),true,current==String::fromUTF8(list[k].name));
   if(sub.getNumItems())m.addSubMenu(String::fromUTF8(groups[gi]),sub);}
  m.addSeparator();
  m.addItem(9001,String::fromUTF8("Desfazer preset (volta ao som anterior)"),!undo.empty());
  m.addItem(9002,String::fromUTF8("Padrão de fábrica"));
  auto* antigo=somAntigo(p);if(antigo)m.addItem(9003,String::fromUTF8("Projeto antigo: usar o som 2.2"));
  m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(owner).withMousePosition(),[s=juce::Component::SafePointer<juce::Component>(owner),this,&p,&list,after](int r){
   if(!s||!r)return;
   if(r==9003){undo=snapshot(p);if(auto* v=somAntigo(p)){v->beginChangeGesture();v->setValueNotifyingHost(1);v->endChangeGesture();}}else if(r==9001)revert(p);else pick(p,r==9002?nullptr:&list[size_t(r-1)]);
   if(after)after();s->repaint();});}
 // nullptr = padrao de fabrica. Guarda o som atual para desfazer.
 void pick(juce::AudioProcessor& p,const Preset* pr){undo=snapshot(p);applyPreset(p,pr,lookup,keep);current=pr?String::fromUTF8(pr->name):String();}
 // Desfazer duas vezes volta ao preset: o desfazer troca os dois lados.
 void revert(juce::AudioProcessor& p){if(undo.empty())return;auto u=undo;undo=snapshot(p);applyValues(p,u);current={};}
 String label()const{return current.isEmpty()?String("PRESETS"):current;}
};

// ---------- Comparacao A/B ----------
// Guarda o outro lado; alternar troca os valores de todos os parametros (com gesto, como um ajuste manual).
struct AB{
 std::vector<float> other;bool onB=false;
 void toggle(juce::AudioProcessor& p){auto now=snapshot(p);if(other.empty())other=now;applyValues(p,other);other=now;onB=!onB;}
 void copy(juce::AudioProcessor& p){other=snapshot(p);} // o outro lado fica igual ao atual
};

// ---------- Menu de um controle (botao direito) ----------
inline void controlMenu(juce::Component* owner,juce::AudioProcessorParameter* a,std::function<void()> type){
 juce::PopupMenu m;m.addSectionHeader(a->getName(40)+"   "+a->getCurrentValueAsText());
 m.addItem(1,String::fromUTF8("Digitar valor…"),bool(type));
 m.addItem(2,String::fromUTF8("Voltar ao padrão (")+a->getText(a->getDefaultValue(),12)+")");
 m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(owner).withMousePosition(),[s=juce::Component::SafePointer<juce::Component>(owner),a,type](int r){
  if(!s)return;if(r==1&&type)type();if(r==2)set(a,a->getDefaultValue());s->repaint();});}

// ---------- Medidores em dB ----------
// Pico com retencao: segura 1,5 s e cai 15 dB/s. Valores em dB.
struct Hold{float v=-120;juce::uint32 t=0;
 float update(float db){const auto now=juce::Time::getMillisecondCounter();if(db>=v){v=db;t=now;}else if(now-t>1500)v=std::max(db,v-15.f*float(now-t-1500)/1000.f),t=now-1500;return v;}};
inline float toDb(float gain){return gain>1e-6f?20*std::log10(gain):-120.f;}
// Barra horizontal com escala em dB.
// Nivel: db de floor ate top (0 dB = limite digital); violeta, ambar acima de -6 dB, coral acima de -0,5 dB.
// reduction: db e a reducao em dB (>= 0), de 0 ate range; cresce da esquerda, na cor do acento.
inline void meterBar(Graphics& g,juce::Rectangle<float> r,float db,float hold,Colour accent,bool reduction=false,float range=48,bool labels=true){
 db=auditoria::medidor(r,db,reduction);
 auto bar=labels?r.withTrimmedBottom(12):r;
 const float floor=-range;auto pos=[&](float d){return reduction?juce::jlimit(0.f,1.f,d/range):juce::jlimit(0.f,1.f,(d-floor)/-floor);};
 g.setColour(tema::vazio);g.fillRoundedRectangle(bar,3);
 const float a=pos(db),w=bar.getWidth();
 if(a>0){
  auto f=bar.withWidth(w*a).reduced(0,1.5f).translated(0,0);
  if(reduction){g.setGradientFill(ColourGradient(accent.brighter(.15f),bar.getX(),0,accent.darker(.25f),bar.getX()+w,0,false));}
  else{ColourGradient cg(tema::marca,bar.getX(),0,tema::erro,bar.getRight(),0,false);
   cg.addColour(pos(-6),tema::ativo);cg.addColour(std::min(.999f,pos(-6)+.02f),tema::aviso);cg.addColour(std::min(.9995f,pos(-.5f)),tema::aviso);g.setGradientFill(cg);}
  g.fillRoundedRectangle(f.withX(bar.getX()+1).withWidth(std::max(0.f,w*a-2)),2);}
 // segmentos finos, como medidor de hardware
 g.setColour(tema::vazio.withAlpha(.6f));for(float x=bar.getX()+4;x<bar.getRight();x+=4)g.drawVerticalLine(int(x),bar.getY(),bar.getBottom());
 if(hold>(reduction?0.05f:floor)){const float hx=bar.getX()+w*pos(hold);g.setColour(reduction?accent.brighter(.4f):hold>-.5f?tema::erro:ink);g.fillRect(hx-1,bar.getY(),2.f,bar.getHeight());}
 if(!labels)return;
 g.setFont(juce::Font(10.5f));
 const float marks[]={0,3,6,12,18,24,36,48,60};
 for(float m:marks){if(m>range+.01f)break;const float d=reduction?m:-m;const float x=bar.getX()+w*pos(d);
  if(!reduction&&m==3&&range>30)continue;
  g.setColour(muted);g.drawVerticalLine(int(x),bar.getBottom(),bar.getBottom()+3);
  const String t=reduction?String(int(m)):(m==0?String("0"):String("-")+String(int(m)));
  g.setColour(dim);texto(g,t,juce::Rectangle<float>(x-14,bar.getBottom()+2,28,10),juce::Justification::centred,dim);}
}
// Leitura numerica de dB: "-12.3" ou "--" abaixo do piso.
inline String dbText(float db,float floor=-90){return db<=floor?String("--"):String(db,1);}

// ---------- Cabecalho da familia ----------
// Tecla de presets com o nome atual e a dupla A/B, iguais em todos os paineis. Fonte e cores num lugar so.
inline void rotulo(Graphics& g,const String& s,juce::Rectangle<int> r,float h,Colour c,float espaco=0,juce::Justification j=juce::Justification::centred,float minimo=.8f){
 g.setColour(c);g.setFont(juce::Font(h,juce::Font::bold).withExtraKerningFactor(espaco));texto(g,s,r,j,c,minimo);}
inline void tecla(Graphics& g,juce::Rectangle<int> r,const String& s,bool acesa,float h=15,float espaco=0){
 analog::chip(g,r.toFloat(),acesa);rotulo(g,s,r.reduced(5,0),h,acesa?juce::Colours::white:tema::texto,espaco);}
inline void topo(Graphics& g,juce::Rectangle<int> preset,const String& atual,juce::Rectangle<int> a,juce::Rectangle<int> b,bool onB){
 analog::chip(g,preset.toFloat(),false);rotulo(g,atual.isEmpty()?String("PRESETS"):atual,preset.withTrimmedRight(26).withTrimmedLeft(10),15,atual.isEmpty()?tema::texto:tema::ativo.brighter(.45f));
 const float x=float(preset.getRight()-20),y=float(preset.getCentreY());juce::Path p;p.addTriangle(x-6,y-3,x+6,y-3,x,y+4);g.setColour(tema::texto);g.fillPath(p);
 tecla(g,a,"A",!onB);tecla(g,b,"B",onB);}
// Knob com nome em cima e campo de valor embaixo: a peca padrao dos paineis. nome e campo sao opcionais (area vazia).
inline void peca(Graphics& g,juce::Rectangle<int> nome,const String& s,float x,float y,float r,float a,juce::Rectangle<int> campo,const String& valor,float h=15,bool ativo=true){
 if(!nome.isEmpty())rotulo(g,s,nome,h,tema::texto,.05f);
 analog::knob(g,x,y,r,a,ativo);
 if(!campo.isEmpty()){analog::campo(g,campo.toFloat());rotulo(g,valor,campo.reduced(campo.getWidth()>=100?17:4,0),h,tema::ativo.brighter(.45f));}}

// ---------- Arraste ----------
// Barra horizontal segue o mouse na horizontal (direita sobe, esquerda desce); knob e numero sobem com o mouse para cima.
// curso: pixels para ir de 0 a 1. Shift: ajuste fino, sete vezes mais lento.
inline float arraste(const juce::MouseEvent& e,float inicio,bool horizontal,float curso){
 const float d=horizontal?float(e.getDistanceFromDragStartX()):-float(e.getDistanceFromDragStartY());
 return juce::jlimit(0.f,1.f,inicio+d/(curso*(e.mods.isShiftDown()?7.f:1.f)));}

// ---------- Janela que cresce pelo canto ----------
// O painel continua no tamanho de projeto e a janela aplica a escala: desenho, clique e campos de texto crescem juntos.
// O ultimo tamanho vale enquanto a instancia existir (largura guardada no processador).
// Abre a 130% do desenho, sem passar de 88% da tela (o host ainda precisa da sua propria barra).
inline int inicial(int w,int h){double e=1.3;if(auto* d=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()){const auto a=d->userArea;if(!a.isEmpty())e=std::min({e,.88*a.getWidth()/w,.82*a.getHeight()/h});}return juce::roundToInt(w*std::max(.75,e));}
struct Janela:juce::AudioProcessorEditor{
 std::unique_ptr<juce::AudioProcessorEditor> dentro;const int w,h;int& largura;
 Janela(juce::AudioProcessor& p,juce::AudioProcessorEditor* painel,int& larguraGuardada):AudioProcessorEditor(p),dentro(painel),w(painel->getWidth()),h(painel->getHeight()),largura(larguraGuardada){
  addAndMakeVisible(*dentro);setResizable(true,true);const int m=juce::roundToInt(w*.75f);setResizeLimits(m,juce::roundToInt(double(m)*h/w),2*w,2*h);getConstrainer()->setFixedAspectRatio(double(w)/h);
  const int q=largura>0?juce::jlimit(m,2*w,largura):juce::jlimit(m,2*w,inicial(w,h));setSize(q,juce::roundToInt(double(q)*h/w));}
 void resized()override{largura=getWidth();dentro->setTransform(juce::AffineTransform::scale(getWidth()/float(w),getHeight()/float(h)));}
};
}
