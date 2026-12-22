#pragma once
#include "membrane.h"
// Deliberately arithmetic-only. This identical input drives the freestanding
// image and the host reference. No trajectory files, devices or clock needed.
namespace rehearsal {
using namespace skin;
constexpr V rest{0,-.105f,-.47f};
inline Frame blank(){Frame f{};f.forward={0,0,-1};return f;}
inline void pair(Frame& f,int h,V mid,float gap){
    f.pad[h*5]={mid-V{0,gap*.5f,0},.009f,true};
    f.pad[h*5+1]={mid+V{0,gap*.5f,0},.009f,true};
}
inline float ramp(int k,int a,int b){float s=sat(float(k-a)/(b-a));return s*s*(3-2*s);}
// 12 seconds at 90 samples/sec. Includes rest, poke, scoop, two-hand
// stretching, a one-hand throw, then tracking loss while carrying.
inline Frame sample(int k){
    Frame f=blank();
    if(k>=36 && k<170) {
        float d=ramp(k,40,89)-ramp(k,106,155);
        f.pad[6]={rest+V{.205f-.168f*d,.022f,.138f-.069f*d},.009f,true};
    }
    if(k>=200 && k<345){
        float d=ramp(k,202,256);float lift=ramp(k,255,309);
        f.pad[10]={rest+V{-.065f+.064f*d,-.234f+.114f*d+.126f*lift,.014f},.023f,true};
        f.palmUp[0]=1-ramp(k,310,329);
    }
    if(k>=427 && k<649){
        float aperture=ramp(k,451,476)-ramp(k,590,611);
        float s=.16f-.048f*ramp(k,430,462)+.107f*ramp(k,477,537)-.026f*ramp(k,561,605)+.10f*ramp(k,609,647);
        for(int i=0;i<2;++i){float side=i?1.f:-1.f;
            pair(f,i,rest+V{side*s,side*.038f*ramp(k,512,577),.008f},.083f-.064f*aperture);}
    }
    if(k>=720 && k<=844){
        float d=ramp(k,721,758);float toss=ramp(k,803,844);
        pair(f,1,rest+V{.211f-.102f*d-.037f*ramp(k,765,803)-.31f*toss,.068f*toss,.018f},
             .084f-.065f*ramp(k,743,772)+.065f*ramp(k,817,839));
    }
    if(k>=980 && k<1050){
        pair(f,0,rest+V{-.149f+.045f*ramp(k,980,1001),.124f*ramp(k,1028,1069),.012f},
             .08f-.06f*ramp(k,995,1024));
    }
    return f;
}
} // namespace rehearsal
