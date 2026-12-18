#pragma once
#include <algorithm>
#include <cmath>

// State belongs to one focused audio session. The renderer never touches it.
class FingerVoices {
public:
    static constexpr int count=10;

    FingerVoices() {
        for(int i=0;i<points;++i) wave[i]=std::sin(6.28318530718f*i/points);
    }

    // Take one snapshot per audio block. Null or untracked digits release.
    void prepare(float rate,const float* accents) {
        if(!std::isfinite(rate) || rate<1.f) rate=48000.f;
        invRate=1.f/rate;
        attack=1.f-std::exp(-invRate/.012f);
        release=1.f-std::exp(-invRate/.045f);
        // A silent voice cannot wake until the next snapshot. Include release
        // tails, and keep the original summation order for every active digit.
        first=count;
        end=0;
        for(int i=0;i<count;++i) {
            const float a=accents ? accents[i] : 0.f;
            target[i]=std::isfinite(a) ? std::clamp(a,0.f,1.f) : 0.f;
            if(target[i]!=0.f || envelope[i]!=0.f) {
                first=std::min(first,i);
                end=i+1;
            }
        }
    }

    // Input is the original unit sine, before the master gain envelope.
    // Divide by the sum of weights to keep every combination within its peak.
    float mix(float base,float hz) {
        float weight=1.f, sum=base;
        for(int i=first;i<end;++i) {
            float& a=envelope[i];
            if(a==0.f && target[i]==0.f) continue;
            a+=(target[i]-a)*(target[i]>a ? attack : release);
            if(a<1e-5f && target[i]==0.f) { a=0.f; continue; }
            const float step=hz*invRate*ratios[i];
            // Fade out high partials below Nyquist on low-rate devices.
            if(!(step>0.f && step<.48f)) continue;
            phase[i]+=step;
            if(phase[i]>=1.f) phase[i]-=1.f;
            const float pos=phase[i]*points;
            const int j=int(pos);
            const float s=wave[j]+(pos-j)*(wave[j+1]-wave[j]);
            const float w=.18f*a*std::min(1.f,(.48f-step)*12.5f);
            sum+=w*s;
            weight+=w;
        }
        return sum/weight;
    }

private:
    // Two octaves of a just-intonation pentatonic scale. Left thumb to
    // little finger, then right thumb to little finger.
    static constexpr float ratios[count]={9.f/8,5.f/4,3.f/2,5.f/3,2,9.f/4,5.f/2,3,10.f/3,4};
    static constexpr int points=512;
    float wave[points+1]{}; // Duplicate the zero crossing for interpolation.
    float phase[count]{},envelope[count]{},target[count]{};
    int first=count,end=0;
    float invRate=0,attack=0,release=0;
};
