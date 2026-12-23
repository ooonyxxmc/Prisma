// SPDX-License-Identifier: GPL-3.0-only
// Ritmo de repintura dos paineis (065). Uma pintura completa custa de 16 a 42 ms (bancada, 1x e 1,5x), e o temporizador
// pedia o editor inteiro a cada batida (16 a 50 Hz) mesmo sem nada mudar: no REAPER a fila de mensagens nunca
// esvaziava e a interface do host parava (uma janela: de 129 para 2 ciclos em 4 s; duas: 23 s presa).
// Regra: o temporizador so pede pintura quando muda o que o painel mostra (parametros, mouse, tamanho, contadores do
// proprio painel) ou quando ha som na entrada ou na saida (e ate 5 s depois, para os medidores e caudas descerem), e
// nunca antes de passar o triplo do custo da ultima pintura: o host fica com pelo menos 2/3 da thread da interface.
// Parado, o painel ainda pinta uma vez por segundo: estado interno que a assinatura nao ve aparece no maximo 1 s depois.
// O limite vale tambem para o conjunto: um portao comum a todas as janelas Prisma do processo (memoria com nome por
// processo, porque cada plugin e uma DLL com as suas variaveis) faz que, depois de qualquer pintura de custo C, nenhuma
// outra janela pinte antes de 3C. Sete janelas abertas tocando travavam a interface sem ele.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <cwchar>
#if JUCE_WINDOWS
// So as tres funcoes do kernel32, com os tipos do windows.h (que aqui traria macros como near, far e small).
struct _SECURITY_ATTRIBUTES;
extern "C" __declspec(dllimport) void* __stdcall CreateFileMappingW(void*, _SECURITY_ATTRIBUTES*, unsigned long, unsigned long, unsigned long, const wchar_t*);
extern "C" __declspec(dllimport) void* __stdcall MapViewOfFile(void*, unsigned long, unsigned long, unsigned long, unsigned long long);
extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentProcessId();
#endif
namespace prisma::ui {
// Relogio do contador de alta resolucao do sistema: o mesmo em todas as DLLs do processo.
inline double agoraMs() { return juce::Time::getMillisecondCounterHiRes(); }
// Portao comum (em microssegundos do relogio acima): antes dele, nenhuma janela Prisma do processo pede pintura.
inline std::atomic<long long>& portao() {
    static std::atomic<long long> local{0};
#if JUCE_WINDOWS
    static std::atomic<long long>* comum = [] {
        wchar_t nome[64]; std::swprintf(nome, 64, L"Local\\PrismaRitmo-%lu", GetCurrentProcessId());
        void* h = CreateFileMappingW(reinterpret_cast<void*>(-1), nullptr, 0x04 /*PAGE_READWRITE*/, 0, 64, nome);
        void* v = h ? MapViewOfFile(h, 0x0002 | 0x0004 /*FILE_MAP_WRITE|READ*/, 0, 0, 64) : nullptr;
        return static_cast<std::atomic<long long>*>(v); // o handle fica aberto ate o fim do processo: a memoria e de todos
    }();
    if (comum) return *comum;
#endif
    return local;
}

// Na thread de audio: anota quando passou som (entrada no inicio do bloco, saida no fim). So le o buffer.
struct Atividade {
    std::atomic<double> ultimo{-1e12};
    void ouve(const juce::AudioBuffer<float>& b) {
        for (int c = 0; c < b.getNumChannels(); ++c)
            if (b.getMagnitude(c, 0, b.getNumSamples()) > 1e-6f) { ultimo.store(agoraMs(), std::memory_order_relaxed); return; }
    }
    bool recente(double ms = 5000) const { return agoraMs() - ultimo.load(std::memory_order_relaxed) < ms; }
    struct Escuta {
        Atividade& a; const juce::AudioBuffer<float>& b;
        Escuta(Atividade& x, const juce::AudioBuffer<float>& y) : a(x), b(y) { a.ouve(b); }
        ~Escuta() { a.ouve(b); }
    };
};

struct Assinatura {
    uint64_t h = 1469598103934665603ull;
    Assinatura& operator<<(double x) { const float f = float(x); uint32_t u; std::memcpy(&u, &f, 4); h = (h ^ u) * 1099511628211ull; return *this; }
};
// O que todo painel mostra: valores dos parametros, tamanho e o mouse sobre ele (realce de hover e arraste).
inline uint64_t estado(juce::Component& ed, juce::AudioProcessor& proc, std::initializer_list<double> extras = {}) {
    Assinatura a;
    for (auto* p : proc.getParameters()) a << p->getValue();
    a << ed.getWidth() << ed.getHeight();
    if (ed.isMouseOverOrDragging(true)) { const auto m = ed.getMouseXYRelative(); a << m.x << m.y << double(juce::ModifierKeys::currentModifiers.getRawFlags()); }
    else a << -1.0;
    for (double x : extras) a << x;
    return a.h;
}
inline uint64_t estado(juce::AudioProcessorEditor& ed, std::initializer_list<double> extras = {}) { return estado(ed, ed.processor, extras); }

struct Ritmo {
    double custo = 0, proxima = 0, ultima = -1e12; uint64_t mostrado = 0; bool pintou = false;
    struct Cronometro {
        Ritmo& r; double t0 = agoraMs();
        ~Cronometro() { const double ms = agoraMs() - t0; r.custo = r.custo <= 0 ? ms : .7 * r.custo + .3 * ms; }
    };
    Cronometro mede() { return Cronometro{*this}; }
    // sig: estado(...) do painel; som: Atividade::recente() do processador
    bool pede(uint64_t sig, bool som) {
        const double t = agoraMs();
        if (pintou && !som && sig == mostrado && t - ultima < 1000) return false;
        if (t < proxima) return false;
        auto& g = portao(); const long long us = (long long)(t * 1000);
        if (us < g.load(std::memory_order_relaxed)) return false;
        g.store(us + (long long)(3000 * custo), std::memory_order_relaxed);
        pintou = true; mostrado = sig; ultima = t; proxima = t + 3 * custo; return true;
    }
};
}
