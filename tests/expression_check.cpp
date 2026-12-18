#include "expression.h"
#include <cassert>
#include <cstdio>

int main(){
    ArtPose p{};
    p.head=p.left=p.right=true; p.qw=1;
    p.lx=-.25f;p.rx=.25f;p.ly=p.ry=-.20f;p.lz=p.rz=-.4f;
    p.lnormalX=1;p.rnormalX=-1;p.lorient=p.rorient=true;
    p.lshape=p.rshape=true;p.lopen=p.ropen=1;
    constexpr float dt=1.f/72;
    auto a=expression::sample(p,p,dt,0);
    assert(a.x[INWARD]==1 && a.x[HANDS]==1 && a.x[SPAN]==.5f && a.x[PINCH]==0);
    ArtPose r=p;
    r.ry+=.25f;r.rx+=.1f;
    auto b=expression::sample(r,p,dt,1);
    assert(b.x[TILT]>.6f && b.x[LIFT]>a.x[LIFT] && b.side>0 && b.x[HAND_SPEED]>0);
    r.right=false;
    auto one=expression::sample(r,p,dt,0);
    assert(one.side<0 && one.x[SPAN]==0 && one.x[TILT]==.5f && one.x[INWARD]==.5f);
    assert(one.x[HANDS]==.5f && one.x[HAND_SPEED]==0);
    r.left=false;
    auto none=expression::sample(r,p,dt,0);
    assert(none.x[HANDS]==0 && !none.side && none.x[OPENNESS]==.5f);
    assert(none.x[REACH]==.5f && none.x[LIFT]==.5f && none.x[PINCH]==0);
    // Even in a partial skeleton, each tracked tip can play its own channel.
    for(int style=0;style<2;style++)for(int i=0;i<10;i++){
        auto now=r,prev=r;
        auto& tip=now.joints[i/5][(i%5+1)*5];
        tip.position=true;tip.z=-.42f;
        prev=now;tip.x+=.025f;
        auto move=expression::sample(now,prev,dt,style);
        assert(move.x[FINGER_SPEED]>.7f && move.x[PINCH]==0);
        for(int j=0;j<10;j++)assert(j==i?move.accents[j]>.15f:move.accents[j]==0);
        auto afterGap=expression::sample(now,r,dt,style);
        assert(afterGap.x[FINGER_SPEED]==0 && afterGap.accents[i]==0);
        assert(expression::sample(now,prev,1.f,style).x[FINGER_SPEED]==0);
    }
    std::puts("PASS. Palm transforms, hand loss, ten isolated tip channels in both artworks, no pinch.");
}
