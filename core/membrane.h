#pragma once
#include "material.h"

// Metres, seconds, +Y up. One tick per pose, never one per eye. No Android,
// OpenXR, C library, timer, allocator, shader or input-device dependency.
namespace skin {
struct V { float x,y,z; };
inline V operator+(V a,V b){ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline V operator-(V a,V b){ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline V operator*(V a,float k){ return {a.x*k,a.y*k,a.z*k}; }
inline float dot(V a,V b){ return a.x*b.x+a.y*b.y+a.z*b.z; }
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float norm(V a){return __builtin_sqrtf(dot(a,a));}
inline V unit(V a,V fallback={0,0,1}){float d=norm(a);return d>1e-6f?a*(1.f/d):fallback;}
inline float maxf(float a,float b){return a>b?a:b;}
inline float minf(float a,float b){return a<b?a:b;}
inline V limit(V a,float m){float d=norm(a);return d>m?a*(m/d):a;}
inline float approach(float dt,float rate){return dt*rate/(1+dt*rate);}
inline bool sane(V a){return dot(a,a)<10000.f;}
constexpr float radius=.116f;
struct Pad { V p; float r; bool seen; };
struct Frame {
    V head,forward;
    Pad pad[12];                  // L 0..4, R 5..9, palms 10,11
    float palmUp[2];             // invalid orientation = 0
};
struct Wave { V axis; float strength,age; };
struct Touch { V axis; float dent,glow; };
struct Grip {
    enum Mode { free, pinch, cradle } mode;
    V offset,place,velocity;
    bool armed;
};
struct Body {
    V origin,center,velocity,axis;
    Pad previous[12];
    Touch touch[12];
    Wave waves[6];
    Grip grip[2];
    Response response;
    float accents[10], stretch, stretchRate,ring,memory,load;
    unsigned contacts, nextWave;
    bool ready;

    void start(V head,V front) {
        *this=Body{};
        origin=head+unit({front.x,0,front.z},{0,0,-1})*.47f+V{0,-.105f,0};
        center=origin; axis={1,0,0}; ready=true;
    }
    // Constant-volume long and short axes. Invert this same transform for
    // collision queries so a stretched flank is touchable at its new position.
    V shape(V v,bool inverse=false) const {
        float a=1+stretch, b=1/__builtin_sqrtf(a);
        if(inverse){a=1/a;b=1/b;}
        return v*b+axis*((a-b)*dot(v,axis));
    }
    float distance(V p) const {return norm(shape(p-center,true))-radius;}
    void ripple(V dir,float strength){
        waves[nextWave]={dir,strength,0}; nextWave=(nextWave+1)%6;
    }
    // The local contact patch and moving annuli are part of the actual mesh,
    // not screen-space lighting. This is also the virtual board's surface API.
    V surface(V n,float& light) const {
        float depth=0, crest=0;
        light=0;
        for(const auto& t:touch) if(t.dent>0 || t.glow>0) {
            float w=sat(1.f-6.f*(1.f-dot(n,t.axis)));
            w=w*w*(3-2*w);
            depth=maxf(depth,t.dent*w); light=maxf(light,w*t.glow);
        }
        for(const auto& w:waves) if(w.strength>0) {
            float q=1.f-dot(n,w.axis);
            float a=w.age*(1.9f+response.recoil);
            // Squared chord distance compared to a moving ring, no trig per vertex.
            float k=(q-.5f*a*a)/(.036f+.10f*a);
            float c=sat(1-k*k),trough=sat(1-(k+1.2f)*(k+1.2f));
            crest+=w.strength*(c*c-.7f*trough*trough);
            light+=w.strength*c*.48f;
        }
        // A new crest must surround the pad, never lift the point being pressed.
        float freeSkin=1-sat(depth/.003f);
        float r=radius-minf(depth,.043f)+freeSkin*.008f*maxf(-1.3f,minf(1.3f,crest));
        light=sat(light);
        return center+shape(n*r);
    }
    void step(const Model& model,Frame f,float dt) {
        if(!sane(f.head)||!sane(f.forward)) { *this=Body{}; return; }
        if(!ready || !(dt>=.001f&&dt<=.050f)) {
            start(f.head,f.forward);
            dt=1.f/72.f;
        }
        for(auto& p:f.pad) {
            p.seen=p.seen && sane(p.p) && norm(p.p-f.head)<1.55f;
            if(!p.seen) p={};
            else if(!(p.r>=.003f&&p.r<=.04f)) p.r=.009f;
        }
        for(auto& w:waves) if(w.strength>0) {
            w.age+=dt;w.strength*=1-approach(dt,3.8f-2.f*response.echo);
            if(w.age>.97f || w.strength<.004f) w={};
        }
        // Hysteresis: a grasp must close near actual material. A hand that
        // first appears already closed cannot remotely summon the work.
        int held=0; bool lost=false,opened=false;
        V carry{},release{},motion{};
        float support=0, grasp=0, separation=0;
        for(int h=0;h<2;++h) {
            auto& g=grip[h]; const auto &a=f.pad[h*5], &b=f.pad[h*5+1], &p=f.pad[10+h];
            bool tips=a.seen&&b.seen;
            V pads=(a.p+b.p)*.5f;
            float gap=norm(a.p-b.p);
            bool up=f.palmUp[h]>.60f && p.seen;
            if(!tips) g.armed=false;
            else if(gap>.047f) g.armed=true;
            const bool pinch=tips&&g.armed&&gap<.031f && distance(pads)<=.016f && distance(pads)>-.061f;
            const V under=center-p.p;
            bool cup=up && under.y>.060f && under.y<=radius+p.r+.004f &&
                     under.x*under.x+under.z*under.z<.0042f;
            auto mode=g.mode;
            if(mode==Grip::free) {
                if(pinch) mode=Grip::pinch;
                else if(cup) mode=Grip::cradle;
                if(mode!=Grip::free){
                    g.mode=mode;g.place=mode==Grip::pinch?pads:p.p;
                    g.offset=center-g.place;g.velocity={};g.armed=false;
                }
            }
            if(mode==Grip::free) continue;
            V place=mode==Grip::pinch?pads:p.p;
            V dv=(place-g.place)*(1/dt);
            bool missing=(mode==Grip::pinch?!tips:!p.seen) || norm(dv)>4.8f;
            bool letGo=mode==Grip::pinch?gap>.054f:f.palmUp[h]<.30f;
            if(missing||letGo) {
                if(missing) lost=true;
                else {release=release+g.velocity;opened=true;}
                g={};continue;
            }
            if(mode==Grip::cradle){
                support=1;
                V balance{0,radius+p.r*.6f,0};
                g.offset=g.offset+(balance-g.offset)*approach(dt,11);
            } else grasp=1;
            g.velocity=g.velocity+(dv-g.velocity)*approach(dt,32);
            g.place=place;motion=motion+g.velocity;
            carry=carry+g.place+g.offset; ++held;
        }
        if(held==2){
            V chord=grip[1].place-grip[0].place;
            float span=norm(chord);
            if(span>.05f) axis=unit(chord);
            separation=sat((span-2*radius)/.215f);
            carry=(grip[0].place+grip[1].place)*.5f;
        } else if(held==1){
            V lag=carry-center;
            if(stretch<.14f&&norm(lag)>.012f) axis=unit(lag);
            separation=.34f*sat(norm(lag)/.085f);
        }
        if(held==0 && (lost||opened)) velocity=lost?V{}:limit(release,1.95f);

        float depth[12]{}, hits[12]{}, slip[12]{}, impact=0,rub=0,press=0,area=0;
        V push{};
        contacts=0;
        for(int i=0;i<12;++i) {
            const auto& p=f.pad[i];const auto& old=previous[i];
            if(!p.seen || (i<10 && grip[i/5].mode==Grip::pinch && i%5<2))continue;
            V v=shape(p.p-center,true);
            float d=norm(v), pen=radius+p.r-d;
            if(pen<=0 || d<.032f)continue;
            V n=unit(v); V normal=unit(shape(n,true));
            depth[i]=sat(pen/.048f);
            V speed=(p.p-old.p)*(1/dt);
            if(old.seen && norm(speed)<5.5f && !lost && !opened) {
                V rel=speed-velocity;
                float vn=dot(rel,normal);
                hits[i]=sat(-vn/1.25f)*sat(pen/.009f);
                slip[i]=sat(norm(rel-normal*vn)/1.5f)*sat(pen/.018f);
                push=push-normal*(hits[i]*16+depth[i]*1.4f)+limit(rel-normal*vn,1.6f)*(slip[i]*3.f);
            }
            touch[i].axis=n; contacts|=1u<<i;
            press=maxf(press,depth[i]);area+=depth[i];
            impact=maxf(impact,hits[i]);rub=maxf(rub,slip[i]);
        }
        const float input[16]={press,impact,rub,sat(area*.23f),support,grasp,separation,
            sat(norm(velocity)*.52f),ring,memory,sat(norm(motion)*.54f),sat(velocity.y),
            sat(-velocity.y),float(opened),float(held==2),load};
        response=infer(model,input);
        const auto& r=response;
        float exciting=0;
        for(int i=0;i<12;++i) {
            auto& t=touch[i];
            float attack=sat(1.35f*hits[i]+.55f*slip[i]);
            if(depth[i]>0 && t.dent==0 && attack>.04f) ripple(t.axis,.42f+.58f*attack);
            t.dent=depth[i]>0 ? depth[i]*(.013f+.035f*r.softness) : t.dent/(1+dt*27);
            t.glow=depth[i]>0 ? sat(.22f+depth[i]+attack) : t.glow/(1+dt*12);
            if(t.dent<.00005f)t.dent=0;
            if(t.glow<.002f)t.glow=0;
            if(i<10){
                if(i%5<2 && grip[i/5].mode==Grip::pinch)
                    attack=maxf(attack,.12f+.5f*separation+.32f*input[10]);
                accents[i]=maxf(attack,accents[i]/(1+dt*(9-6*r.echo)));
                if(accents[i]<.0002f) accents[i]=0;
            }
            exciting=maxf(exciting,attack);
            previous[i]=f.pad[i];
        }
        if(held) exciting=maxf(exciting,.43f*input[10]+.37f*separation);
        ring=maxf(exciting,ring/(1+dt*(7-5*r.echo)));
        if(ring<.0003f) ring=0;
        memory+=(ring-memory)*approach(dt,3.1f);
        load+=(press-load)*approach(dt,6);
        // Integrate with bounded substeps. A release keeps inertia; a lost
        // grab has no release impulse. Only a weak tether returns a free body.
        int steps=1+int(dt*120); float h=dt/steps;
        for(int i=0;i<steps;++i){
            float k=16+9*r.tension;
            stretchRate+=h*(k*k*(.92f*separation-stretch)-k*(1.8f-r.echo)*stretchRate);
            stretch=maxf(-.12f,minf(.94f,stretch+h*stretchRate));
            if(held){
                float follow=28+17*r.recoil;
                V accel=(carry-center)*(follow*follow)+(motion*(.83f/held)-velocity)*(2*follow);
                velocity=velocity+accel*h;
            }else{
                V accel=(origin-center)*(9+9*r.recoil)-velocity*(3.25f+4.0f*r.drag);
                if(!opened&&!lost) accel=accel+limit(push,24)*(.25f+r.impulse);
                velocity=velocity+accel*h;
            }
            velocity=limit(velocity,2.4f);
            center=origin+limit(center+velocity*h-origin,.63f);
            V v=center-f.head;
            if(norm(v)<.26f){
                V n=unit(v,unit(origin-f.head,{0,0,-1}));
                center=f.head+n*.26f; velocity=velocity-n*minf(0,dot(n,velocity));
            }
        }
    }
};
} // namespace skin
