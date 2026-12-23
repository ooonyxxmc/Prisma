// SPDX-License-Identifier: GPL-3.0-only
// Prisma Air: brilho em duas regioes independentes. Mid Air e um sino largo em 5 kHz; High Air, uma prateleira em 11 kHz.
// Duas abordagens, escolhidas por "dinamico": a estatica so equaliza; a dinamica reduz o reforco de cada regiao quando a propria
// regiao ja chega forte (sibilancia, prato), para iluminar a vogal sem somar aspereza. Com os dois em 0 dB e Trim em 0, a saida e a
// entrada, amostra por amostra.
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"
namespace air {
enum {MidAir, HighAir, Link, Trim, Count};
constexpr int BaseCount = Count; // gravados por posicao; parametro novo entra depois
struct Spec { const char* name; float lo, hi, def, step; };
constexpr Spec spec[] = {{"Mid Air", 0, 12, 0, .1f}, {"High Air", 0, 12, 0, .1f}, {"Link", 0, 1, 1, 1}, {"Trim", -12, 12, 0, .1f}};
constexpr double MID_HZ = 5000, MID_Q = .6, HIGH_HZ = 11000, HIGH_Q = .55;

struct Engine {
    bool dinamico = true;
    double sr = 48000, g[2] = {}, alvo[2] = {}, trim = 1, alvoTrim = 1, env[2][2] = {}, tot[2] = {}, k = 0, kTrim = 0, atk = 0, rel = 0;
    prism::Coef c[2]; prism::Filter f[2][2];       // [regiao][canal]
    prism::Coef d[2]; prism::Filter det[2][2];     // detector: passa-faixa na mesma regiao
    prism::Filter totf[2];                         // detector largo (passa-altas em 150 Hz) para a referencia
    prism::Coef ct; int tick = 0;
    void init(double rate) {
        { const bool din = dinamico; const double a = piso, b = r0, c = r1; *this = Engine{din}; piso = a; r0 = b; r1 = c; } sr = rate;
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
