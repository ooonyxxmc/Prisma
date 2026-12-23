// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <atomic>
#include <complex>
#include <algorithm>
#include <cmath>
namespace sibilant {
// One producer, one UI reader. Only copy input on request, never wait for paint.
struct Tap {
    static constexpr int N=2048;
    enum State { idle, requested, ready };
    std::atomic<int> state{idle};
    static_assert(std::atomic<int>::is_always_lock_free);
    std::array<float,N> l{},r{};
    int used=0;
    double rate=48000, frameRate=48000;
    void feed(const float* left,const float* right,int frames) noexcept {
        if(state.load(std::memory_order_acquire)!=requested || frames<=0)return;
        if(!used || rate!=frameRate){used=0; frameRate=rate;}
        int n=std::min(frames,N-used);
        std::copy_n(left,n,l.data()+used);
        std::copy_n(right,n,r.data()+used);
        used+=n;
        if(used==N){used=0;state.store(ready,std::memory_order_release);}
    }
    void request(){
        int expected=idle;
        state.compare_exchange_strong(expected,requested);
    }
};
struct Spectrum {
    static constexpr int N=Tap::N;
    using Complex=std::complex<float>;
    std::array<Complex,N> work{};
    std::array<Complex,N/2> roots{};
    std::array<float,N> window{};
    std::array<float,N/2+1> bins{};
    float hz=48000.f/N;
    Spectrum(){
        bins.fill(-120);
        for(int i=0;i<N;i++){
            float a=6.28318530718f*i/N;
            window[i]=.5f-.5f*std::cos(a);
            if(i<N/2)roots[i]=std::polar(1.f,-a);
        }
    }
    // Hann window. Pack stereo as real/imaginary, then separate before taking peaks.
    bool update(Tap& tap){
        if(tap.state.load(std::memory_order_acquire)!=Tap::ready){tap.request();return false;}
        hz=float(tap.frameRate)/N;
        for(int i=0;i<N;++i)work[i]=Complex(tap.l[i],tap.r[i])*window[i];
        tap.state.store(Tap::requested,std::memory_order_release);
        for(int i=1,j=0;i<N;i++){
            int bit=N/2;
            while(j&bit){j^=bit;bit>>=1;}
            j^=bit;
            if(i<j)std::swap(work[i],work[j]);
        }
        for(int length=2;length<=N;length*=2)
            for(int i=0;i<N;i+=length)
                for(int k=0;k<length/2;++k){
                    auto a=work[i+k], b=work[i+k+length/2]*roots[k*(N/length)];
                    work[i+k]=a+b;work[i+k+length/2]=a-b;
                }
        for(int i=1;i<=N/2;++i){
            const auto a=work[i],b=std::conj(work[N-i]);
            const float power=std::max(std::norm(a+b),std::norm(a-b))*(i==N/2?1.f:4.f)/(N*N);
            const float db=10*std::log10(std::max(1.e-12f,power));
            bins[i]=std::max(db,bins[i]-5);
        }
        return true;
    }
};
}
