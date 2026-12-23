// SPDX-License-Identifier: GPL-3.0-only
// Prisma De-Esser: detector numa faixa escolhida (Low a High, passa-altas e passa-baixas Butterworth de 4a ordem, duas alcas no grafico),
// RMS de 2 ms somando os dois canais (um so ganho para o par, sem a imagem andar). Acima do Threshold, a reducao cresce 3 dB
// para cada 4 dB, com joelho de 6 dB, ate o Range; ataque de 1 ms e retorno de 80 ms. Split e um sino dinamico centrado na
// faixa (x + (g - 1) x passa-faixa, sem fase torta nem buraco: com g = 1 e a entrada); Wide reduz o sinal inteiro. Listen toca
// a faixa; Delta, o que foi tirado. Sem reducao, a saida e a entrada amostra por amostra. Latencia zero.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "Filters.h"
namespace deesser {
enum {Threshold, Range, Low, High, Mode, Listen, Delta, Count};
constexpr int BaseCount = Count; // gravados por posicao; parametro novo entra depois
struct Spec { const char* name; float lo, hi, def, step; };
constexpr Spec spec[] = {{"Threshold", -60, 0, -28, .1f}, {"Range", 0, 24, 8, .1f}, {"Low", 2000, 16000, 5000, 1},
                         {"High", 3000, 20000, 11000, 1}, {"Mode", 0, 1, 0, 1}, {"Listen", 0, 1, 0, 1}, {"Delta", 0, 1, 0, 1}};
constexpr double RATIO = 4, KNEE = 6, MIN_OCTAVE = .5; // High fica pelo menos meia oitava acima de Low
constexpr int HISTORY = 240;                           // historico do painel: nivel da faixa e reducao, um ponto por bloco
inline double faixaAlta(double low, double high) { return std::max(high, low * std::pow(2., MIN_OCTAVE)); }
// Reducao em dB (positiva) para o nivel da faixa em dB.
inline double reducao(double nivel, double th, double range) {
    const double x = nivel - th, k = prism::knee(x, KNEE);
    return std::clamp(k * (1 - 1 / RATIO), 0., range);
}
struct Engine {
    double sr = 48000, env = 0, gr = 0, kRms = 0, grAtk = 0, grRel = 0, lo = 0, hi = 0;
    prism::Coef hp[2], lp[2], bp; prism::Filter det[2][4], band[2]; // detector: [canal][estagio]
    std::atomic<float> grNow{0}, levelNow{-120};
    float histLevel[HISTORY] = {}, histGr[HISTORY] = {}; std::atomic<int> head{0};
    void init(double rate) {
        sr = rate; env = gr = 0; lo = hi = 0;
        for (auto& c : det) for (auto& f : c) f = {}; for (auto& f : band) f = {};
        kRms = 1 - std::exp(-1 / (.002 * sr));                                          // detector: RMS de 2 ms
        grAtk = 1 - std::exp(-1 / (.0010 * sr)); grRel = 1 - std::exp(-1 / (.080 * sr)); // reducao: 1 ms / 80 ms
        for (int i = 0; i < HISTORY; ++i) { histLevel[i] = -120; histGr[i] = 0; }
    }
    void faixa(double low, double high) {
        const double h = faixaAlta(low, high); if (low == lo && h == hi) return; lo = low; hi = h;
        const double ny = .45 * sr;
        static constexpr double Q4[2] = {.5411961, 1.3065630}; // Butterworth de 4a ordem em duas secoes
        for (int s = 0; s < 2; ++s) { hp[s].set(std::tan(3.14159265358979 * std::min(lo, ny) / sr), Q4[s], 3, 0); lp[s].set(std::tan(3.14159265358979 * std::min(hi, ny) / sr), Q4[s], 4, 0); }
        const double h2 = std::min(hi, ny), l2 = std::min(lo, h2 / std::sqrt(2.)), fc = std::sqrt(l2 * h2);
        bp.set(std::tan(3.14159265358979 * fc / sr), fc / (h2 - l2), 6, 0); // sino na media geometrica, largura da faixa
    }
    double passa(prism::Filter* f, double x) const { return f[3].run(f[2].run(f[1].run(f[0].run(x, hp[0]), hp[1]), lp[0]), lp[1]); }
    void process(float* l, float* r, int n, const float* p) {
        faixa(p[Low], p[High]);
        const double th = p[Threshold], range = p[Range]; const bool wide = p[Mode] > .5f, listen = p[Listen] > .5f, delta = p[Delta] > .5f;
        float* ch[2] = {l, r}; const int nc = r ? 2 : 1; double peakLevel = -120, peakGr = 0;
        for (int i = 0; i < n; ++i) {
            double b[2] = {0, 0}, s = 0;
            for (int c = 0; c < nc; ++c) { b[c] = band[c].run(ch[c][i], bp); const double d = passa(det[c], ch[c][i]); s += d * d; }
            s /= nc; env += (s - env) * kRms;
            const double nivel = prism::db(std::sqrt(env) * 1.41421356), alvo = reducao(nivel, th, range);
            gr += (alvo - gr) * (alvo > gr ? grAtk : grRel); if (gr < 1e-6) gr = 0;
            peakLevel = std::max(peakLevel, nivel); peakGr = std::max(peakGr, gr);
            if (gr == 0 && !listen && !delta) continue; // sem reducao: a entrada passa intacta
            const double g = prism::amp(-gr);
            for (int c = 0; c < nc; ++c) {
                const double x = ch[c][i];
                const double y = gr == 0 ? x : wide ? x * g : x + (g - 1) * b[c];
                ch[c][i] = float(listen ? b[c] : delta ? x - y : y);
            }
        }
        grNow.store(float(peakGr), std::memory_order_relaxed); levelNow.store(float(peakLevel), std::memory_order_relaxed);
        const int h = (head.load(std::memory_order_relaxed) + 1) % HISTORY;
        histLevel[h] = levelNow.load(std::memory_order_relaxed); histGr[h] = float(peakGr); head.store(h, std::memory_order_release);
    }
};
} // namespace deesser
