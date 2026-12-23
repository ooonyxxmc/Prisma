// SPDX-License-Identifier: GPL-3.0-only
// Registro de desenho para a auditoria visual dos previews: textos (conteudo, area, fonte e cor) e controles
// desenhados (teclas e knobs). Desligado no plugin: cada chamada custa uma leitura de bool na thread da interface.
// Nada aqui muda o que e desenhado.
#pragma once
#include <vector>
namespace prisma::auditoria {
struct Texto{juce::String s;juce::Rectangle<float> r;juce::Font f;juce::Colour cor;float minimo;int just;
 juce::Rectangle<float> clip;float escala;};
struct Controle{juce::Rectangle<float> r;bool knob,aceso;juce::Rectangle<float> clip;float escala;};
// Superficie: moldura, visor, campo de valor ou tecla. A auditoria de contencao exige que cada peca caiba,
// com margem, na menor superficie que contem o seu centro, e que nenhuma atravesse uma borda.
struct Superficie{juce::Rectangle<float> r;juce::Rectangle<float> clip;float escala;bool camada=false;};
// Medidor: o valor que a barra desenha, em dB. Nivel (pico em dBFS) ou reducao (dB a menos). A auditoria de medidor
// compara o nivel com o pico real do audio que passou.
struct Medidor{juce::Rectangle<float> r;float db;bool reducao;};
struct Registro{bool ligado=false;int camada=0;std::vector<Texto> textos;std::vector<Controle> controles;std::vector<Superficie> superficies;std::vector<Medidor> medidores;
 void limpar(){textos.clear();controles.clear();superficies.clear();medidores.clear();}};
inline Registro& reg(){static Registro r;return r;}
// Defeito plantado (so nos previews, para provar que a auditoria reprova): PRISMA_PLANTAR_DESENHO =
// corte | sobreposicao | contraste | clique | contencao | camada | borda | alinhamento | medidor. No plugin o registro fica desligado e isto nunca e lido.
inline const juce::String& plantado(){static const juce::String p=juce::SystemStats::getEnvironmentVariable("PRISMA_PLANTAR_DESENHO",{});return p;}
inline void superficie(juce::Graphics& g,juce::Rectangle<float> r){auto& R=reg();if(!R.ligado)return;
 // Contado em cada captura (pelo proprio registro), nunca por contador estatico: a auditoria abre varias telas e
 // um defeito que so aparece na primeira passaria despercebido nas outras.
 int camadas=0;for(auto& s:R.superficies)camadas+=s.camada;
 if(plantado()=="contencao"&&R.superficies.size()==2)r=r.translated(r.getWidth()*.5f,0);   // a terceira superficie sai da moldura
 if(plantado()=="camada"&&R.camada>0&&camadas==0)r=r.translated(0,-r.getHeight()*.5f);       // a primeira tecla da camada sobe para fora da moldura (o teclado fica no pe da janela)
 if(plantado()=="borda"&&R.superficies.empty())r=r.withPosition(-3,r.getY());                // a primeira superficie passa 3 px da janela
 if(plantado()=="alinhamento"&&r.getHeight()<=32&&r.getWidth()<=140)r=r.translated(4,0);       // campos de valor 4 px fora do centro do knob
 R.superficies.push_back({r,g.getClipBounds().toFloat(),g.getInternalContext().getPhysicalPixelScaleFactor(),R.camada>0});}
// Camada intencional (teclado com teclas pretas sobre as brancas): as superficies desenhadas dentro do escopo podem
// se sobrepor entre si; continuam obrigadas a ficar na janela e na moldura de fora.
struct Camada{Camada(){reg().camada++;}~Camada(){reg().camada--;}};
// Chamado por quem desenha um medidor, com o valor que vai desenhar; devolve o valor a desenhar (o defeito plantado
// "medidor" mostra 6 dB a mais, como um medidor com a conta errada).
inline float medidor(juce::Rectangle<float> r,float db,bool reducao){if(plantado()=="medidor"&&!reducao)db+=6;auto& R=reg();if(R.ligado)R.medidores.push_back({r,db,reducao});return db;}
inline void controle(juce::Graphics& g,juce::Rectangle<float> r,bool knob,bool aceso=false){auto& R=reg();if(!R.ligado)return;
 if(plantado()=="clique")r=r.translated(0,-4000);
 R.controles.push_back({r,knob,aceso,g.getClipBounds().toFloat(),g.getInternalContext().getPhysicalPixelScaleFactor()});}
}
namespace prisma::ui {
// Texto dos paineis. minimo < 1: cabe espremendo ate essa fracao da largura (drawFittedText de uma linha);
// minimo == 1: drawText sem reticencias. O registro guarda o pedido para a auditoria achar texto cortado.
template<class Rect> inline void texto(juce::Graphics& g,const juce::String& s,Rect r,juce::Justification j,juce::Colour cor,float minimo=1){
 auto& R=auditoria::reg();
 if(R.ligado&&auditoria::plantado().isNotEmpty()){const auto& d=auditoria::plantado();static int n=0;
  if(d=="corte"&&n++==3){texto(g,s+" texto longo demais para caber",r,j,cor,minimo);return;}
  if(d=="contraste"&&n++==3){g.setColour(juce::Colour(0xff2a2438));texto(g,s,r,j,juce::Colour(0xff2a2438),minimo);return;}
  if(d=="sobreposicao"&&n++==3){texto(g,juce::String("outro"),r,j,cor,minimo);}
  if(d=="alinhamento"&&s.containsAnyOf("0123456789")){auditoria::reg().ligado=false;g.drawText(s,r.toFloat().translated(4,0),j,false);R.ligado=true;
   R.textos.push_back({s,r.toFloat().translated(4,0),g.getCurrentFont(),cor,minimo,j.getFlags(),g.getClipBounds().toFloat(),g.getInternalContext().getPhysicalPixelScaleFactor()});return;}}
 if(R.ligado)R.textos.push_back({s,r.toFloat(),g.getCurrentFont(),cor,minimo,j.getFlags(),g.getClipBounds().toFloat(),g.getInternalContext().getPhysicalPixelScaleFactor()});
 if(minimo<1)g.drawFittedText(s,r.toNearestInt(),j,1,minimo);else g.drawText(s,r.toFloat(),j,false);}
}
