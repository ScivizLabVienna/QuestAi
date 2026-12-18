#pragma once
struct android_app;
struct XrView;
// OpenXR joint order. Each component is gated independently by its tracking flag.
struct ArtJoint {
    float x,y,z,qx,qy,qz,qw,radius;
    bool position,orientation;
};
struct ArtPose {
    float hx,hy,hz;
    float qw,qx,qy,qz;
    float lx,ly,lz,lpinch;
    float rx,ry,rz,rpinch;
    bool head,left,right;
    bool ltips,rtips;      // reliable thumb and index tips
    float lopen,ropen;
    float lnormalX,lnormalY,lnormalZ;
    float rnormalX,rnormalY,rnormalZ;
    bool lshape,rshape;    // finger extension available
    bool lorient,rorient;  // palm normal available
    bool localSpaceChanged; // first sample in a new LOCAL frame of reference
    ArtJoint joints[2][26]; // left and right, palm through little fingertip
};
void art_start(android_app* app);
void art_focus(bool active);
void art_update(double time_seconds,const ArtPose& pose);
void art_draw(const XrView& view,int width,int height);
void art_stop();
