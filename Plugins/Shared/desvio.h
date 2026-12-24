// SPDX-License-Identifier: GPL-3.0-only
// Entrada segura e Bypass, iguais nos onze plugins.
// Entrada: amostra NaN, infinita ou absurda (acima de 120 dBFS) vira zero antes do motor; sem isso uma so inutilizava filtros e caudas.
// Bypass: o som seco sai atrasado pela latencia declarada, e ligar ou desligar passa por uma rampa de 10 ms.
// Com o plugin ligado nada muda no audio: a saida e a do motor, bit a bit.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
namespace prisma {
struct Desvio {
    juce::AudioBuffer<float> fila; int w = 0, espera = 0; float mix = 1, passo = 1.f / 480; bool ligado = true, veio = false;
    void prepara(double sr, int bloco) { fila.setSize(2, juce::nextPowerOfTwo(8192 + juce::jmax(bloco, 512))); fila.clear(); w = espera = 0; passo = float(1 / (.01 * sr)); veio = false; }
    static void limpa(juce::AudioBuffer<float>& b) {
        for (int c = 0; c < b.getNumChannels(); ++c) { float* x = b.getWritePointer(c); const int n = b.getNumSamples(); int ruim = 0;
            for (int i = 0; i < n; ++i) ruim += !(std::fabs(x[i]) < 1e6f);
            if (ruim) for (int i = 0; i < n; ++i) if (!(std::fabs(x[i]) < 1e6f)) x[i] = 0; } }
    void guarda(const juce::AudioBuffer<float>& b) {
        const int n = b.getNumSamples(), m = fila.getNumSamples() - 1; if (m < 1) return;
        for (int c = 0; c < juce::jmin(2, b.getNumChannels()); ++c) { const float* x = b.getReadPointer(c); float* f = fila.getWritePointer(c); for (int i = 0; i < n; ++i) f[(w + i) & m] = x[i]; }
        w = (w + n) & m; }
    // So depois de guarda(): mistura o seco atrasado com o que o motor deixou no bloco.
    void mistura(juce::AudioBuffer<float>& b, int atraso) {
        if (ligado && mix >= 1) return;
        const int n = b.getNumSamples(), tam = fila.getNumSamples(), m = tam - 1; if (m < 1 || atraso + n > tam) { mix = ligado ? 1.f : 0.f; return; }
        float k = mix; int e = espera;
        for (int c = 0; c < juce::jmin(2, b.getNumChannels()); ++c) { float* x = b.getWritePointer(c); const float* f = fila.getReadPointer(c); k = mix; e = espera;
            for (int i = 0; i < n; ++i) { if (!ligado) k = juce::jmax(0.f, k - passo); else if (e > 0) --e; else k = juce::jmin(1.f, k + passo);
                const float seco = f[(w - n - atraso + i) & m]; x[i] = k <= 0 ? seco : k >= 1 ? x[i] : seco + k * (x[i] - seco); } }
        mix = k; espera = e; }
    struct Passagem { Desvio& d; juce::AudioBuffer<float>& b; int atraso;
        Passagem(Desvio& x, juce::AudioBuffer<float>& y, int lat) : d(x), b(y), atraso(lat) { if (!d.veio) d.ligado = true; limpa(b); d.guarda(b); }
        ~Passagem() { d.mistura(b, atraso); } };
    // Corpo de processBlockBypassed: o motor so roda enquanto a rampa ainda o deixa ouvir. Eco e reverb rodam sempre (sempre = true):
    // parados, a fila deles guardava um corte entre o som de antes e o de depois, que voltava como estalo no primeiro eco.
    template <class F> void desligado(juce::AudioBuffer<float>& b, int lat, F&& motor, bool sempre = false) {
        ligado = false; espera = lat;
        if (mix > 0 || sempre) { veio = true; motor(); veio = false; } else { limpa(b); guarda(b); mistura(b, lat); } }
};
}
