// Synthetic OpenXR samples. This test needs only Khronos headers.
#include "hand_tracking.h"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
constexpr auto pos=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
constexpr auto rot=XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
constexpr int palm=XR_HAND_JOINT_PALM_EXT, thumb=XR_HAND_JOINT_THUMB_TIP_EXT;
constexpr int indexTip=XR_HAND_JOINT_INDEX_TIP_EXT, wrist=XR_HAND_JOINT_WRIST_EXT;
bool near(float a,float b) { return std::fabs(a-b)<1e-5f; }

struct Hand {
    XrHandJointLocationEXT raw[XR_HAND_JOINT_COUNT_EXT]{};
    XrHandJointLocationsEXT frame{XR_TYPE_HAND_JOINT_LOCATIONS_EXT,nullptr,XR_TRUE,XR_HAND_JOINT_COUNT_EXT,raw};
    ArtJoint out[XR_HAND_JOINT_COUNT_EXT]{};

    hand_tracking::Sample read() { return hand_tracking::decode(frame,out); }
    void point(int i,float x,float y,float z) {
        raw[i]={pos|rot,{{0,0,0,1},{x,y,z}},.008f};
    }
    void finger(int base,float x,bool closed) {
        point(base,x,0,-.045f);
        point(base+1,x,0,-.09f);
        if(closed) {
            point(base+2,x,-.04f,-.09f);
            point(base+3,x,-.04f,-.07f);
            point(base+4,x,-.04f,-.05f);
        } else {
            point(base+2,x,0,-.13f);
            point(base+3,x,0,-.15f);
            point(base+4,x,0,-.17f);
        }
    }
    void fingers(bool closed) {
        finger(XR_HAND_JOINT_INDEX_METACARPAL_EXT,.02f,closed);
        finger(XR_HAND_JOINT_MIDDLE_METACARPAL_EXT,0,closed);
        finger(XR_HAND_JOINT_RING_METACARPAL_EXT,-.02f,closed);
        finger(XR_HAND_JOINT_LITTLE_METACARPAL_EXT,-.04f,closed);
    }
};
}

int main() {
    Hand h;
    assert(!h.read().tracked);
    for(int i=0;i<XR_HAND_JOINT_COUNT_EXT;++i) h.point(i,float(i)*.005f,0,-.05f);
    h.point(wrist,0,0,0);
    h.fingers(false);
    h.point(thumb,.095f,0,-.17f);
    auto s=h.read();
    assert(s.tracked && s.tips && s.pinch==0 && s.shape && s.open==1 && s.orient);
    assert(s.normal.x==0 && s.normal.y==-1 && s.normal.z==0);
    for(int i=0;i<XR_HAND_JOINT_COUNT_EXT;++i) {
        const auto& j=h.out[i];
        const auto& p=h.raw[i].pose.position;
        assert(j.position && j.orientation && j.x==p.x && j.y==p.y && j.z==p.z);
        assert(j.radius==.008f && j.qx==0 && j.qy==0 && j.qz==0 && j.qw==1);
    }
    h.point(thumb,.0615f,0,-.17f);
    assert(near(h.read().pinch,.5f));
    h.point(wrist,0,0,-.018f); // 80% of reference palm length
    h.point(thumb,.02f+.8f*.0415f,0,-.17f);
    assert(near(h.read().pinch,.5f));
    h.raw[wrist].locationFlags=0;
    h.point(thumb,.03f,0,-.17f);
    assert(h.read().pinch==1);

    // Reacquiring a closed pinch restores a level. The host gates edge events.
    h.raw[thumb].locationFlags=XR_SPACE_LOCATION_POSITION_VALID_BIT|rot;
    s=h.read();
    assert(s.tracked && s.shape && !s.tips && s.pinch==0);
    assert(!h.out[thumb].position && h.out[thumb].orientation && h.out[thumb].x==0);
    h.raw[thumb].locationFlags=pos;
    s=h.read();
    assert(s.tips && s.pinch==1 && !h.out[thumb].orientation && h.out[thumb].qw==0);
    h.raw[indexTip].pose.position.z=std::numeric_limits<float>::quiet_NaN();
    s=h.read();
    assert(!s.tips && !h.out[indexTip].position && s.shape && s.open==1);
    h.raw[XR_HAND_JOINT_RING_INTERMEDIATE_EXT].locationFlags=0;
    assert(!h.read().shape);
    h.fingers(true);
    s=h.read();
    assert(s.shape && s.open==0);
    h.finger(XR_HAND_JOINT_INDEX_METACARPAL_EXT,.02f,false);
    assert(near(h.read().open,.25f));

    h.raw[palm].pose.orientation={0,0,1,1}; // normalized by decoder
    s=h.read();
    assert(s.orient && near(s.normal.x,1) && near(s.normal.y,0) && near(s.normal.z,0));
    assert(near(h.out[palm].qw,.7071068f));
    h.raw[palm].pose.orientation={1,0,0,1};
    assert(near(h.read().normal.z,-1));
    h.raw[palm].pose.orientation={};
    assert(!h.read().orient);
    h.raw[palm].pose.orientation.w=std::numeric_limits<float>::infinity();
    h.raw[palm].radius=std::numeric_limits<float>::quiet_NaN();
    s=h.read();
    assert(s.tracked && !s.orient && h.out[palm].radius==0);
    h.raw[palm].locationFlags=0;
    s=h.read();
    assert(!s.tracked && !s.shape && !s.tips && h.out[indexTip].position);
    h.frame.isActive=XR_FALSE;
    assert(!h.read().tracked);
    for(const auto& j:h.out) assert(!j.position && !j.orientation && j.x==0 && j.radius==0);
    h.frame.isActive=XR_TRUE;
    h.frame.jointCount=XR_HAND_JOINT_COUNT_EXT-1;
    assert(!h.read().tracked && !h.out[indexTip].position);
    h.frame.jointCount=XR_HAND_JOINT_COUNT_EXT;
    h.frame.jointLocations=nullptr;
    assert(!h.read().tracked);
    std::puts("PASS. 26 joints, independent tracking flags, palm facing, pinch, finger extension and tracking loss.");
}
