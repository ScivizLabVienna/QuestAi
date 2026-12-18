#pragma once
#include "hand_tracking.h"
#include <cmath>

// Synthetic, ten-second looping rehearsal. All dimensions in metres.
// The mock ends at the joint API, so every example uses the runtime decoder.
namespace performance_fixture {
using V=XrVector3f;
using Q=XrQuaternionf;
constexpr float pi=3.14159265359f;
inline Q compose(Q a,Q b){
    return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
            a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
}
inline Q pitch(float r){ return {std::sin(r*.5f),0,0,std::cos(r*.5f)}; }
inline Q yaw(float r){ return {0,std::sin(r*.5f),0,std::cos(r*.5f)}; }
inline Q roll(float r){ return {0,0,std::sin(r*.5f),std::cos(r*.5f)}; }
inline V offset(V p,Q q,V v){
    Q r=compose(compose(q,{v.x,v.y,v.z,0}),{-q.x,-q.y,-q.z,q.w});
    return {p.x+r.x,p.y+r.y,p.z+r.z};
}
// Periodic raised cosine with zero slope at each end.
inline float wave(float time,float center,float halfWidth){
    float u=std::remainder(time-center,10.f)/halfWidth;
    return std::fabs(u)>=1.f ? 0.f : .5f+.5f*std::cos(pi*u);
}
inline hand_tracking::Sample sample(float t,int side,ArtPose& p){
    XrHandJointLocationEXT raw[XR_HAND_JOINT_COUNT_EXT]{};
    constexpr auto flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT|
                         XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    auto put=[&](int index,V pos,Q q,float radius){raw[index]={flags,{q,pos},radius};};
    const float s=side?1.f:-1.f;
    const float a=2*pi*t/10.f;
    const float apart=wave(t,6.6f,1.85f), close=wave(t,8.53f,1.33f);
    const float turn=wave(t,4.92f,1.58f)+.72f*close;
    V center{s*(.196f+.056f*apart-.056f*close+.012f*std::sin(2*a))+.009f*std::cos(3*a),
             -.134f+.026f*std::sin(2*a+.5f)+s*.034f*std::sin(a)+.045f*turn,
             -.444f-.062f*apart+.021f*std::sin(2*a+.7f*s)};
    // -Z runs along the middle metacarpal, -Y faces out of the palm.
    Q palm=compose(roll(s*(.19f+.18f*std::sin(2*a))+.095f*std::sin(3*a)),
                   compose(yaw(s*(.15f+1.14f*turn)),pitch(1.37f+.15f*std::cos(a)+.095f*turn)));
    put(XR_HAND_JOINT_PALM_EXT,center,palm,.024f);
    put(XR_HAND_JOINT_WRIST_EXT,offset(center,palm,{0,0,.046f}),palm,.019f);

    float fan=.54f+.41f*std::cos(2*a+.3f*s);
    float gather=wave(t,3.38f+.11f*s,.91f);
    // Opposed thumb. Its three links abduct and flex independently.
    const float flex=.85f*wave(t,1.62f-.04f*s,.56f)+.70f*wave(t,8.64f,.65f);
    const float angle=1.03f+.25f*fan+.18f*gather-.10f*flex;
    V thumb=offset(center,palm,{-.019f*s,-.008f,.026f});
    Q thumbAxis=compose(palm,compose(yaw(s*angle),pitch(-.30f-.20f*flex)));
    put(2,thumb,thumbAxis,.013f);
    thumb=offset(thumb,thumbAxis,{0,0,-.041f});
    thumbAxis=compose(thumbAxis,compose(yaw(-s*(.22f+.25f*flex)),pitch(-.27f*flex)));
    put(3,thumb,thumbAxis,.012f);
    thumb=offset(thumb,thumbAxis,{0,0,-.030f});
    thumbAxis=compose(thumbAxis,compose(yaw(-s*.34f*flex),pitch(-.44f*flex)));
    put(4,thumb,thumbAxis,.010f);
    put(5,offset(thumb,thumbAxis,{0,0,-.022f}),thumbAxis,.009f);

    // From index through little. Each chain keeps the same bone lengths.
    constexpr float lengths[4][4]={{.063f,.041f,.025f,.021f},{.066f,.045f,.027f,.021f},
                                   {.062f,.042f,.025f,.020f},{.054f,.034f,.019f,.018f}};
    constexpr float fanAngle[4]={.29f,.07f,-.11f,-.34f};
    constexpr float radii[5]={.011f,.011f,.0095f,.008f,.0075f};
    for(int i=0;i<4;++i){
        int base=XR_HAND_JOINT_INDEX_METACARPAL_EXT+5*i;
        float phase=side ? 2.43f-.39f*i : .82f+.39f*i;
        float curl=.035f+.85f*wave(t,phase,.76f)+.80f*gather
                         +.61f*wave(t,7.44f+.25f*i+.08f*s,.65f);
        float spread=fanAngle[i]*fan*(1.f-curl);
        float radial=s*(1.5f-i);
        V point=offset(center,palm,{-.012f*radial,-.001f*radial*radial,.022f});
        Q axis=compose(palm,yaw(.127f*radial));
        put(base,point,axis,radii[0]);
        for(int k=0;k<4;++k){
            point=offset(point,axis,{0,0,-lengths[i][k]});
            if(k==0) axis=compose(axis,compose(yaw(s*spread),pitch(-1.04f*curl)));
            if(k==1) axis=compose(axis,pitch(-1.50f*curl));
            if(k==2) axis=compose(axis,pitch(-.98f*curl));
            put(base+k+1,point,axis,radii[k+1]);
        }
    }
    XrHandJointLocationsEXT frame{XR_TYPE_HAND_JOINT_LOCATIONS_EXT,nullptr,XR_TRUE,XR_HAND_JOINT_COUNT_EXT,raw};
    return hand_tracking::decode(frame,p.joints[side]);
}
} // namespace performance_fixture

inline ArtPose performance_pose(float seconds){
    ArtPose p{};
    p.head=true; p.qw=1;
    const float t=std::fmod(seconds,10.f);
    auto l=performance_fixture::sample(t,0,p),r=performance_fixture::sample(t,1,p);
    p.left=l.tracked; p.lx=l.palm.x; p.ly=l.palm.y; p.lz=l.palm.z;
    p.ltips=l.tips; p.lpinch=l.pinch; p.lshape=l.shape; p.lopen=l.open;
    p.lorient=l.orient; p.lnormalX=l.normal.x; p.lnormalY=l.normal.y; p.lnormalZ=l.normal.z;
    p.right=r.tracked; p.rx=r.palm.x; p.ry=r.palm.y; p.rz=r.palm.z;
    p.rtips=r.tips; p.rpinch=r.pinch; p.rshape=r.shape; p.ropen=r.open;
    p.rorient=r.orient; p.rnormalX=r.normal.x; p.rnormalY=r.normal.y; p.rnormalZ=r.normal.z;
    return p;
}
