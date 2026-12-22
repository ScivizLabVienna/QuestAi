#include "membrane_trace.h"
#include "chimes.h"
#include "nacre.h"
#include "ember.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>
#include <initializer_list>
using namespace rehearsal;

static void fingertip(const Model& m,int index,float hz){
    Body b{}; Frame f=blank();float dt=1/hz;
    auto tick=[&](float d){
        f.pad[index]={rest+V{0,0,d},.009f,true};
        b.step(m,f,dt);
    };
    tick(.156f);tick(.132f);assert(!b.contacts&&b.ring==0);
    tick(.117f);assert(b.contacts==1u<<index && b.ring>.1f);
    float a=0,c=0;V front=b.surface({0,0,1},a),back=b.surface({0,0,-1},c);
    assert(front.z-b.center.z<radius-.0005f && a>c && c==0);
    assert(std::fabs(b.center.z-back.z-radius)<1e-5f && b.velocity.z<0);
    for(int j=0;j<10;++j) assert((b.accents[j]>0)==(j==index));
    f.pad[index]={};b.step(m,f,dt);assert(b.contacts==0);
    for(int k=0;k<hz*5;++k)b.step(m,f,dt);
    assert(!b.ring && b.accents[index]==0 && norm(b.center-rest)<.001f);
    // Missing and non-finite data cannot seed a velocity or fresh attack.
    tick(std::numeric_limits<float>::quiet_NaN());tick(.11f);assert(!b.ring);
    b.step(m,f,.12f);assert(norm(b.velocity)==0 && !b.ring);
}
static void hold(const Model& m,float hz){
    Body b{};Frame f=blank();float dt=1/hz;
    auto step=[&](float x,float gap){pair(f,0,rest+V{x,0,0},gap);b.step(m,f,dt);};
    step(-.24f,.078f);step(-.24f,.021f);assert(!b.grip[0].mode);
    step(-.11f,.07f);step(-.11f,.022f);assert(b.grip[0].mode==Grip::pinch);
    for(int k=1;k<=12;++k)step(-.11f-dt*.72f*k,.022f);
    auto held=b;
    step(-.11f-dt*.72f*13,.068f);assert(!b.grip[0].mode && b.velocity.x<-.48f);
    held.step(m,blank(),dt);assert(!held.grip[0].mode && norm(held.velocity)<.06f);
    Body head{};head.step(m,blank(),dt);
    auto moved=blank();moved.head.x=.24f;moved.forward={1,0,0};head.step(m,moved,dt);
    assert(norm(head.center-rest)<1e-6f);
    head.start(moved.head,moved.forward);assert(norm(head.center-V{.71f,-.105f,0})<1e-5f);
}
static float play(const Model& m,const char* name){
    Body b{};float travel=0,stretch=0,lift=0,throwSpeed=0,maxDelta=0,peak=0,deepest=0;
    int previous=-1,counts[3]{};Chimes audio;
    for(int k=0;k<1080;++k){
        V old=k?b.center:rest;
        b.step(m,sample(k),1.f/90.f);
        float delta=norm(b.center-old);maxDelta=maxf(maxDelta,delta);
        assert(delta<=2.4f/90+.00001f && sane(b.center));
        audio.prepare(48000,b.accents);
        for(int j=0;j<534;++j){float u=audio.mix(.64f,112+177*b.response.pitch)*b.ring;
            assert(std::isfinite(u)&&std::fabs(u)<=1);peak=maxf(peak,std::fabs(u));}
        int held=int(b.grip[0].mode!=Grip::free)+int(b.grip[1].mode!=Grip::free);
        ++counts[held];
        if(held!=previous){std::printf("%d hold %d v %.3f x %.3f y %.3f\n",k,held,b.velocity.x,b.center.x,b.center.y);previous=held;}
        if(k<170){travel=maxf(travel,norm(b.center-rest));deepest=maxf(deepest,b.touch[6].dent);}
        if(k>250&&k<320)lift=maxf(lift,b.center.y-rest.y);
        if(k>=475&&k<=609)stretch=maxf(stretch,b.stretch);
        if(k>814&&k<844&&!held)throwSpeed=maxf(throwSpeed,-b.velocity.x);
    }
    std::printf("%s: peak dent %.2f mm, poke travel %.1f mm, lift %.1f mm, stretch %.3f, throw %.3f m/s; max delta %.2f mm, audio peak %.3f; free/one/two %d/%d/%d\n",name,deepest*1000,travel*1000,lift*1000,stretch,throwSpeed,maxDelta*1000,peak,counts[0],counts[1],counts[2]);
    assert(lift>.06f && stretch>.48f && throwSpeed>.45f && deepest>.006f && peak>.05f);
    return travel;
}
int main(){
    for(auto m:{&nacre,&ember}) for(float rate:{60.f,72.f,90.f,120.f}) {
        for(int i=0;i<10;++i) fingertip(*m,i,rate);
        hold(*m,rate);
    }
    float a=play(nacre,"Nacre"),b=play(ember,"Ember");
    assert(a>b*1.12f);
    std::puts("PASS: isolated contacts, gap, loss vs release, reach, anchors, model ablation, chimes");
}
