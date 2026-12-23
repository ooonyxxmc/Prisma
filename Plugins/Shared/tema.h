// SPDX-License-Identifier: GPL-3.0-only
// Tema Prisma v10.2: preto e roxo do OnyxMC. Fonte unica das cores dos dez produtos.
// As cores vem de tema.json pelo cabecalho gerado tema_cores.h: o plugin instalado nao abre arquivo de tema,
// e nada aqui roda na thread de audio.
#pragma once
#include "tema_cores.h"
namespace prisma::tema {
using juce::Colour;
// Papeis da paleta (nomes da prancha entre parenteses).
inline const Colour vazio{cor::void_},   // (Onix) fundo externo, pocos e visores
 chassi{cor::panel},                     // (Obsidiana) chassi e paineis
 relevo{cor::raised},                    // (Grafite) botoes e relevos
 aro{cor::rim},                          // (Titanio) contornos funcionais, escala gravada
 marca{cor::brand},                      // (Ametista) fundo de selecao, sempre com texto Perola
 ativo{cor::active},                     // (Violeta) indicador, arco e estado ativo sobre fundo escuro
 foco{cor::focus},                       // (Lavanda) foco, alca selecionada e valor em edicao
 texto{cor::text},                       // (Perola) texto principal
 legenda{cor::muted},                    // (Nevoa) unidades e legendas
 aviso{cor::warn},                       // (Ambar) aviso, sempre com texto ou icone
 erro{cor::clip};                        // (Coral) clipping e erro, sempre com texto
// Excecoes semanticas: cores por canal do EQ (e de qualquer grafico com destinos Stereo/Mid/Side/Left/Right).
inline const Colour stereo{canal::stereo},mid{canal::mid},side{canal::side},left{canal::left},right{canal::right};

// Luminancia relativa e contraste (WCAG 2): o teste do tema confere 4,5:1 em texto e 3:1 em indicadores.
inline double lum(Colour c){auto f=[](double v){v/=255.0;return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
 return .2126*f(c.getRed())+.7152*f(c.getGreen())+.0722*f(c.getBlue());}
inline double contraste(Colour a,Colour b){double x=lum(a),y=lum(b);if(x<y)std::swap(x,y);return (x+.05)/(y+.05);}

// Cor neutra antiga (azul-acinzentada das versoes ate o v18) -> rampa grafite e roxa do tema, pela luminancia.
// Preserva a hierarquia de claro e escuro de cada painel; cores saturadas passam intactas (o painel as troca
// pelo papel certo). So para pintura: o resultado nunca chega ao audio.
inline bool neutra(Colour c){return c.getSaturation()<.42f||c.getBrightness()<.36f;}
inline Colour rampa(double l){
 const Colour p[]={vazio,chassi,relevo,Colour(0xff3a3349),aro,legenda,texto};
 double prev=lum(p[0]);if(l<=prev)return p[0];
 for(int i=1;i<7;i++){const double cur=lum(p[i]);if(l<=cur){const double t=(std::log(l)-std::log(prev))/(std::log(cur)-std::log(prev));return p[i-1].interpolatedWith(p[i],float(t));}prev=cur;}
 return p[6];}
inline Colour neutro(Colour c){if(!neutra(c))return c;return rampa(std::max(1e-5,lum(c))).withAlpha(c.getAlpha());}
inline Colour neutro(unsigned rgb){return neutro(Colour(rgb|0xff000000u));}
}
namespace prisma::tema {
// Troca de cor por painel: cada painel lista as cores antigas que tem papel proprio (acento, serie de grafico,
// aviso). Cor do tema passa intacta; as demais neutras vao para a rampa pela luminancia.
struct Par{unsigned de,para;};
inline bool daPaleta(Colour c){const unsigned v=c.getARGB()|0xff000000u;
 for(unsigned p:{cor::void_,cor::panel,cor::raised,cor::rim,cor::brand,cor::active,cor::focus,cor::text,cor::muted,cor::warn,cor::clip,
  canal::stereo,canal::mid,canal::side,canal::left,canal::right})if(p==v)return true;return false;}
inline Colour troca(Colour c,std::initializer_list<Par> t){const unsigned v=c.getARGB()|0xff000000u;
 for(auto& p:t)if((p.de|0xff000000u)==v)return Colour(p.para|0xff000000u).withAlpha(c.getAlpha());
 if(daPaleta(c))return c;return neutro(c);}
}
