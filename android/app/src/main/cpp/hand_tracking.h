#pragma once
#include "artwork_host.h"
#include <openxr/openxr.h>
#include <algorithm>
#include <cmath>

namespace hand_tracking {

// A missing signal stays neutral. The palm, fingertips and orientation can
// lose tracking separately. Never fill gaps with joints from a prior frame.
struct Sample {
    XrVector3f palm{},normal{};
    float pinch=0,open=0;
    bool tracked=false,tips=false,shape=false,orient=false;
};

inline ArtJoint decodeJoint(const XrHandJointLocationEXT& joint) {
    constexpr auto pos=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
    constexpr auto rot=XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    ArtJoint out{};
    if((joint.locationFlags&pos)==pos) {
        const auto& p=joint.pose.position;
        if(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)) {
            out.position=true;
            out.x=p.x; out.y=p.y; out.z=p.z;
        }
    }
    if((joint.locationFlags&rot)==rot) {
        const auto& q=joint.pose.orientation;
        const float n=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
        if(std::isfinite(n) && n>1e-6f) {
            const float s=1.f/std::sqrt(n);
            out.orientation=true;
            out.qx=s*q.x; out.qy=s*q.y; out.qz=s*q.z; out.qw=s*q.w;
        }
    }
    if((out.position || out.orientation) && std::isfinite(joint.radius) && joint.radius>0)
        out.radius=joint.radius;
    return out;
}

inline XrVector3f delta(const ArtJoint& a,const ArtJoint& b) {
    return {a.x-b.x,a.y-b.y,a.z-b.z};
}
inline float dot(XrVector3f a,XrVector3f b) {
    return a.x*b.x+a.y*b.y+a.z*b.z;
}
inline float length(XrVector3f a) { return std::sqrt(dot(a,a)); }

// XR_EXT_hand_tracking defines palm +Y toward the back of either hand.
// Rotate (0,-1,0) into the same LOCAL reference space as the joint centers.
inline XrVector3f facing(const ArtJoint& q) {
    return {2*(q.qw*q.qz-q.qx*q.qy),2*(q.qx*q.qx+q.qz*q.qz)-1,-2*(q.qy*q.qz+q.qw*q.qx)};
}

inline Sample decode(const XrHandJointLocationsEXT& locations,ArtJoint (&joints)[XR_HAND_JOINT_COUNT_EXT]) {
    Sample sample;
    if(!locations.isActive || !locations.jointLocations || locations.jointCount!=XR_HAND_JOINT_COUNT_EXT) {
        for(auto& j:joints) j={};
        return sample;
    }
    for(int k=0;k<XR_HAND_JOINT_COUNT_EXT;++k) joints[k]=decodeJoint(locations.jointLocations[k]);
    const auto& palm=joints[XR_HAND_JOINT_PALM_EXT];
    if(!palm.position) return sample;
    sample.tracked=true;
    sample.palm={palm.x,palm.y,palm.z};
    sample.orient=palm.orientation;
    if(sample.orient) sample.normal=facing(palm);

    const auto& thumb=joints[XR_HAND_JOINT_THUMB_TIP_EXT];
    const auto& index=joints[XR_HAND_JOINT_INDEX_TIP_EXT];
    if(thumb.position && index.position) {
        const auto& wrist=joints[XR_HAND_JOINT_WRIST_EXT];
        const auto& knuckle=joints[XR_HAND_JOINT_MIDDLE_PROXIMAL_EXT];
        float scale=1.f;
        if(wrist.position && knuckle.position) {
            const float size=length(delta(knuckle,wrist));
            if(size>=.055f && size<=.125f) scale=std::clamp(size/.09f,.7f,1.35f);
        }
        // Provisional thresholds for the distance between joint centers, in metres.
        const float gap=length(delta(index,thumb))/scale;
        if(std::isfinite(gap)) {
            sample.pinch=std::clamp((.065f-gap)/(.065f-.018f),0.f,1.f);
            sample.tips=true;
        }
    }

    // Project each fingertip onto its own metacarpal axis. Normalize by
    // finger length via the intermediate joint so this also works on small hands.
    constexpr int bases[]={XR_HAND_JOINT_INDEX_METACARPAL_EXT,XR_HAND_JOINT_MIDDLE_METACARPAL_EXT,
                           XR_HAND_JOINT_RING_METACARPAL_EXT,XR_HAND_JOINT_LITTLE_METACARPAL_EXT};
    int used=0;
    float sum=0;
    for(int base:bases) {
        const auto* f=joints+base;  // metacarpal, proximal, intermediate, distal, tip
        if(!f[0].position || !f[1].position || !f[2].position || !f[4].position) continue;
        const auto axis=delta(f[1],f[0]);
        const auto reach=delta(f[4],f[1]);
        const float bone=length(axis);
        const float path=length(delta(f[2],f[1]))
                        +length(delta(f[4],f[2]));
        if(!(bone>.005f && bone<.15f && path>.01f && path<.20f)) continue;
        const float extension=dot(axis,reach)/(bone*path);
        sum+=std::clamp((extension-.10f)/.75f,0.f,1.f);
        ++used;
    }
    if(used>=3) {
        sample.open=sum/float(used);
        sample.shape=true;
    }
    return sample;
}
} // namespace hand_tracking
