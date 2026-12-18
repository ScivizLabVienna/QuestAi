#include "artwork_host.h"
#include "modal.h"
#include "expression.h"
#include "hand_ribbons.h"
#include "artist.h"
#include ART_MODEL
#include <openxr/openxr.h>
#include <GLES3/gl3.h>
#ifdef __ANDROID__
#include <android/log.h>
#define ART_LOG(fmt,msg) __android_log_print(ANDROID_LOG_ERROR,"QuestArtwork",fmt,msg)
#else
#include <cstdio>
#define ART_LOG(fmt,msg) std::fprintf(stderr,fmt,msg)
#endif
#include <cmath>
#include <algorithm>
#include <cstring>

namespace {
// Stereo scene in local tracking space. The two eyes share one simulated state.
// Instanced ribbed torus and an alternate interwoven shell use no asset files.
const char *vert=R"GLSL(#version 300 es
precision highp float;
uniform vec3 eye;
uniform vec4 rot;
uniform vec4 tangents;
uniform vec4 form;
uniform vec4 scene;
uniform float style;
uniform vec3 gesture;  // tilt, depth and glow
uniform float accent[10];
out vec3 color;
out float edge;
vec3 camera(vec3 x){
    vec3 n=-rot.xyz;
    return x+2.0*cross(n,cross(n,x)+rot.w*x);
}
const float tau=6.28318530718;
vec3 filament(float a,float b,float t,float k){
    float petal=sin(5.*a+2.*b+t);
    float phi=b+(2.+style)*a+sin(3.*a-t)*k;
    float r=.61+.09*petal+.16*cos(phi);
    vec3 first=vec3(r*cos(a),r*sin(a),.25*sin(phi)+.1*cos(3.*a+t));
    vec3 second=vec3(.69*cos(a)*sin(b+t*.1),.6*sin(a)+.11*petal,.69*cos(a)*cos(b+t*.1));
    return mix(first,second,style);
}
void main(){
    float u=float(gl_VertexID/2)/144.;
    float s=float(gl_VertexID%2)*2.-1.;
    // Six neighbouring strands per finger, with a distinct traveling deformation.
    int digit=gl_InstanceID/6;
    float f=accent[digit];
    float index=float(gl_InstanceID)/60.;
    float b=index*tau;
    float a=u*tau;
    float t=scene.x;
    float k=.25+form.z*1.62;
    b+=f*.26*sin(2.*a-t*1.2)+style*.21*k*sin(3.*a+t);
    float wave=f*(.48+.52*cos(4.*a-t*2.+float(digit)));
    vec3 p=filament(a,b,t,k);
    float ca=cos(t*.2),sa=sin(t*.2);
    p.xz=mat2(ca,sa,-sa,ca)*p.xz;
    float sz=.62+.58*form.y;
    p*=sz*(1.+wave*.13);
    float cg=cos(gesture.x),sg=sin(gesture.x);
    p.xy=mat2(cg,sg,-sg,cg)*p.xy;
    p.xy += vec2(scene.y,scene.z);
    p.z-=1.75+gesture.y;
    vec3 v=camera(p-eye);
    // Expand each strand in its local radial direction to make a ribbon.
    v+=s*(.0038+.004*form.x)*camera(vec3(cos(a),sin(a),.15));
    vec2 h=tangents.xy, j=tangents.zw;
    gl_Position=vec4((2.*v.x+(h.x+h.y)*v.z)/(h.y-h.x),
                     (2.*v.y+(j.x+j.y)*v.z)/(j.y-j.x),-v.z-.08,-v.z);
    float pulse=pow(.5+.5*cos(3.*a-b-t*1.4),6.);
    float shade=.5+.5*cos(b+2.*a-t*.3);
    vec3 ice=mix(vec3(.015,.25,.35),vec3(.04,.77,.62),shade);
    vec3 fire=mix(vec3(.48,.045,.12),vec3(.99,.48,.12),shade);
    color=mix(ice,fire,smoothstep(.15,.83,form.w+style*.12+.10*sin(a+b)));
    color=mix(color,vec3(.7,.82,.92),.54*pulse);
    vec3 dye=digit<5?vec3(.12,.74,.98):vec3(1.,.32,.09);
    color=mix(color,dye,.52*wave);
    color*=(.115+.16*form.x+.30*pulse+.20*wave+.105*gesture.z)*smoothstep(.20,.62,-v.z)*scene.w;
    edge=s;
}
)GLSL";
const char *frag=R"GLSL(#version 300 es
precision highp float;
in vec3 color;
in float edge;
out vec4 outColor;
void main(){
    outColor=vec4(color*(1.0-edge*edge),0.0);
}
)GLSL";

