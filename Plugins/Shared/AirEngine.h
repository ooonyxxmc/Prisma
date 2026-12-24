// SPDX-License-Identifier: GPL-3.0-only
// Prisma Air: brilho em duas regioes independentes. Mid Air e um sino largo em 5 kHz; High Air, uma prateleira em 11 kHz.
// Duas abordagens, escolhidas por "dinamico": a estatica so equaliza; a dinamica reduz o reforco de cada regiao quando a propria
// regiao ja chega forte (sibilancia, prato), para iluminar a vogal sem somar aspereza. Com os dois em 0 dB e Trim em 0, a saida e a
// entrada, amostra por amostra.
// Lei 2.2 (Voicing = 1, padrao de instancia nova): duas faixas agudas em paralelo com o som original, cada uma com o seu compressor.
// Abre o que esta baixo e quase nao mexe no que ja esta forte. Os numeros foram ajustados a medidas de caixa-preta (docs/REFERENCIAS.md).
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"
namespace air {
enum {MidAir, HighAir, Link, Trim, Voicing, Count};
constexpr int BaseCount = Voicing; // gravados por posicao; parametro novo entra depois
struct Spec { const char* name; float lo, hi, def, step; };
constexpr Spec spec[] = {{"Mid Air", 0, 12, 0, .1f}, {"High Air", 0, 12, 0, .1f}, {"Link", 0, 1, 1, 1}, {"Output", -12, 12, 0, .1f}, {"Voicing", 0, 1, 1, 1}};
inline float legacy(int i) { return i == Voicing ? 0.f : spec[i].def; } // projeto de antes da 2.2
constexpr double MID_HZ = 5000, MID_Q = .6, HIGH_HZ = 11000, HIGH_Q = .55;

// Faixas em paralelo: y = seco x base + soma de (passa-altas x ganho x compressor).
struct Paralelo {
    double sr = 48000, base = 1, ganho[2] = {}, alvo[2] = {}, pico[2] = {}, env[2] = {}, red[2] = {1, 1}, q = 0, kp = 0, atk[2] = {}, rel = 0;
    prism::Coef c[2]; prism::Filter f[2][2]; int tick = 0;
    static constexpr double HZ[2] = {3000, 9000}, Q[2] = {.6304, .7071};
    static double topo(int b, double k) { return k <= 0 ? 0 : prism::amp(b ? 22.53 * std::pow(k, .63) : 13.4 * std::pow(k, .68)) - 1; }
    static double fundo(int b, double k) { return k <= 0 ? 0 : (b ? 2.05 : 1.85) * std::sqrt(k) - (b ? .21 : 1.02) * k * k; } // dB
    // Reducao em dB para um nivel de pico da faixa: 4:1; no High Air, um segundo degrau quase plano que desce com o botao.
    static double reducao(int b, double db, double k) {
        double g = -.75 * std::max(0., db - (b ? -40 : -30));
        if (b) g -= .96 * std::max(0., db + g - (-30 - 10 * k));
        return g;
    }
    void init(double rate) { *this = {}; sr = rate; q = 1 - std::exp(-16 / (.010 * sr)); kp = std::exp(-1 / (.002 * sr)); atk[0] = 1 - std::exp(-1 / (.0001 * sr)); atk[1] = 1 - std::exp(-1 / (.010 * sr)); rel = 1 - std::exp(-1 / (.095 * sr));
        for (int b = 0; b < 2; ++b) c[b].set(std::tan(3.14159265358979 * std::min(HZ[b], .45 * sr) / sr), Q[b], 3, 0); }
    bool parado() const { return alvo[0] == 0 && alvo[1] == 0 && ganho[0] == 0 && ganho[1] == 0 && base == 1; }
    void amostra(double* x, int nc) {
        if ((tick++ & 15) == 0) {
            const double b = prism::amp(fundo(0, alvo[0]) + fundo(1, alvo[1])); base += (b - base) * q; if (std::abs(b - base) < 1e-6) base = b;
            for (int k = 0; k < 2; ++k) { const double a = topo(k, alvo[k]); ganho[k] += (a - ganho[k]) * q; if (std::abs(a - ganho[k]) < 1e-6) ganho[k] = a; }
        }
        double y[2][2] = {};
        for (int b = 0; b < 2; ++b) {
            double p = 0; for (int k = 0; k < nc; ++k) { y[b][k] = f[b][k].run(x[k], c[b]); p = std::max(p, std::abs(y[b][k])); }
            pico[b] = std::max(p, pico[b] * kp); env[b] += (pico[b] - env[b]) * (pico[b] > env[b] ? atk[b] : rel);
            if ((tick & 7) == 1) alvoRed[b] = prism::amp(reducao(b, 20 * std::log10(env[b] + 1e-9), alvo[b]));
            red[b] += (alvoRed[b] - red[b]) * .25;
        }
        for (int k = 0; k < nc; ++k) x[k] = x[k] * base + y[0][k] * ganho[0] * red[0] + y[1][k] * ganho[1] * red[1];
    }
    double alvoRed[2] = {1, 1};
};
struct Engine {
    Paralelo par; double lei = -1; // 0 = lei antiga, 1 = lei 2.2; troca em 15 ms
    bool dinamico = true;
    double sr = 48000, g[2] = {}, alvo[2] = {}, trim = 1, alvoTrim = 1, env[2][2] = {}, tot[2] = {}, k = 0, kTrim = 0, atk = 0, rel = 0;
    prism::Coef c[2]; prism::Filter f[2][2];       // [regiao][canal]
    prism::Coef d[2]; prism::Filter det[2][2];     // detector: passa-faixa na mesma regiao
    prism::Filter totf[2];                         // detector largo (passa-altas em 150 Hz) para a referencia
    prism::Coef ct; int tick = 0;
    void init(double rate) {
        { const bool din = dinamico; const double a = piso, b = r0, c = r1; *this = Engine{din}; piso = a; r0 = b; r1 = c; } sr = rate; par.init(rate);
        k = 1 - std::exp(-1 / (.010 * sr));     // reforco: 10 ms
        kTrim = 1 - std::exp(-1 / (.005 * sr));
        atk = 1 - std::exp(-1 / (.0015 * sr)); rel = 1 - std::exp(-1 / (.060 * sr));
        const double w[2] = {std::min(MID_HZ, .42 * sr), std::min(HIGH_HZ, .45 * sr)};
        d[0].set(std::tan(3.14159265358979 * w[0] / sr), 1.2, 6, 0);           // passa-faixa em 5 kHz
        d[1].set(std::tan(3.14159265358979 * std::min(9000., .4 * sr) / sr), .7, 3, 0); // passa-altas em 9 kHz
        ct.set(std::tan(3.14159265358979 * 150 / sr), .7, 3, 0);
        projeta();
    }
    Engine(bool din = true) : dinamico(din) {}
    void projeta() {
        const double w[2] = {std::min(MID_HZ, .42 * sr), std::min(HIGH_HZ, .45 * sr)};
        for (int r = 0; r < 2; ++r) c[r].set(std::tan(3.14159265358979 * w[r] / sr), r ? HIGH_Q : MID_Q, r ? 2 : 0, g[r]);
    }
    // Quanto do reforco sobra quando a regiao ja domina: 1 em vogal, ate 0,35 em sibilante forte. Razao regiao / largo em potencia.
    double piso = .35, r0 = .08, r1 = .5; // ajustados nas vozes reais (Tests/ferramentas/comparar_air_real.cpp)
    double sobra(double regiao, double largo) const {
        const double r = regiao / (largo + 1e-12);
        return r <= r0 ? 1 : r >= r1 ? piso : 1 - (1 - piso) * (r - r0) / (r1 - r0);
    }
    bool neutro() const { return g[0] == 0 && g[1] == 0 && alvo[0] == 0 && alvo[1] == 0 && trim == 1 && alvoTrim == 1; }
    void process(float* l, float* r, int n, const float* p) {
        const double quer = p[Voicing] > .5f ? 1 : 0; if (lei < 0) lei = quer;
        for (int b = 0; b < 2; ++b) par.alvo[b] = p[b] / spec[b].hi;
        if (lei == quer && quer == 0) { antiga(l, r, n, p); return; }
        if (lei == quer) { nova(l, r, n, p); return; }
        for (int at = 0; at < n;) { // troca de lei: as duas correm juntas e uma da lugar a outra
            float a[2][64]; const int m = std::min(64, n - at); float* c[2] = {l + at, r ? r + at : nullptr};
            for (int k = 0; k < 2; ++k) if (c[k]) std::copy(c[k], c[k] + m, a[k]);
            antiga(a[0], r ? a[1] : nullptr, m, p); nova(c[0], c[1], m, p);
            for (int i = 0; i < m; ++i) { lei = quer > lei ? std::min(1., lei + 1 / (.015 * sr)) : std::max(0., lei - 1 / (.015 * sr)); for (int k = 0; k < 2; ++k) if (c[k]) c[k][i] = float(a[k][i] + lei * (c[k][i] - a[k][i])); }
            at += m;
        }
    }
    double saida = 1;
    void nova(float* l, float* r, int n, const float* p) {
        const double to = prism::amp(p[Trim]); if (par.parado() && saida == 1 && to == 1) return;
        for (int i = 0; i < n; ++i) { double x[2] = {l[i], r ? r[i] : 0}; par.amostra(x, r ? 2 : 1); saida += (to - saida) * kTrim; if (std::abs(to - saida) < 1e-7) saida = to; l[i] = float(x[0] * saida); if (r) r[i] = float(x[1] * saida); }
    }
    void antiga(float* l, float* r, int n, const float* p) {
        alvo[0] = p[MidAir]; alvo[1] = p[HighAir]; alvoTrim = prism::amp(p[Trim]);
        float* ch[2] = {l, r}; const int nc = r ? 2 : 1;
        if (neutro()) return; // zero neutro: nada passa pelos filtros
        for (int i = 0; i < n; ++i) {
            if ((tick++ & 15) == 0) { // ganhos a cada 16 amostras, suavizados
                double din[2] = {1, 1};
                if (dinamico) for (int b = 0; b < 2; ++b) din[b] = sobra(std::max(env[b][0], env[b][1]), std::max(tot[0], tot[1]));
                for (int b = 0; b < 2; ++b) { const double a = alvo[b] * din[b]; g[b] += (a - g[b]) * std::min(1., 16 * k); if (std::abs(a - g[b]) < 1e-4) g[b] = a; }
                projeta();
            }
            trim += (alvoTrim - trim) * kTrim; if (std::abs(alvoTrim - trim) < 1e-7) trim = alvoTrim;
            for (int cI = 0; cI < nc; ++cI) {
                double x = ch[cI][i];
                if (dinamico) {
                    for (int b = 0; b < 2; ++b) { const double v = det[b][cI].run(x, d[b]), e = v * v; env[b][cI] += (e - env[b][cI]) * (e > env[b][cI] ? atk : rel); }
                    const double v = totf[cI].run(x, ct), e = v * v; tot[cI] += (e - tot[cI]) * (e > tot[cI] ? atk : rel);
                }
                double y = x;
                for (int b = 0; b < 2; ++b) y = f[b][cI].run(y, c[b]);
                ch[cI][i] = float(y * trim);
            }
        }
    }
};
} // namespace air
