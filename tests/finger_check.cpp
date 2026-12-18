#include "fingers.h"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
constexpr float dt=1.f/72.f;
constexpr int tip(int i) { return 5+5*(i%5); }
bool near(float a,float b) { return std::fabs(a-b)<.0001f; }

ArtPose open_hands() {
    ArtPose p{};
    p.left=p.right=p.lorient=p.rorient=true;
    p.lnormalZ=p.rnormalZ=1;
    for(int s=0;s<2;++s) {
        ArtJoint* j=p.joints[s];
        const float side=s?1.f:-1.f;
        j[1].position=true;
        j[1].x=side*.2f;
        j[1].z=-.4f;
        for(int i=0;i<5;++i) {
            const int t=tip(i);
            for(int k=t-(i?4:3);k<=t;++k) {
                j[k].x=side*(.2f+.022f*(i-2));
                j[k].y=.15f-.025f*(t-k)-(i?0:.065f);
                j[k].z=-.4f;
                j[k].radius=.009f;
                j[k].position=true;
            }
        }
    }
    return p;
}

void isolation() {
    const ArtPose flat=open_hands();
    for(int i=0;i<10;++i) {
        ArtPose p=flat;
        ArtJoint* j=p.joints[i/5]+tip(i);
        // Two right-angle bends at the last two joints of just one digit.
        j[-1].y=j[-2].y; j[-1].z+=.025f;
        j[0].y=j[-2].y-.025f; j[0].z+=.025f;
        const Fingers bent=track_fingers(p,flat,dt);
        for(int k=0;k<10;++k) {
            const Finger& f=bent.f[k];
            assert(f.tip && f.shape && f.splayValid && f.contactValid);
            assert(near(f.curl,k==i?1.f:0.f));
            assert(near(f.splay,0));
            if(k!=i) assert(!f.vx && !f.vy && !f.vz);
        }
        // Rotate the straight chain laterally, preserving every bone length.
        p=flat;
        for(int n=-2;n<=0;++n) {
            const float length=.025f*(n+3);
            j[n].x=j[-3].x+length*.6f;
            j[n].y=j[-3].y+length*.8f;
        }
        const Fingers fan=track_fingers(p,flat,dt);
        for(int k=0;k<10;++k) {
            const Finger& f=fan.f[k];
            assert(f.shape && near(f.curl,0.f) && f.splayValid);
            assert(k==i?f.splay>.4f:near(f.splay,0.f));
        }
        p=flat;
        j->position=false;
        const Fingers lost=track_fingers(p,flat,dt);
        for(int k=0;k<10;++k) {
            const Finger& f=lost.f[k];
            assert(f.tip==(k!=i) && f.shape==(k!=i) && f.splayValid);
            const bool missingThumb=(i%5==0 && i/5==k/5);
            assert(f.contactValid==(k!=i && !missingThumb));
        }
    }
}

void proximity() {
    const ArtPose flat=open_hands();
    for(int i=0;i<10;++i) if(i%5) {
        ArtPose p=flat;
        const int thumb=5*(i/5);
        ArtJoint& j=p.joints[i/5][tip(i)];
        j=p.joints[i/5][5];
        j.x+=.016f;
        p.joints[i/5][tip(i)-1].position=false;
        const Fingers contact=track_fingers(p,flat,dt);
        assert(!contact.f[i].shape && contact.f[i].tip && contact.f[i].splayValid);
        for(int k=0;k<10;++k) {
            assert(contact.f[k].contactValid);
            assert(near(contact.f[k].contact,(k==i || k==thumb)?1.f:0.f));
        }
        j.x+=.017f;
        const Fingers half=track_fingers(p,flat,dt);
        assert(near(half.f[i].contact,.5f) && near(half.f[thumb].contact,.5f));
    }
}

void validity() {
    const ArtPose flat=open_hands();
    ArtPose p=flat;
    p.lorient=false;
    assert(track_fingers(p,flat,dt).f[1].splayValid); // tracked geometric plane
    p.joints[0][1].position=false;
    const Fingers noPlane=track_fingers(p,flat,dt);
    assert(!noPlane.f[1].splayValid && noPlane.f[1].shape && noPlane.f[6].splayValid);
    p=flat;
    p.joints[0][9]=p.joints[0][8]; // degenerate bone
    assert(!track_fingers(p,flat,dt).f[1].shape);
    p.joints[0][10].y=std::numeric_limits<float>::quiet_NaN();
    const Fingers invalid=track_fingers(p,flat,dt);
    assert(!invalid.f[1].tip && !invalid.f[1].contactValid && !invalid.f[1].shape);
    assert(invalid.f[0].contactValid && invalid.f[6].tip);
    const Fingers none=track_fingers(ArtPose{},flat,dt);
    for(const auto& f:none.f) assert(!f.tip && !f.shape && !f.contactValid && !f.splayValid);
}

void velocity() {
    const ArtPose flat=open_hands();
    ArtPose p=flat;
    auto& j=p.joints[1][25];
    j.x+=dt; j.y-=2*dt; j.z+=.5f*dt;
    const Finger f=track_fingers(p,flat,dt).f[9];
    assert(near(f.vx,1.f) && near(f.vy,-2.f) && near(f.vz,.5f));
    const auto stopped=[](Finger a){return a.tip && !a.vx && !a.vy && !a.vz;};
    for(float t:{0.f,-dt,.2f,std::numeric_limits<float>::quiet_NaN()})
        assert(stopped(track_fingers(p,flat,t).f[9]));
    assert(stopped(track_fingers(p,ArtPose{},dt).f[9]));
    j.x+=5.f*dt;
    const Finger fast=track_fingers(p,flat,dt).f[9];
    assert(near(fast.vx*fast.vx+fast.vy*fast.vy+fast.vz*fast.vz,25.f));
    j.x+=.8f;
    assert(stopped(track_fingers(p,flat,dt).f[9]));
}
}

int main() {
    isolation(); proximity(); validity(); velocity();
    std::puts("PASS. Ten fingers, curl, splay, opposition, partial tracking, gaps and speed limits.");
}
