#pragma once
#include "artwork_host.h"
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#ifdef __ANDROID__
#include <android/log.h>
#endif

// One instanced draw per eye. Joints stay in OpenXR LOCAL space until projection.
// The host supplies its scene viewport with depth testing and culling disabled.
class HandRibbons {
    GLuint program=0,vao=0;
    GLint joints=-1,accents=-1,eye=-1,rot=-1,tangents=-1,opacity=-1;

    static void report(const char* detail) {
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_ERROR,"QuestArtwork","Hand ribbons: %s",detail);
#else
        std::fprintf(stderr,"Hand ribbons: %s\n",detail);
#endif
    }
    static GLuint compile(GLenum stage,const char* source) {
        GLuint shader=glCreateShader(stage);
        if(!shader){ report("cannot create shader"); return 0; }
        glShaderSource(shader,1,&source,nullptr);
        glCompileShader(shader);
        GLint ok=0;
        glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok){
            char log[1024]={};
            glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
            report(log);
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }
public:
    bool start() {
        stop();
        constexpr const char* vs=R"GLSL(#version 300 es
precision highp float;
uniform vec4 joint[52]; // xyz in metres, w is joint radius or zero if untracked
uniform float accent[10];
uniform vec3 eye;
uniform vec4 rot;
uniform vec4 tangents;
uniform float opacity;
out vec3 light;
out vec2 uv;

vec3 camera(vec3 p){
    vec3 n=-rot.xyz;
    p-=eye;
    return p+2.*cross(n,cross(n,p)+rot.w*p);
}
void main(){
    // Each hand has 24 wrist-to-finger links and 26 soft joint highlights.
    int hand=gl_InstanceID/50;
    int lane=gl_InstanceID%50;
    bool spot=lane>=24;
    int j=spot ? lane-24 : lane+2;
    int digit=j<6 ? 0 : 1+(j-6)/5;
    int tip=digit*5+5;
    bool root=j==(digit==0 ? 2 : tip-4);
    int from=spot ? j : (root ? 1 : j-1);
    vec4 a=joint[26*hand+from], b=joint[26*hand+j];
    vec3 start=camera(a.xyz), end=camera(b.xyz);
    // Drop the complete primitive if either endpoint is missing or too near.
    // Never bridge a missing joint or project a point through the eye plane.
    gl_Position=vec4(0.,0.,2.,1.);
    light=vec3(0.);
    uv=vec2(0.);
    if(min(a.w,b.w)<=0. || max(start.z,end.z)>=-.06) return;

    float energy=j<2 ? 0. : accent[5*hand+digit];
    float d=float(digit)*.25;
    vec3 cool=mix(vec3(.05,.94,.62),vec3(.48,.26,1.),d);
    vec3 warm=mix(vec3(1.,.66,.08),vec3(.96,.14,.56),d);
    vec3 ink=hand==0 ? cool : warm;
    float s=float(gl_VertexID%2)*2.-1.;
    float t=float(gl_VertexID/2);
    vec3 v=mix(start,end,t);
    float strength=.55+.45*energy;
    float width=mix(a.w,b.w,t);
    if(spot){
        uv=vec2(s,2.*t-1.);
        bool terminal=j==tip;
        float radius=terminal ? (.014+.008*energy) : clamp(width*.53,.004,.009);
        v.xy+=uv*radius;
        strength*=terminal ? 1.65 : .54;
        ink=mix(ink,vec3(1.),terminal ? .30 : .12);
    }else{
        // Project both endpoints before choosing the ribbon's screen normal.
        vec2 delta=start.xy*end.z-end.xy*start.z;
        vec2 side=vec2(-delta.y,delta.x)*inversesqrt(max(dot(delta,delta),1.e-12));
        float taper=mix(1.,.72,t);
        v.xy+=side*s*clamp(width*.5,.0045,.0095)*taper;
        uv=vec2(s,0.);
        strength*=(root ? .34 : .65+.35*t);
    }
    light=ink*strength*opacity*smoothstep(.07,.20,-v.z);
    vec2 h=tangents.xy, k=tangents.zw;
    gl_Position=vec4((2.*v.x+(h.x+h.y)*v.z)/(h.y-h.x),
                     (2.*v.y+(k.x+k.y)*v.z)/(k.y-k.x),-v.z-.08,-v.z);
}
)GLSL";
        constexpr const char* fs=R"GLSL(#version 300 es
precision highp float;
in vec3 light;
in vec2 uv;
out vec4 outColor;
void main(){
    float r2=dot(uv,uv);
    float halo=max(0.,1.-r2);
    float core=max(0.,1.-r2*11.);
    outColor=vec4(light*(.34*halo*halo+.66*core*core),min(.9,halo*halo*.9));
}
)GLSL";
        GLuint v=compile(GL_VERTEX_SHADER,vs);
        if(!v) return false;
        GLuint f=compile(GL_FRAGMENT_SHADER,fs);
        if(!f){ glDeleteShader(v); return false; }
        program=glCreateProgram();
        if(program){
            glAttachShader(program,v);
            glAttachShader(program,f);
            glLinkProgram(program);
        }
        glDeleteShader(v);
        glDeleteShader(f);
        if(!program){ report("cannot create program"); return false; }
        GLint ok=0;
        glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok){
            char log[1024]={};
            glGetProgramInfoLog(program,sizeof(log),nullptr,log);
            report(log);
            stop();
            return false;
        }
        joints=glGetUniformLocation(program,"joint[0]");
        accents=glGetUniformLocation(program,"accent[0]");
        eye=glGetUniformLocation(program,"eye");
        rot=glGetUniformLocation(program,"rot");
        tangents=glGetUniformLocation(program,"tangents");
        opacity=glGetUniformLocation(program,"opacity");
        glGenVertexArrays(1,&vao);
        if(!vao || joints<0 || accents<0 || eye<0 || rot<0 || tangents<0 || opacity<0){
            report("missing attribute or uniform");
            stop();
            return false;
        }
        return true;
    }

    void draw(const XrView& view,const ArtPose& pose,const float* response,float fade) {
        if(!program || !pose.head || !(fade>0.f)) return;
        float data[52*4]={},level[10]={};
        bool visible=false;
        for(int hand=0;hand<2;++hand) for(int i=0;i<26;++i){
            const auto& p=pose.joints[hand][i];
            if(!p.position || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
            float* dst=data+4*(26*hand+i);
            dst[0]=p.x; dst[1]=p.y; dst[2]=p.z;
            dst[3]=p.radius>0.f ? std::clamp(p.radius,.003f,.025f) : .009f;
            visible=true;
        }
        if(!visible) return;
        if(response) for(int i=0;i<10;++i)
            if(std::isfinite(response[i])) level[i]=std::clamp(response[i],0.f,1.f);
        const auto& p=view.pose.position;
        const auto& q=view.pose.orientation;
        const auto& f=view.fov;
        glUseProgram(program);
        glBindVertexArray(vao);
        glUniform4fv(joints,52,data);
        glUniform1fv(accents,10,level);
        glUniform3f(eye,p.x,p.y,p.z);
        glUniform4f(rot,q.x,q.y,q.z,q.w);
        glUniform4f(tangents,std::tan(f.angleLeft),std::tan(f.angleRight),
                    std::tan(f.angleDown),std::tan(f.angleUp));
        glUniform1f(opacity,std::min(fade,1.f));
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,100);
        glDisable(GL_BLEND);
        glBindVertexArray(0);
        glUseProgram(0);
    }
    void stop() {
        if(vao) glDeleteVertexArrays(1,&vao);
        if(program) glDeleteProgram(program);
        vao=program=0;
    }
};
