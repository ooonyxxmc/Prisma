// SPDX-License-Identifier: GPL-3.0-only
// Estado extensivel para Delay, Reverb e Saturation.
// [codigo][base valores 0..1]                          formato original, aceito e gravado enquanto nada novo for usado
// [codigo][base valores 0..1][OXS2][n][n x (indice,valor)]  acrescenta parametros criados depois
// Parametros ausentes voltam ao padrao, ou ao valor de legacy(i) quando o padrao novo difere do som antigo; indices desconhecidos (versao futura) sao ignorados.
#pragma once
#include <vector>
namespace onyxstate{
constexpr int magic=0x3253584f;
inline void save(juce::MemoryBlock& b,int code,juce::AudioParameterFloat* const* par,int base,int count,float(*legacy)(int)=nullptr){
 juce::MemoryOutputStream s(b,false);s.writeInt(code);
 auto quiet=[&](int i){return legacy?par[i]->convertTo0to1(legacy(i)):static_cast<juce::AudioProcessorParameter*>(par[i])->getDefaultValue();};
 auto now=[&](int i){return par[i]->convertTo0to1(par[i]->get());};
 for(int i=0;i<base;i++)s.writeFloat(now(i));
 std::vector<int> extra;
 for(int i=base;i<count;i++)if(std::abs(now(i)-quiet(i))>1e-6f)extra.push_back(i);
 if(extra.empty())return;
 s.writeInt(magic);s.writeInt(int(extra.size()));for(int i:extra){s.writeInt(i);s.writeFloat(now(i));}
}
inline bool load(const void* d,int n,int code,juce::AudioParameterFloat* const* par,int base,int count,float(*legacy)(int)=nullptr){
 const int fixed=4+4*base;if(n<fixed)return false;
 juce::MemoryInputStream s(d,size_t(n),false);if(s.readInt()!=code)return false;
 std::vector<float> v(size_t(count),NAN);
 for(int i=0;i<base;i++)v[size_t(i)]=s.readFloat();
 for(int i=base;i<count;i++)v[size_t(i)]=legacy?par[i]->convertTo0to1(legacy(i)):static_cast<juce::AudioProcessorParameter*>(par[i])->getDefaultValue();
 if(n>fixed){
 if(n<fixed+8||s.readInt()!=magic)return false;
 int k=s.readInt();if(k<0||k>4096||n!=fixed+8+8*k)return false;
 for(;k>0;k--){int i=s.readInt();float x=s.readFloat();if(i>=base&&i<count)v[size_t(i)]=x;}
 }
 for(int i=0;i<count;i++)if(std::isfinite(v[size_t(i)]))par[i]->setValueNotifyingHost(juce::jlimit(0.f,1.f,v[size_t(i)]));
 return true;
}
}
