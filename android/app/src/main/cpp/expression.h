#pragma once
#include "artwork_host.h"
#include "artist.h"
#include "fingers.h"
#include <algorithm>
#include <cmath>

// Only inputs to the small global model are pooled. Each digit has a separate
// continuous route into the artwork that never requires a gesture to start it.
namespace expression {
inline float norm(float x,float y,float z){ return std::sqrt(x*x+y*y+z*z); }
inline float bound(float x){return std::clamp(x,0.f,1.f);}
inline float mean(bool a,float v,bool b,float w,float neutral=.5f){
    return a?(b?.5f*(v+w):v):(b?w:neutral);
}
struct Performance {
    float x[NIN]{};
    float side=0;
    float accents[10]{};
    Fingers digits{};
};

inline Performance sample(const ArtPose& p,const ArtPose& l,float dt,int style) {
    Performance out{};
    float *x=out.x;
    // A recenter changes coordinates, not posture. Drop only the derivatives
    // spanning that boundary; keep this pose as the next movement baseline.
    const bool continuous=dt>.001f && dt<.1f && l.head && p.head && !p.localSpaceChanged;
    if(continuous){
        x[TRANSLATION]=norm(p.hx-l.hx,p.hy-l.hy,p.hz-l.hz)/(1.5f*dt);
        float dot=std::fabs(p.qw*l.qw+p.qx*l.qx+p.qy*l.qy+p.qz*l.qz);
        x[TURN]=2*std::acos(std::min(1.f,dot))/(3.141593f*dt);
        if(p.left&&l.left)x[HAND_SPEED]=norm(p.lx-l.lx,p.ly-l.ly,p.lz-l.lz)/(3*dt);
        if(p.right&&l.right)x[HAND_SPEED]=std::max(x[HAND_SPEED],norm(p.rx-l.rx,p.ry-l.ry,p.rz-l.rz)/(3*dt));
    }
    x[LOOK_UP]=.5f+(p.qw*p.qx-p.qy*p.qz);
    x[HANDS]=.5f*(int(p.left)+int(p.right));
    x[PINCH]=std::max(p.left&&p.ltips?p.lpinch:0.f,p.right&&p.rtips?p.rpinch:0.f);
    x[OPENNESS]=mean(p.left&&p.lshape,p.lopen,p.right&&p.rshape,p.ropen);
    x[PALM_UP]=.5f+.5f*mean(p.left&&p.lorient,p.lnormalY,p.right&&p.rorient,p.rnormalY,0);
    x[REACH]=x[LIFT]=x[TILT]=x[INWARD]=.5f;
    if(p.left||p.right){
        const float dx=mean(p.left,p.lx,p.right,p.rx)-p.hx;
        const float dy=mean(p.left,p.ly,p.right,p.ry)-p.hy;
        const float dz=mean(p.left,p.lz,p.right,p.rz)-p.hz;
        // Express sideways motion and reach relative to the wearer's yaw.
        float rightX=1-2*(p.qy*p.qy+p.qz*p.qz),rightZ=2*(p.qx*p.qz-p.qw*p.qy);
        float len=std::hypot(rightX,rightZ);
        if(len<.01f){rightX=1;rightZ=0;}else{rightX/=len;rightZ/=len;}
        out.side=std::clamp(dx*rightX+dz*rightZ,-.48f,.48f);
        x[REACH]=bound((dx*rightZ-dz*rightX-.12f)/.58f);
        x[LIFT]=bound(.5f+(dy+.22f)/.8f);
    }
    if(p.left&&p.right){
        const float dx=p.rx-p.lx,dy=p.ry-p.ly,dz=p.rz-p.lz;
        const float length=norm(dx,dy,dz);
        x[SPAN]=bound(length);
        x[TILT]=bound(.5f+dy/1.2f);
        if(p.lorient&&p.rorient&&length>.055f){
            const float dot=dx*(p.lnormalX-p.rnormalX)+dy*(p.lnormalY-p.rnormalY)+dz*(p.lnormalZ-p.rnormalZ);
            x[INWARD]=bound(.5f+.25f*dot/length);
        }
    }
    out.digits=track_fingers(p,l,continuous?dt:0);
    int shapes=0,spreads=0;
    for(int i=0;i<10;i++){
        const auto& d=out.digits.f[i];
        if(d.shape){x[FLEX]+=d.curl;++shapes;}
        if(d.splayValid){x[SPLAY]+=d.splay;++spreads;}
        const float speed=d.tip?bound(norm(d.vx,d.vy,d.vz)/2.5f):0;
        const float contact=d.contactValid?d.contact:0;
        x[CONTACT]=std::max(x[CONTACT],contact);
        x[FINGER_SPEED]=std::max(x[FINGER_SPEED],speed);
        const float curl=d.shape?d.curl:0;
        const float spread=d.splayValid?d.splay:0;
        // Tide emphasizes moving and fanning. Lattice emphasizes folding.
        out.accents[i]=bound(style==0 ? .50f*speed+.30f*spread+.25f*curl+.36f*contact
                                     : .55f*curl+.18f*spread+.28f*speed+.42f*contact);
    }
    x[FLEX]=shapes?x[FLEX]/shapes:.5f;
    x[SPLAY]=spreads?x[SPLAY]/spreads:.5f;
    return out;
}
} // namespace expression
