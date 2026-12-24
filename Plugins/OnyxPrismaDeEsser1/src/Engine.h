// SPDX-License-Identifier: GPL-3.0-only
// Prisma De-Esser: detector numa faixa escolhida (Low a High, passa-altas e passa-baixas Butterworth de 4a ordem, duas alcas no grafico),
// RMS de 2 ms somando os dois canais (um so ganho para o par, sem a imagem andar). Acima do Threshold, a reducao cresce 3 dB
// para cada 4 dB, com joelho de 6 dB, ate o Range; ataque de 1 ms e retorno de 80 ms. Split e um sino dinamico centrado na
// faixa (x + (g - 1) x passa-faixa, sem fase torta nem buraco: com g = 1 e a entrada); Wide reduz o sinal inteiro. Listen toca
// a faixa; Delta, o que foi tirado. Sem reducao, a saida e a entrada amostra por amostra. Latencia zero.
// Lei 2.2 (Voicing = 1, instancia nova): a reducao vai de zero no Threshold ate o
// Range em 0 dBFS, solta em 5 ms, e o Split e uma prateleira suave que comeca bem abaixo da faixa. Vocal so reage quando o agudo
// domina o trecho; Allround reage a qualquer som da faixa. Sem lookahead: o ataque de 1 ms faz esse papel.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include "Filters.h"
namespace deesser {
enum {Threshold, Range, Low, High, Mode, Listen, Delta, LowExt, Voicing, Voice, Count};
constexpr int BaseCount = LowExt; // gravados por posicao; parametro novo entra depois
struct Spec { const char* name; float lo, hi, def, step; };
constexpr Spec spec[] = {{"Threshold", -60, 0, -36, .1f}, {"Range", 0, 24, 6, .1f}, {"Low", 2000, 16000, 7500, 1},
                         {"High", 3000, 20000, 14000, 1}, {"Mode", 0, 1, 1, 1}, {"Listen", 0, 1, 0, 1}, {"Delta", 0, 1, 0, 1}, {"Low extend", 0, 6.65f, 0, .001f}, {"Voicing", 0, 1, 1, 1}, {"Detector", 0, 1, 0, 1}};
inline float legacy(int i) { return i == Voicing ? 0.f : spec[i].def; } // projeto de antes da 2.2
constexpr double RATIO = 4, KNEE = 6, MIN_OCTAVE = .5; // High fica pelo menos meia oitava acima de Low
constexpr int HISTORY = 240;                           // historico do painel: nivel da faixa e reducao, um ponto por bloco
// Low vai de 20 Hz a 16 kHz (2.1). O parametro Low continua de 2 a 16 kHz, para projeto e automacao antigos nao mudarem; no
// seu minimo, Low extend desce em oitavas ate 20 Hz.
inline float lowReal(float low, float ext) { return low > spec[Low].lo + .5f ? low : std::max(20.f, spec[Low].lo * std::exp2(-ext)); }
inline double faixaAlta(double low, double high) { return std::max(high, low * std::pow(2., MIN_OCTAVE)); }
// Reducao em dB (positiva) para o nivel da faixa em dB.
inline double reducao(double nivel, double th, double range) {
    const double x = nivel - th, k = prism::knee(x, KNEE);
    return std::clamp(k * (1 - 1 / RATIO), 0., range);
}
// Lei 2.2. Ganho do detector somado ao nivel da faixa, e canto da prateleira do Split: mais larga a faixa, mais baixo o canto.
constexpr double SENSOR = 6.2, ABRE = 8, VOZ_HZ = 4290;
inline double reducao22(double nivel, double th, double range) { return range * std::clamp((nivel + SENSOR - th) / std::max(1., -th), 0., 1.); }
inline double canto(double lo, double hi) { return .576 * std::sqrt(lo * hi) * .2 / (std::log2(hi / lo) + .225); }
struct Engine {
    double sr = 48000, env = 0, gr = 0, kRms = 0, grAtk = 0, grRel = 0, lo = 0, hi = 0;
    double lei = -1, eGrave = 0, eAgudo = 0, kShelf = 0, baixo[2] = {}, sShelf[2] = {}; bool aberto = false; prism::Coef hv, lv; prism::Filter vh[2], vl[2];
    prism::Coef hp[2], lp[2], bp; prism::Filter det[2][4], band[2]; // detector: [canal][estagio]
    std::atomic<float> grNow{0}, levelNow{-120};
    float histLevel[HISTORY] = {}, histGr[HISTORY] = {}; std::atomic<int> head{0};
    void init(double rate) {
        sr = rate; env = gr = 0; lo = hi = 0; lei = -1; eGrave = eAgudo = 0; baixo[0] = baixo[1] = sShelf[0] = sShelf[1] = 0; aberto = false; for (int c = 0; c < 2; ++c) vh[c] = vl[c] = {};
        { const double k = std::tan(3.14159265358979 * VOZ_HZ / sr); hv.set(k, .70710678, 3, 0); lv.set(k, .70710678, 4, 0); }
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
        { const double k = std::tan(3.14159265358979 * canto(l2, h2) / sr); kShelf = k / (1 + k); }
        bp.set(std::tan(3.14159265358979 * fc / sr), fc / (h2 - l2), 6, 0); // sino na media geometrica, largura da faixa
    }
    double passa(prism::Filter* f, double x) const { return f[3].run(f[2].run(f[1].run(f[0].run(x, hp[0]), hp[1]), lp[0]), lp[1]); }
    void process(float* l, float* r, int n, const float* p) {
        faixa(lowReal(p[Low], p[LowExt]), p[High]);
        const double th = p[Threshold], range = p[Range]; const bool wide = p[Mode] > .5f, listen = p[Listen] > .5f, delta = p[Delta] > .5f;
        const double quer = p[Voicing] > .5f ? 1 : 0, rampa = 1 / (.015 * sr); if (lei < 0) lei = quer; const bool todo = p[Voice] > .5f; const double solta = 1 - std::exp(-1 / (std::max(.005, 2 / lo) * sr));
        float* ch[2] = {l, r}; const int nc = r ? 2 : 1; double peakLevel = -120, peakGr = 0;
        for (int i = 0; i < n; ++i) {
            double b[2] = {0, 0}, s = 0, sg = 0, sa = 0; lei = quer > lei ? std::min(1., lei + rampa) : std::max(0., lei - rampa);
            for (int c = 0; c < nc; ++c) { b[c] = band[c].run(ch[c][i], bp); const double d = passa(det[c], ch[c][i]); s += d * d;
                const double a = vh[c].run(ch[c][i], hv), g = vl[c].run(ch[c][i], lv); sa += a * a; sg += g * g; const double d1 = (ch[c][i] - sShelf[c]) * kShelf; baixo[c] = d1 + sShelf[c]; sShelf[c] = baixo[c] + d1; }
            s /= nc; env += (s - env) * kRms;
            const double nivel = prism::db(std::sqrt(env) * 1.41421356), antigo = lei < 1 ? reducao(nivel, th, range) : 0; double novo = 0;
            eAgudo += (sa / nc - eAgudo) * kRms; eGrave += (sg / nc - eGrave) * kRms;
            if (lei > 0) { const double acima = nivel + SENSOR - th; const bool voz = eAgudo > eGrave * 2.51188643; // 4 dB
                aberto = todo ? acima > 0 : voz && (aberto ? acima > 0 : acima > ABRE); novo = aberto ? reducao22(nivel, th, range) : 0; }
            const double alvo = antigo + lei * (novo - antigo);
            gr += (alvo - gr) * (alvo > gr ? grAtk : grRel + lei * (solta - grRel)); if (gr < 1e-6) gr = 0;
            peakLevel = std::max(peakLevel, nivel); peakGr = std::max(peakGr, gr);
            if (gr == 0 && !listen && !delta) continue; // sem reducao: a entrada passa intacta
            const double g = prism::amp(-gr);
            for (int c = 0; c < nc; ++c) {
                const double x = ch[c][i];
                const double tira = lei <= 0 ? b[c] : lei >= 1 ? x - baixo[c] : b[c] + lei * (x - baixo[c] - b[c]); // o que o Split reduz
                const double y = gr == 0 ? x : wide ? x * g : x + (g - 1) * tira;
                ch[c][i] = float(listen ? b[c] : delta ? x - y : y);
            }
        }
        grNow.store(float(peakGr), std::memory_order_relaxed); levelNow.store(float(peakLevel), std::memory_order_relaxed);
        const int h = (head.load(std::memory_order_relaxed) + 1) % HISTORY;
        histLevel[h] = levelNow.load(std::memory_order_relaxed); histGr[h] = float(peakGr); head.store(h, std::memory_order_release);
    }
};
} // namespace deesser
