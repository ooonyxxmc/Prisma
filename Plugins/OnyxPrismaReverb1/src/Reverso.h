// SPDX-License-Identifier: GPL-3.0-only
// Reverse: grava um trecho da faixa, inverte, passa por um reverb longo e inverte de novo. O crescendo termina na primeira silaba.
// Quem grava e toca e o processBlock; quem calcula e a thread da interface (ou prepareToPlay, ao abrir o projeto).
#pragma once
#include "Engine.h"
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
namespace ox {
struct Reverso {
    static constexpr int MaxS = 12; // segundos de gravacao
    static constexpr int64_t Nada = INT64_MIN; // sem tempo do host
    struct Clip { std::vector<float> c[2]; double sr = 48000; int64_t inicio = Nada; int n() const { return int(c[0].size()); } };   // inicio: amostra do projeto
    struct Som { std::vector<float> c[2]; int64_t inicio = Nada; int cauda = 0; int n() const { return int(c[0].size()); } };          // cauda: amostras antes da primeira silaba
    struct Ajuste { float decay = 6, tone = 0, overlap = 30; int tipo = 0, de = 0, ate = 1000; bool operator==(const Ajuste& o) const { return decay == o.decay && tone == o.tone && overlap == o.overlap && tipo == o.tipo && de == o.de && ate == o.ate; } };

    double sr = 48000; Clip clip; std::shared_ptr<Som> som; Ajuste feito; bool velho = true;
    // gravacao: a thread de audio so escreve em fila[]; pega() copia depois que ela parou
    std::vector<float> fila[2]; std::atomic<int> gravados{0}; std::atomic<bool> gravando{false}, dentro{false}; std::atomic<int64_t> partida{Nada};
    juce::SpinLock troca; std::shared_ptr<Som> tocando; // o som trocado so e liberado fora da thread de audio
    std::atomic<int> ouvir{-1}, cursor{-1}; // ouvir: posicao da escuta avulsa
    int64_t pos = Nada; float volume = 0, ganho = 1; int64_t antes = Nada; float sobra = 0;

    void prepara(double taxa) { pos = antes = Nada; volume = sobra = 0; cursor = -1; if (taxa == sr) return; sr = taxa; gravando = false; gravados = 0; for (auto& f : fila) f.clear(); ouvir = -1; velho = true; }
    void comeca() { if (gravando) return; for (auto& f : fila) f.assign(size_t(MaxS * sr), 0.f); gravados = 0; partida = Nada; ouvir = -1; gravando = true; }
    // Para e guarda. Tira o silencio do comeco e do fim (abaixo de -50 dB do pico), deixando 5 ms antes da primeira silaba.
    bool termina() {
        if (fila[0].empty()) return false;
        gravando = false; while (dentro.load()) juce::Thread::yield();
        const int n = gravados; Clip k; k.sr = sr; float pico = 0; for (int i = 0; i < n; ++i) pico = std::max({pico, std::fabs(fila[0][size_t(i)]), std::fabs(fila[1][size_t(i)])});
        bool serve = n > int(.05 * sr) && pico > 1e-4f;
        if (serve) { int a = 0, b = n; auto cheio = [&](int i) { return std::max(std::fabs(fila[0][size_t(i)]), std::fabs(fila[1][size_t(i)])) > pico * .00316f; };
            while (a < b && !cheio(a)) ++a; while (b > a && !cheio(b - 1)) --b; a = std::max(0, a - int(.005 * sr)); b = std::min(n, b + int(.02 * sr));
            for (int c = 0; c < 2; ++c) k.c[c].assign(fila[c].begin() + a, fila[c].begin() + b);
            k.inicio = partida == Nada ? Nada : partida + a; clip = std::move(k); velho = true; }
        for (auto& f : fila) std::vector<float>().swap(f);
        return serve; }
    void limpa() { if (gravando) termina(); clip = Clip{}; som.reset(); publica(nullptr); velho = true; }