struct State {
    GLuint shader=0,vao=0;
    GLint eye=-1,rot=-1,tangents=-1,form=-1,scene=-1,style=-1;
    GLint gesture=-1,accent=-1;
    HandRibbons hands{};
    ArtPose last{};
    Memory memory{};
    Output smoothed{};
    float t=0,x=0,y=0,z=0,tilt=0,fade=0,accents[10]{};
    double previous=0;
    bool focused=false;
} a;
GLuint compile(GLenum type,const char *src){
    GLuint id=glCreateShader(type);
    glShaderSource(id,1,&src,nullptr);glCompileShader(id);
    GLint ok=0; glGetShaderiv(id,GL_COMPILE_STATUS,&ok);
    if(!ok){
        char b[1024]={};glGetShaderInfoLog(id,sizeof b,nullptr,b);
        ART_LOG("Shader %s",b);
        glDeleteShader(id);return 0;
    }
    return id;
}
}
void art_start(android_app *app){
    a=State{};
    modal_start(app);
    GLuint vs=compile(GL_VERTEX_SHADER,vert),fs=compile(GL_FRAGMENT_SHADER,frag);
    if(vs && fs){
        a.shader=glCreateProgram();glAttachShader(a.shader,vs);glAttachShader(a.shader,fs);
        glLinkProgram(a.shader);
        GLint ok=0;glGetProgramiv(a.shader,GL_LINK_STATUS,&ok);
        if(!ok){
            char b[1024]={};glGetProgramInfoLog(a.shader,sizeof b,nullptr,b);
            ART_LOG("Link %s",b);
            glDeleteProgram(a.shader);a.shader=0;
        }
    }
    if(vs)glDeleteShader(vs);
    if(fs)glDeleteShader(fs);
    if(!a.shader)return;
    glGenVertexArrays(1,&a.vao);
    a.eye=glGetUniformLocation(a.shader,"eye");
    a.rot=glGetUniformLocation(a.shader,"rot");
    a.tangents=glGetUniformLocation(a.shader,"tangents");
    a.form=glGetUniformLocation(a.shader,"form");
    a.scene=glGetUniformLocation(a.shader,"scene");
    a.style=glGetUniformLocation(a.shader,"style");
    a.gesture=glGetUniformLocation(a.shader,"gesture");
    a.accent=glGetUniformLocation(a.shader,"accent[0]");
    if(!a.hands.start()) ART_LOG("%s","Could not render hand ribbons");
}
void art_focus(bool active){
    a.focused=active;
    a.previous=0;
    a.last={};
    a.memory={};
    a.fade=a.x=a.y=a.z=a.tilt=0;
    for(auto& value:a.accents)value=0;
    modal_fingers(nullptr);
    modal_focus(active);
}
void art_update(double time,const ArtPose& p){
    if(!a.focused || !a.shader || !p.head){
        a.previous=0;
        a.last={};
        for(auto& value:a.accents)value=0;
        modal_fingers(nullptr);
        modal_output(110,0);
        return;
    }
    const float elapsed=float(time-a.previous);
    const bool continuous=a.previous>0 && elapsed>.001f && elapsed<.1f && a.last.head;
    const float dt=continuous?elapsed:1.f/72;
    auto movement=expression::sample(p,a.last,continuous?dt:0,ART_STYLE);
    auto* x=movement.x;
    bool mic=false,cam=false;
    modal_read(x[SOUND],x[LIGHT],x[MOTION],mic,cam);
    x[MIC_PRESENT]=float(mic); x[CAMERA_PRESENT]=float(cam);
    a.smoothed=step_art(&artwork,&a.memory,x,dt);
    const float* v=a.smoothed.v;
    a.t+=dt*(.20f+v[DRIVE]*1.65f);
    const float k=1-std::exp(-dt/.125f);
    a.x+=k*(.74f*movement.side-a.x);
    a.y+=k*(.55f*(x[LIFT]-.5f)-a.y);
    a.z+=k*(.40f*(x[REACH]-.5f)-a.z);
    a.tilt+=k*(1.55f*(x[TILT]-.5f)-a.tilt);
    for(int i=0;i<10;i++){
        const float delta=movement.accents[i]-a.accents[i];
        a.accents[i]+=delta*(1-std::exp(-dt/(delta>0?.033f:.10f)));
        // Exponential release can stall at a tiny positive target. Let the
        // voice finish its own release, without gating quiet live controls.
        if(movement.accents[i]==0.f && a.accents[i]<1e-5f) a.accents[i]=0.f;
    }
    a.fade=std::min(1.f,a.fade+dt*1.4f);
    modal_fingers(a.accents);
    modal_output(82.407f*std::exp2(2*v[PITCH]), v[LEVEL]*a.fade);
    a.last=p;a.previous=time;
}
void art_draw(const XrView& view,int w,int h){
    glViewport(0,0,w,h);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearColor(.0025f,.004f,.009f,1);
    glClear(GL_COLOR_BUFFER_BIT);
    if(!a.shader)return;
    glUseProgram(a.shader);glBindVertexArray(a.vao);
    auto& p=view.pose.position;auto& q=view.pose.orientation;auto& f=view.fov;
    glUniform3f(a.eye,p.x,p.y,p.z);glUniform4f(a.rot,q.x,q.y,q.z,q.w);
    glUniform4f(a.tangents,std::tan(f.angleLeft),std::tan(f.angleRight),std::tan(f.angleDown),std::tan(f.angleUp));
    glUniform4fv(a.form,1,a.smoothed.v);
    glUniform4f(a.scene,a.t,a.x,a.y,a.fade);
    glUniform1f(a.style,float(ART_STYLE));
    glUniform3f(a.gesture,a.tilt,a.z,a.smoothed.v[GLOW]);
    glUniform1fv(a.accent,10,a.accents);
    glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,290,60);
    glDisable(GL_BLEND);glBindVertexArray(0);glUseProgram(0);
    a.hands.draw(view,a.last,a.accents,a.fade);
}
void art_stop(){
    modal_stop();
    a.hands.stop();
    if(a.shader)glDeleteProgram(a.shader);
    if(a.vao)glDeleteVertexArrays(1,&a.vao);
    a={};
}
