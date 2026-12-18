// Optional host A/B, not a timing gate in CI. Put the reference voices.h
// in build/before and compile with -Ibuild -Iandroid/app/src/main/cpp.
#define FingerVoices ReferenceVoices
#include "before/voices.h"
#undef FingerVoices
#include "voices.h"
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>

namespace {
constexpr int block=240, blocks=1000, trials=21;
float carrier[block],pitch[block];
volatile float sink;

// Sweep all masks, including widely separated active channels. Then give
// every voice time to release fully before attacking again at another rate.
void compare() {
    ReferenceVoices before;
    FingerVoices after;
    int samples=0;
    for(int rate:{8000,44100,48000,96000}) {
        for(int k=0;k<1300;k++) {
            float accents[10]{};
            const int mask=(k*613)%1024;
            for(int i=0;i<10;i++) if(mask&(1<<i)) accents[i]=.1f*(i+1);
            if(k==1024) { accents[0]=NAN; accents[1]=INFINITY; accents[9]=-1; }
            const float* targets=k<=1024 ? accents : nullptr;
            before.prepare(rate,targets);
            after.prepare(rate,targets);
            for(int j=0;j<block;j++) {
                const float hz=pitch[j]*(k%7+1);
                const float x=before.mix(carrier[j],hz), y=after.mix(carrier[j],hz);
                assert(std::isfinite(x) && std::memcmp(&x,&y,sizeof x)==0);
                ++samples;
            }
        }
    }
    std::printf("PASS. %d bit-identical samples across four rates.\n",samples);
}

template<class Mixer> double measure(int mask) {
    Mixer voices;
    float accents[10]{},sum=0;
    for(int i=0;i<10;i++) if(mask&(1<<i)) accents[i]=.6f;
    const auto start=std::chrono::steady_clock::now();
    for(int k=0;k<blocks;k++) {
        voices.prepare(48000,accents);
        for(int j=0;j<block;j++) sum+=voices.mix(carrier[j],pitch[j]);
    }
    const auto elapsed=std::chrono::steady_clock::now()-start;
    sink=sum;
    return std::chrono::duration<double,std::nano>(elapsed).count()/(blocks*block);
}
}

int main() {
    for(int j=0;j<block;j++) {
        carrier[j]=std::sin(.025f*j);
        pitch[j]=120.f+.4f*j;
    }
    compare();
    for(int mask:{0,1,512,31,992,1023}) {
        std::array<double,trials> a{},b{};
        measure<ReferenceVoices>(mask); measure<FingerVoices>(mask);
        for(int i=0;i<trials;i++) {
            if(i%2==0) a[i]=measure<ReferenceVoices>(mask);
            b[i]=measure<FingerVoices>(mask);
            if(i%2!=0) a[i]=measure<ReferenceVoices>(mask);
        }
        std::sort(a.begin(),a.end()); std::sort(b.begin(),b.end());
        std::printf("mask=%4d ns/sample p50 %.3f -> %.3f (%+.1f%%), p95 %.3f -> %.3f\n",
                    mask,a[10],b[10],100*(b[10]/a[10]-1),a[19],b[19]);
    }
}