    static std::vector<float> taxa(const std::vector<float>& x, double de, double para) {
        if (de == para || x.empty()) return x; const double r = de / para; std::vector<float> y(size_t(x.size() / r)); const int n = int(x.size());
        for (size_t i = 0; i < y.size(); ++i) { const double p = i * r; const int k = int(p); auto v = [&](int j) { return x[size_t(std::clamp(j, 0, n - 1))]; }; y[i] = interp4(v(k - 1), v(k), v(k + 1), v(k + 2), float(p - k)); }
        return y; }
    void calcula(const Ajuste& q) {
        feito = q; velho = false; if (!clip.n()) { som.reset(); publica(nullptr); return; }
        std::vector<float> x[2] = {taxa(clip.c[0], clip.sr, sr), taxa(clip.c[1], clip.sr, sr)}; const int todo = int(x[0].size());
        const int a = std::clamp(int(int64_t(todo) * q.de / 1000), 0, todo - 1), b = std::clamp(int(int64_t(todo) * q.ate / 1000), a + 1, todo), n = b - a;
        const int cauda = int(sr * std::min(16.f, q.decay)), total = n + cauda, borda = std::min(n / 2, int(.003 * sr));
        auto s = std::make_shared<Som>(); for (int c = 0; c < 2; ++c) { s->c[c].assign(size_t(total), 0.f); for (int i = 0; i < n; ++i) { const float w = std::min({1.f, (i + 1.f) / (borda + 1), (n - i) / float(borda + 1)}); s->c[c][size_t(i)] = w * x[c][size_t(b - 1 - i)]; } }
        auto e = std::make_unique<Engine>(); e->init(float(sr)); float v[Count]; for (int i = 0; i < Count; ++i) v[i] = spec[i].def;
        v[Type] = float(q.tipo); v[Size] = 2; v[Pre] = 0; v[Decay] = 9; v[Time] = 100; v[Mix] = v[Amount] = 100; v[Return] = v[Dense] = 1; v[Comp] = 0; v[High] = q.tone * .5f; v[Width] = 130;
        const float bpm = 60 * beats[9] / std::clamp(q.decay, .5f, 16.f);
        for (int i = 0; i < total; i += 4096) e->process(&s->c[0][size_t(i)], &s->c[1][size_t(i)], std::min(4096, total - i), v, bpm);
        // Overlap: quanto do reverb continua por baixo da frase; em 0 ele sai em 30 ms depois da primeira silaba.
        const int fica = std::max(int(.03 * sr), int(.01f * q.overlap * n)); float pe = 1e-9f, ps = 1e-9f;
        for (int c = 0; c < 2; ++c) { std::reverse(s->c[c].begin(), s->c[c].end()); for (int i = 0; i < n; ++i) { pe = std::max(pe, std::fabs(x[c][size_t(a + i)])); const int k = std::min(i, fica); s->c[c][size_t(cauda + i)] *= .5f + .5f * std::cos(3.14159265f * k / fica); }
            for (int i = 0; i < std::min(total, 480); ++i) s->c[c][size_t(i)] *= i / 480.f; for (float z : s->c[c]) ps = std::max(ps, std::fabs(z)); }
        for (auto& c : s->c) for (float& z : c) z *= .7f * pe / ps; // com Level em 0 dB, o topo do crescendo fica 3 dB abaixo do pico da voz
        s->cauda = cauda; s->inicio = clip.inicio == Nada ? Nada : int64_t(clip.inicio * sr / clip.sr) + a - cauda; som = s; publica(s); }
    void publica(std::shared_ptr<Som> s) { std::shared_ptr<Som> velhoSom = s; { const juce::SpinLock::ScopedLockType l(troca); std::swap(tocando, velhoSom); } }

