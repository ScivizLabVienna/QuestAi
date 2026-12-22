#pragma once
#include "material.h"
namespace skin {
// Tiny struck-glass bank. One continuous phase per partial; no sample files.
class Chimes {
    float p[10]{},a[10]{},goal[10]{},inv=0,attack=0,release=0;
    static float wave(float phase) {
        float x=phase*2-1;
        float v=4*x*(1-(x<0?-x:x));
        return v*(.775f+.225f*(v<0?-v:v));
    }
public:
    static constexpr int count=10;
    void prepare(float rate,const float* finger) {
        inv=1/(rate>=8000?rate:48000);
        attack=inv*199.f;release=inv*16.f;
        for(int i=0;i<10;++i) goal[i]=finger?sat(finger[i]):0;
    }
    float mix(float base,float hz) {
        constexpr float notes[]={1,1.5f,2,2.25f,3,1.25f,1.875f,2.5f,3.75f,4.5f};
        float value=.18f*base,den=.30f;
        for(int i=0;i<10;++i){
            float g=goal[i];a[i]+=(g-a[i])*(g>a[i]?attack:release);
            if(a[i]<1e-5f && g==0){a[i]=0;continue;}
            float step=hz*inv*notes[i];
            if(!(step>0 && step<.46f)) continue;
            p[i]+=step;if(p[i]>=1)p[i]-=1;
            float s=wave(p[i]);
            float overtone=step<.215f?.26f*g:0.f;
            value+=a[i]*s*(1-overtone+overtone*(1-2*s*s));den+=a[i];
        }
        return value/den;
    }
};
} // namespace skin
