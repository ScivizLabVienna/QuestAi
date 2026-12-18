/* Offscreen host render, no tracker, camera, Android or external XR runtime required. */
#include "artwork_host.h"
#include "modal.h"
#include "performance.h"
#include "voices.h"
#include "hand_ribbons.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <vector>
static float gains[10],targetHz=110,targetAmp=0;
void modal_fingers(const float* v){
    for(int i=0;i<10;i++){
        gains[i]=v?v[i]:0;
        assert(std::isfinite(gains[i])&&gains[i]>=0&&gains[i]<=1);
    }
}
void modal_start(android_app*){}
void modal_stop(){}
void modal_focus(bool){}
void modal_output(float hz,float volume){
    assert(std::isfinite(hz)&&hz>=80&&hz<350);
    targetHz=hz;targetAmp=.055f*volume;
    assert(std::isfinite(volume)&&volume>=0&&volume<=1);
}
void modal_read(float& mic,float& l,float& d,bool& m,bool& c){
    mic=0;l=.5f;d=0;m=c=false;
}
// Test the real artwork-to-audio targets, not a pre-zeroed mixer input.
static void checkRelease(int rate){
    art_focus(false);art_focus(true);
    auto both=performance_pose(1.f),right=both;
    right.left=right.lorient=right.ltips=right.lshape=false;
    for(auto& joint:right.joints[0])joint={};
    ArtPose rest{};rest.head=true;rest.qw=1;
    int frame=0;
    auto update=[&](const ArtPose& pose){art_update(200.+(++frame)/double(rate),pose);};
    for(int k=0;k<rate;k++)update(both);
    float before[10];
    for(int i=0;i<10;i++){
        before[i]=gains[i];
        assert(before[i]>0);
    }
    update(right);
    for(int i=0;i<5;i++)assert(gains[i]>0 && gains[i]<before[i]);
    for(int k=1;k<2*rate;k++)update(right);
    for(int i=0;i<5;i++){
        assert(gains[i]==0);
        assert(gains[i+5]>=before[i+5]);
    }
    for(int k=0;k<2*rate;k++)update(rest);
    for(float a:gains)assert(a==0);
    // A very small *live* input must not be treated as silence.
    auto quiet=rest;
    auto& tip=quiet.joints[0][XR_HAND_JOINT_INDEX_TIP_EXT];
    tip.position=true;
    update(quiet);
    tip.x=1e-7f;
    update(quiet);
    assert(gains[1]>0 && gains[1]<1e-5f);
    update(rest);
    for(float a:gains)assert(a==0);
    update(both);
    for(int i=0;i<10;i++)assert(gains[i]>0 && gains[i]<before[i]);
    std::printf("PASS. Hand release, silence and re-entry at %d simulated samples/s.\n",rate);
}
// Isolate finger output from the continuous base tone. Feed the block mixer
// the most recent artwork gains at 48 kHz, without an Android audio stream.
static void checkRestMix(int rate){
    art_focus(false);art_focus(true);
    ArtPose rest{};rest.head=true;rest.qw=1;
    const auto held=performance_pose(1.f);
    FingerVoices voices;
    constexpr int sr=48000;
    int last=-1;
    double power=0;
    for(int k=0;k<17*rate;k++){
        art_update(200.+k/double(rate),k<rate || k>=16*rate ? held : rest);
        for(int j=k*sr/rate;j<(k+1)*sr/rate;j++){
            if(j%240==0)voices.prepare(sr,gains);
            const float s=voices.mix(0.f,123.45f);
            assert(std::isfinite(s) && std::abs(s)<=1);
            if(k>=16*rate)power+=double(s)*s;
            else if(s!=0)last=j;
        }
    }
    std::printf("%d Hz simulation: last finger sample %d, return RMS %.8f\n",rate,last,std::sqrt(power/sr));
    assert(last>=sr && last<3*sr && power>0);
}
int main(int argc,char **argv){
    constexpr int W=960,H=720;
    auto display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(display!=EGL_NO_DISPLAY && eglInitialize(display,nullptr,nullptr));
    EGLConfig cfg;EGLint count;
    EGLint spec[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
                   EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
    assert(eglChooseConfig(display,spec,&cfg,1,&count)&&count);
    EGLint size[]={EGL_WIDTH,W,EGL_HEIGHT,H,EGL_NONE};
    EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,cfg,size);
    auto context=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ctx);
    assert(eglMakeCurrent(display,surface,surface,context));
    std::printf("GLES: %s\n",glGetString(GL_RENDERER));
    GLuint fbo=0,tex=0;
    glGenFramebuffers(1,&fbo);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo);
    glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_SRGB8_ALPHA8,W,H);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    art_start(nullptr);art_focus(true);
    XrView eye{};eye.type=XR_TYPE_VIEW; eye.pose.orientation.w=1;
    eye.fov={-.74f,.74f,.60f,-.60f};
    std::vector<uint8_t> v(W*H*4),prev;
    // Optional mono preview. Write bottom-up RGBA and audio for ffmpeg.
    if(argc==4){
        auto* frames=std::fopen(argv[2],"wb");assert(frames);
        auto* audio=std::fopen(argv[3],"wb");assert(audio);
        FingerVoices voices;
        float phase=0,amplitude=0,hz=110;
        constexpr float tau=6.28318530718f,rate=48000;
        const float glide=1-std::exp(-1.f/(.016f*rate));
        for(int k=0;k<900;k++){
            art_update(10+k/90.,performance_pose(k/90.f));
            voices.prepare(rate,gains);
            for(int i=k*48000/90;i<(k+1)*48000/90;i++){
                amplitude+=(targetAmp-amplitude)*glide;
                hz+=(targetHz-hz)*glide;
                phase+=tau*hz/rate;
                if(phase>=tau)phase-=tau;
                float sample=amplitude*voices.mix(std::sin(phase),hz);
                assert(std::fwrite(&sample,sizeof(float),1,audio)==1);
            }
            if(k%3==0){
                art_draw(eye,W,H);
                glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,v.data());
                assert(glGetError()==GL_NO_ERROR && std::fwrite(v.data(),1,v.size(),frames)==v.size());
            }
        }
        assert(!std::fclose(audio)&&!std::fclose(frames));
        art_focus(false);art_stop();art_start(nullptr);art_focus(true);
    }
    for(int k=0;k<473;k++)art_update(100+k/72.,performance_pose(k/72.f));
    for(int side=0;side<2;side++){
        eye.pose.position.x=side?.032f:-.032f;
        art_draw(eye,W,H);
        glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,v.data());
        assert(glGetError()==GL_NO_ERROR);
        int lit=0;for(size_t i=0;i<v.size();i+=4) if(v[i]+v[i+1]+v[i+2]>130)++lit;
        std::printf("eye %d, lit pixels %d\n",side,lit);
        assert(lit>2000&&lit<W*H/2&&prev!=v);
        if(side==0 && argc>1){
            auto* file=std::fopen(argv[1],"wb");assert(file);
            std::fprintf(file,"P6\n%d %d\n255\n",W,H);
            for(int y=H-1;y>=0;y--)for(int x=0;x<W;x++)std::fwrite(&v[4*(y*W+x)],1,3,file);
            std::fclose(file);
        }
        prev=v;
    }
    // Check that all digit accents reach the rendered framebuffer.
    HandRibbons ribbons;
    assert(ribbons.start());
    const ArtPose posed=performance_pose(1.f);
    float intensity[10]{};
    auto drawHands=[&](const ArtPose& pose){
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        ribbons.draw(eye,pose,intensity,1);
        glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,v.data());
        assert(glGetError()==GL_NO_ERROR);
    };
    drawHands(ArtPose{});auto blank=v;
    drawHands(posed);assert(v!=blank);prev=v;
    for(int i=0;i<10;i++){
        intensity[i]=1;drawHands(posed);assert(v!=prev);intensity[i]=0;
    }
    drawHands(ArtPose{});assert(v==blank);
    ribbons.stop();
    art_update(104.,ArtPose{});
    for(float a:gains)assert(a==0);
    for(int rate:{72,90}){
        checkRelease(rate);
        checkRestMix(rate);
    }
    art_focus(false);art_stop();
    glDeleteTextures(1,&tex);glDeleteFramebuffers(1,&fbo);
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,context);eglDestroySurface(display,surface);eglTerminate(display);
}