    // Audio. entrada e guardada antes do motor; saida soma depois. tempo: amostra do projeto no comeco do bloco, ou Nada com o host parado.
    void grava(const float* l, const float* r, int n, int64_t tempo) {
        dentro = true;
        if (gravando) { const int w = gravados, cabe = std::min(n, int(fila[0].size()) - w);
            if (!w) partida = tempo; if (cabe > 0) { std::memcpy(&fila[0][size_t(w)], l, sizeof(float) * size_t(cabe)); std::memcpy(&fila[1][size_t(w)], r ? r : l, sizeof(float) * size_t(cabe)); gravados = w + cabe; } }
        dentro = false; }
    void soma(float* l, float* r, int n, int64_t tempo, bool ligado, float nivel) {
        const juce::SpinLock::ScopedTryLockType trava(troca); if (!trava.isLocked() || !tocando) { cursor = -1; volume = sobra = 0; return; }
        const Som& s = *tocando; const int solo = ouvir; const bool toca = solo >= 0 || (ligado && tempo != Nada && s.inicio != Nada); const int64_t quer = solo >= 0 ? solo : toca ? tempo - s.inicio : Nada;
        if (toca && quer != pos) { antes = pos; sobra = volume; volume = 0; } // pulo da linha do tempo: 5 ms de cruzamento
        if (toca) pos = quer; const float passo = float(1 / (.005 * sr)); auto le = [&](int c, int64_t i) { return i >= 0 && i < s.n() ? s.c[c][size_t(i)] : 0.f; };
        if (!toca && volume <= 0 && sobra <= 0) { cursor = -1; pos = Nada; ganho = nivel; return; }
        for (int i = 0; i < n; ++i) { volume = std::clamp(volume + (toca ? passo : -passo), 0.f, 1.f); sobra = std::max(0.f, sobra - passo); ganho += .002f * (nivel - ganho);
            for (int c = 0; c < 2; ++c) if (float* y = c ? r : l) y[i] += ganho * ((r ? le(c, pos) : .5f * (le(0, pos) + le(1, pos))) * volume + (sobra > 0 ? (r ? le(c, antes) : .5f * (le(0, antes) + le(1, antes))) * sobra : 0.f));
            ++pos; if (antes != Nada) ++antes; }
        cursor = pos >= 0 && pos < s.n() ? int(pos) : -1; if (solo >= 0) { int espera = solo; ouvir.compare_exchange_strong(espera, pos < s.n() ? int(pos) : -1); } }

    // Estado: vai depois do estado comum, com o tamanho e a marca no fim. 16 bits, so o que foi gravado.
    static constexpr int marca = 0x53525652;
    void salva(juce::MemoryBlock& b) const { if (!clip.n()) return; juce::MemoryOutputStream o; o.writeDouble(clip.sr); o.writeInt64(clip.inicio); o.writeInt(clip.n());
        for (auto& c : clip.c) for (float z : c) o.writeShort(short(std::lround(std::clamp(z / 4.f, -1.f, 1.f) * 32767))); const int t = int(o.getDataSize()); o.writeInt(t); o.writeInt(marca); b.append(o.getData(), o.getDataSize()); }
    // Devolve quantos bytes sao do estado comum.
    int le(const void* d, int n) { clip = Clip{}; velho = true; if (n < 28) return n; const char* p = static_cast<const char*>(d); int m, t; std::memcpy(&m, p + n - 4, 4); std::memcpy(&t, p + n - 8, 4);
        if (m != marca || t < 20 || t > n - 8) return n; juce::MemoryInputStream s(p + n - 8 - t, size_t(t), false); Clip k; k.sr = s.readDouble(); k.inicio = s.readInt64(); const int q = s.readInt();
        if (!(k.sr >= 8000 && k.sr <= 400000) || q < 1 || int64_t(q) * 4 + 20 != t) return n - 8 - t;
        for (auto& c : k.c) { c.resize(size_t(q)); for (float& z : c) z = s.readShort() * (4.f / 32767); } clip = std::move(k); return n - 8 - t; }
    // WAV de 32 bits em ponto flutuante, estereo.
    bool exporta(const juce::File& f, float nivel) const { if (!som) return false; f.getParentDirectory().createDirectory(); juce::FileOutputStream o(f); if (!o.openedOk()) return false; o.setPosition(0); o.truncate(); const int n = som->n(), bytes = n * 8, fs = int(sr);
        o.write("RIFF", 4); o.writeInt(36 + bytes); o.write("WAVEfmt ", 8); o.writeInt(16); o.writeShort(3); o.writeShort(2); o.writeInt(fs); o.writeInt(fs * 8); o.writeShort(8); o.writeShort(32); o.write("data", 4); o.writeInt(bytes);
        std::vector<float> z(size_t(n) * 2); for (int i = 0; i < n; ++i) { z[size_t(i) * 2] = nivel * som->c[0][size_t(i)]; z[size_t(i) * 2 + 1] = nivel * som->c[1][size_t(i)]; } o.write(z.data(), z.size() * 4); o.flush(); return !o.getStatus().failed(); }
};
}
