#include "voices.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    constexpr int rate=48000;
    constexpr int expectedHz[]={135,150,180,200,240,270,300,360,400,480};
    static_assert(FingerVoices::count==10);
    // Measure each finger in isolation with a silent carrier.
    for(int digit=0;digit<10;++digit) {
        FingerVoices voices;
        float a[10]{};
        voices.prepare(rate,a);
        assert(voices.mix(.5f,120.f)==.5f);
        a[digit]=1.f;
        voices.prepare(rate,a);
        float last=0;
        int cycles=0;
        for(int i=0;i<rate;++i) {
            const float s=voices.mix(0.f,120.f);
            assert(std::abs(s-last)<.012f);
            if(last<=0.f && s>0.f) ++cycles;
            last=s;
        }
        assert(std::abs(cycles-expectedHz[digit])<=1);
        voices.prepare(rate,nullptr);
        for(int i=0;i<rate;++i) {
            const float s=voices.mix(0.f,120.f);
            assert(std::abs(s-last)<.012f);
            last=s;
        }
        assert(last==0.f && voices.mix(-.75f,120.f)==-.75f);
    }

    // Repeated snapshots with no hands must not cut off a release tail.
    // The same envelopes run continuously on the reference mixer.
    for(int digit:{0,4,5,9}) {
        FingerVoices reference,blocks;
        float a[10]{};
        a[digit]=1.f;
        for(int k=0;k<160;k++) {
            const float* gains=(k<4 || k==150) ? a : nullptr;
            if(k==0 || k==4 || k==150 || k==151) reference.prepare(rate,gains);
            blocks.prepare(rate,gains);
            for(int i=0;i<240;i++) {
                const float expected=reference.mix(.25f,120.f);
                assert(blocks.mix(.25f,120.f)==expected);
                if(k==5 && i==0) assert(expected!=.25f);
                if(k==149) assert(expected==.25f);
            }
        }
    }
    for(int sr:{8000,44100,48000,96000}) {
        FingerVoices voices;
        float a[10]={NAN,INFINITY,-1.f};
        voices.prepare(float(sr),a);
        assert(voices.mix(1.f,120.f)==1.f);
        for(int i=0;i<sr;++i) {
            if(i%240==0) {
                for(float& value:a) value=(i/240)%3==0 ? 0.f : 2.f;
                voices.prepare(float(sr),a);
            }
            const float s=voices.mix(i%2 ? 1.f : -1.f,40.f+i*1760.f/sr);
            assert(std::isfinite(s) && std::abs(s)<=1.f);
        }
    }
    std::puts("PASS. Ten independent pitches, smooth onset and release, bounded mix at four rates.");
}
