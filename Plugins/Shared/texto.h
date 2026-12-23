// SPDX-License-Identifier: GPL-3.0-only
// Texto digitado no host (campo de valor do REAPER, lista de parametros) para o valor real: o inverso do texto que o
// parametro mostra. Sem isto o JUCE le so o numero do comeco do texto: num controle que mostra o valor x 0,24 em dB,
// "-6 dB" vira -1,4 dB; "1/16T" vira o passo 1; "1x" vira o passo 1, que e 2x (relato 061).
// Procura primeiro o passo cujo texto e igual ao digitado; senao, o passo cujo numero mostrado fica mais perto do numero
// digitado. Nao toca no audio nem no estado: so na conversao de texto do host.
#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <functional>
namespace prisma {
inline std::function<float(const juce::String&)> textoParaValor(float lo,float hi,float passo,std::function<juce::String(float,int)> mostra){
 return [=](const juce::String& digitado)->float{
  const juce::String t=digitado.trim();
  const double x=t.replaceCharacter(',','.').getDoubleValue();
  const int n=passo>0?int(std::lround((hi-lo)/passo))+1:0;
  if(n<=0||n>200000)return juce::jlimit(lo,hi,float(x));
  auto valor=[&](int i){return std::min(hi,lo+float(i)*passo);};
  for(int i=0;i<n;i++)if(mostra(valor(i),64).trim().equalsIgnoreCase(t))return valor(i);
  if(!t.containsAnyOf("0123456789"))return juce::jlimit(lo,hi,float(x));
  int melhor=-1;double erro=1e300;
  for(int i=0;i<n;i++){const juce::String s=mostra(valor(i),64);if(!s.containsAnyOf("0123456789"))continue;
   const double e=std::abs(s.replaceCharacter(',','.').getDoubleValue()-x);if(e<erro){erro=e;melhor=i;}}
  return melhor>=0?valor(melhor):juce::jlimit(lo,hi,float(x));};}
}
