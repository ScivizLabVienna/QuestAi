// Synthetic origin changes, no runtime or headset. Exercise the same event
// timing and motion feature extraction as the active OpenXR update.
#include "local_space.h"
#include "performance.h"
#include "expression.h"
#include <cassert>
#include <cstdio>

namespace {
void timing() {
    LocalSpaceChanges changes;
    const auto session=reinterpret_cast<XrSession>(&changes); // opaque test handle
    XrEventDataReferenceSpaceChangePending event{};
    event.type=XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING;
    event.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
    event.changeTime=100;
    changes.observe(session,event); // other session
    event.session=session;
    event.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_STAGE;
    changes.observe(session,event);
    assert(!changes.advance(100));
    event.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
    for(XrTime time:{500,200,200,300}) {
        event.changeTime=time;
        changes.observe(session,event); // poseValid=false still changes the origin
    }
    assert(!changes.advance(199));
    assert(changes.advance(200)); // inclusive; duplicate times coalesce
    assert(!changes.advance(201));
    assert(changes.advance(400)); // no sample at 300
    changes.observe(session,event); // a late duplicate must not mask real motion
    assert(!changes.advance(401));
    assert(changes.advance(500));
    assert(!changes.advance(501));
}

void translation(int style,int hz,int mask) {
    const float dt=1.f/hz;
    auto p=performance_pose(1.f);
    if(!(mask&1)) p.left=p.lorient=p.lshape=p.ltips=false;
    if(!(mask&2)) p.right=p.rorient=p.rshape=p.rtips=false;
    for(int s=0;s<2;s++) if(!(mask&(1<<s))) for(auto& j:p.joints[s]) j={};
    auto q=p;
    q.hx+=.025f; q.lx+=.025f; q.rx+=.025f;
    for(auto& hand:q.joints) for(auto& j:hand) if(j.position) j.x+=.025f;

    // Same physical pose, different origin. An unmarked shift is the old
    // behavior and also a positive control for actual movement.
    const auto rest=expression::sample(q,q,dt,style);
    const auto moved=expression::sample(q,p,dt,style);
    assert(moved.x[TRANSLATION]>0 && moved.x[HAND_SPEED]>0 && moved.x[FINGER_SPEED]>0);
    LocalSpaceChanges changes;
    const auto session=reinterpret_cast<XrSession>(&changes);
    XrEventDataReferenceSpaceChangePending event{};
    event.type=XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING;
    event.session=session;
    event.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
    event.changeTime=1000000000;
    event.poseValid=XR_TRUE;
    event.poseInPreviousSpace.orientation.w=1;
    event.poseInPreviousSpace.position.x=-.025f;
    changes.observe(session,event);
    p.localSpaceChanged=changes.advance(event.changeTime-1000000000/hz);
    assert(!p.localSpaceChanged);
    q.localSpaceChanged=changes.advance(event.changeTime);
    const auto reset=expression::sample(q,p,dt,style);
    for(int i=0;i<NIN;i++) assert(reset.x[i]==rest.x[i]);
    assert(reset.side==rest.side && reset.x[PINCH]==0);
    float excess=0,remaining=0;
    for(int i=0;i<10;i++) {
        const bool present=mask&(1<<(i/5));
        assert(reset.digits.f[i].tip==present);
        assert(reset.accents[i]==rest.accents[i]);
        if(present) assert(moved.accents[i]>rest.accents[i]);
        excess=std::max(excess,moved.accents[i]-rest.accents[i]);
        remaining=std::max(remaining,std::fabs(reset.accents[i]-rest.accents[i]));
    }
    if(mask==3) std::printf("style=%d hz=%d peak excess %.6f -> %.6f (10 digits)\n",style,hz,excess,remaining);
    // The marker on the previous pose must not suppress the next movement.
    p.localSpaceChanged=changes.advance(event.changeTime+1000000000/hz);
    const auto resumed=expression::sample(p,q,dt,style);
    assert(resumed.x[TRANSLATION]>0 && resumed.x[HAND_SPEED]>0 && resumed.x[FINGER_SPEED]>0);
}
}

int main() {
    timing();
    for(int style:{0,1}) for(int hz:{72,90}) {
        for(int mask:{1,2,3}) translation(style,hz,mask);
        ArtPose p{}; p.head=true; p.qw=1;
        auto q=p; q.qw=std::cos(.01f); q.qy=std::sin(.01f);
        assert(expression::sample(q,p,1.f/hz,style).x[TURN]>0);
        q.localSpaceChanged=true;
        assert(expression::sample(q,p,1.f/hz,style).x[TURN]==0);
    }
    std::puts("PASS. LOCAL changes break motion history once, preserving posture and subsequent motion.");
}
