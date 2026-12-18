#pragma once
#include "artwork_host.h"
#include <algorithm>
#include <cmath>

// Left thumb through little, then right thumb through little. All motion is
// in the OpenXR local space. Only consume signals whose flags are set.
struct Finger {
    bool tip,shape,splayValid,contactValid;
    float x,y,z,vx,vy,vz;       // metres and metres per second
    float curl,splay,contact;    // 0..1, independent artistic controls
};
struct Fingers { Finger f[10]; };

namespace finger_detail {
struct Vec { float x,y,z; };
inline bool tracked(const ArtJoint& j) {
    return j.position && std::isfinite(j.x) && std::isfinite(j.y) && std::isfinite(j.z);
}
inline Vec between(const ArtJoint& a,const ArtJoint& b) {
    return {b.x-a.x,b.y-a.y,b.z-a.z};
}
inline float dot(Vec a,Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float length(Vec v) { return std::sqrt(dot(v,v)); }
inline Vec cross(Vec a,Vec b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline bool unit(Vec& v,float minLength) {
    const float d=length(v);
    if(!std::isfinite(d) || d<minLength) return false;
    v={v.x/d,v.y/d,v.z/d};
    return true;
}
inline bool direction(const ArtJoint& a,const ArtJoint& b,Vec& v) {
    if(!tracked(a) || !tracked(b)) return false;
    v=between(a,b);
    return dot(v,v)<.20f*.20f && unit(v,.002f);
}
inline float angle(Vec a,Vec b) { return std::atan2(length(cross(a,b)),dot(a,b)); }

// Use the runtime normal, or the plane of three tracked knuckles and wrist
// if orientation drops out. Normal sign does not change the projected angle.
inline bool palm_plane(const ArtPose& pose,int side,Vec& normal) {
    normal=side ? Vec{pose.rnormalX,pose.rnormalY,pose.rnormalZ}
                : Vec{pose.lnormalX,pose.lnormalY,pose.lnormalZ};
    if((side?pose.rorient:pose.lorient) && unit(normal,.5f)) return true;
    const ArtJoint* j=pose.joints[side];
    Vec forward,width;
    if(!direction(j[1],j[12],forward) || !direction(j[7],j[22],width)) return false;
    normal=cross(forward,width);
    return unit(normal,.25f);
}
inline bool planar(Vec& axis,Vec normal) {
    const float d=dot(axis,normal);
    axis={axis.x-normal.x*d,axis.y-normal.y*d,axis.z-normal.z*d};
    // A curled finger pointing into the palm has no stable lateral heading.
    return unit(axis,.25f);
}
inline void motion(Finger& f,const ArtJoint& tip,const ArtJoint& previous,float dt) {
    if(!tracked(tip)) return;
    f.tip=true;
    f.x=tip.x; f.y=tip.y; f.z=tip.z;
    if(!(dt>.001f && dt<.1f) || !tracked(previous)) return;
    const Vec d=between(previous,tip);
    const float travel=length(d);
    // Suppress discontinuities such as recentering. Bound speed as a vector.
    if(!(travel<=.20f && travel<=12.f*dt)) return;
    const float k=1.f/std::max(dt,travel/5.f);
    f.vx=d.x*k; f.vy=d.y*k; f.vz=d.z*k;
}
inline float pad(const ArtJoint& j) {
    return j.radius>=.003f && j.radius<=.016f ? j.radius : .009f;
}
} // namespace finger_detail

inline Fingers track_fingers(const ArtPose& now,const ArtPose& prev,float dt) {
    using namespace finger_detail;
    Fingers out{};
    // OpenXR default joint indices end each contiguous finger chain here.
    constexpr int tips[5]={5,10,15,20,25};
    for(int side=0;side<2;++side) {
        const ArtJoint* joints=now.joints[side];
        Finger* hand=out.f+5*side;
        Vec normal;
        const bool plane=palm_plane(now,side,normal);
        for(int i=0;i<5;++i) {
            const int t=tips[i];
            const auto* j=joints+t;
            Finger& f=hand[i];
            motion(f,*j,prev.joints[side][t],dt);

            // Intrinsic bend at PIP + DIP, or MCP + IP for the thumb.
            // A lateral fan of straight fingers should leave curl unchanged.
            Vec a,b,c;
            if(direction(j[-3],j[-2],a)) {
                if(direction(j[-2],j[-1],b) && direction(j[-1],*j,c)) {
                    f.curl=std::min(1.f,(angle(a,b)+angle(b,c))/(i?2.55f:2.f));
                    f.shape=true;
                }
                // Project the proximal ray and its metacarpal into the palm.
                // The thumb instead fans away from the index metacarpal.
                Vec axis;
                const int base=i?t-4:6;
                if(plane && direction(joints[base],joints[base+1],axis)
                   && planar(axis,normal) && planar(a,normal)) {
                    f.splay=std::min(1.f,angle(axis,a)/(i?.58f:1.40f));
                    f.splayValid=true;
                }
            }

            // Proximity of pad surfaces, independent of the intervening joints.
            // Fade across 30 mm. This is a geometric proxy for opposition.
            if(i && hand[0].tip && f.tip) {
                const float d=length(between(joints[5],*j));
                if(!std::isfinite(d)) continue;
                const float u=std::clamp(1.f-(d-pad(joints[5])-pad(*j))/.03f,0.f,1.f);
                f.contact=u*u*(3.f-2.f*u);
                f.contactValid=true;
                hand[0].contact=std::max(hand[0].contact,f.contact);
                hand[0].contactValid=true;
            }
        }
    }
    return out;
}
