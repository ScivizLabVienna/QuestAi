// Device signals stay in process. Only envelope, luma and frame-change scalars
// cross to the renderer. Camera and audio each have one owner off the XR thread.
#include <android_native_app_glue.h>
#include "modal.h"
#include "voices.h"
#include <aaudio/AAudio.h>
#if ART_CAMERA
#include <camera/NdkCameraManager.h>
#include <media/NdkImageReader.h>
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <thread>

namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now().time_since_epoch()).count();
}
float bounded(float v, float low, float high) {
    return std::isfinite(v) ? std::clamp(v, low, high) : low;
}
// Each odd epoch is a new focus session. Never reuse samples across sessions.
std::atomic<unsigned> epoch{0};
std::atomic<bool> quitting{false};
std::thread audioThread;
std::atomic<float> pitch{110}, gain{0};
std::atomic<int64_t> outputTime{0};
std::atomic<int64_t> fingerTime{0};
std::atomic<float> fingerGain[FingerVoices::count]{};
struct Signal {
    std::atomic<float> value{0}, difference{0};
    std::atomic<int64_t> time{0};
    std::atomic<unsigned> session{0};
    void set(unsigned e, float x, float y=0) {
        value=x;
        difference=y;
        time=nowMs();
        session=e;
    }
    bool fresh(unsigned e) const {
        return (e&1u) && session==e && nowMs()-time.load()<350;
    }
} sound, image;

#if ART_MIC || ART_CAMERA
// Workers are native threads. Detach when the worker exits. The activity
// reference from NativeActivity survives until both workers have joined.
struct Permission {
    ANativeActivity* activity;
    JNIEnv* env=nullptr;
    bool attached=false;
    explicit Permission(ANativeActivity* a): activity(a) {
        if (!a || !a->vm) return;
        if (a->vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_6)==JNI_EDETACHED) {
            attached=(a->vm->AttachCurrentThread(&env,nullptr)==JNI_OK);
            if (!attached) env=nullptr;
        }
    }
    ~Permission() {
        if (attached) activity->vm->DetachCurrentThread();
    }
    bool check(const char* permission) {
        if (!env || env->PushLocalFrame(4)!=JNI_OK) {
            if (env && env->ExceptionCheck()) env->ExceptionClear();
            return false;
        }
        jclass cls=env->GetObjectClass(activity->clazz);
        jmethodID mid=cls ? env->GetMethodID(cls,"checkSelfPermission","(Ljava/lang/String;)I") : nullptr;
        jstring name=mid ? env->NewStringUTF(permission) : nullptr;
        bool ok=name && env->CallIntMethod(activity->clazz,mid,name)==0;
        if (env->ExceptionCheck()) { env->ExceptionClear(); ok=false; }
        env->PopLocalFrame(nullptr);
        return ok;
    }
};
#endif

struct Audio {
    AAudioStream* stream=nullptr;
    void close() {
        if (!stream) return;
        AAudioStream_requestStop(stream);
        AAudioStream_close(stream);
        stream=nullptr;
    }
    ~Audio() { close(); }
    void open(aaudio_direction_t direction) {
        if (stream) return;
        AAudioStreamBuilder* builder=nullptr;
        if (AAudio_createStreamBuilder(&builder)!=AAUDIO_OK) return;
        AAudioStreamBuilder_setDirection(builder,direction);
        AAudioStreamBuilder_setChannelCount(builder,1);
        AAudioStreamBuilder_setFormat(builder,AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setPerformanceMode(builder,AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
        const auto status=AAudioStreamBuilder_openStream(builder,&stream);
        AAudioStreamBuilder_delete(builder);
        if (status!=AAUDIO_OK || !stream) { stream=nullptr; return; }
        if (AAudioStream_getFormat(stream)!=AAUDIO_FORMAT_PCM_FLOAT ||
            AAudioStream_getChannelCount(stream)!=1 || AAudioStream_getSampleRate(stream)<=0 ||
            AAudioStream_requestStart(stream)!=AAUDIO_OK) close();
    }
};

void audioLoop([[maybe_unused]] ANativeActivity* activity) {
#if ART_MIC
    Permission permission(activity);
#endif
    while (!quitting) {
        const unsigned e=epoch.load();
        if (!(e&1u)) { std::this_thread::sleep_for(20ms); continue; }
        Audio out;
#if ART_MIC
        Audio in;
        float envelope=0;
        std::array<float,1024> captured{};
#endif
        float phase=0, amplitude=0, hz=110;
        FingerVoices voices;
        std::array<float,240> samples{};
        auto retry=Clock::now();
        while (!quitting && e==epoch.load()) {
            if (Clock::now()>=retry) {
                out.open(AAUDIO_DIRECTION_OUTPUT);
#if ART_MIC
                if (permission.check("android.permission.RECORD_AUDIO")) in.open(AAUDIO_DIRECTION_INPUT);
                else { in.close(); sound.session=0; envelope=0; }
#endif
                retry=Clock::now()+1s;
            }
#if ART_MIC
            if (in.stream) {
                const int n=AAudioStream_read(in.stream,captured.data(),captured.size(),0);
                if (n>0) {
                    double power=0;
                    for (int i=0;i<n;++i) power+=captured[i]*captured[i];
                    const float rms=bounded(8.f*float(std::sqrt(power/n)),0,1);
                    envelope+=(rms-envelope)*(rms>envelope ? .55f : .07f);
                    sound.set(e,envelope);
                } else if (n<0) { in.close(); sound.session=0; }
            }
#endif
            if (!out.stream) { std::this_thread::sleep_for(10ms); continue; }
            const float rate=float(AAudioStream_getSampleRate(out.stream));
            const float glide=1.f-std::exp(-1.f/(.016f*rate));
            constexpr float tau=6.28318530718f;
            const float targetHz=pitch.load();
            const auto time=nowMs();
            const float targetAmp=time-outputTime.load()<250 ? .055f*gain.load() : 0.f;
            float accents[FingerVoices::count]{};
            const auto lastFingers=fingerTime.load();
            if(lastFingers && time-lastFingers<250)
                for(int i=0;i<FingerVoices::count;++i) accents[i]=fingerGain[i].load(std::memory_order_relaxed);
            voices.prepare(rate,accents);
            for (float& sample : samples) {
                hz+=(targetHz-hz)*glide;
                amplitude+=(targetAmp-amplitude)*glide;
                phase+=tau*hz/rate;
                if (phase>=tau) phase-=tau;
                sample=amplitude*voices.mix(std::sin(phase),hz);
            }
            int sent=0;
            while (sent<int(samples.size()) && e==epoch.load() && !quitting) {
                const int n=AAudioStream_write(out.stream,samples.data()+sent,
                    int(samples.size())-sent,20000000);
                if (n<0) { out.close(); amplitude=0; break; }
                sent+=n;
            }
        }
    }
}

#if ART_CAMERA
std::thread cameraThread;
// No camera callback references an Activity, a local reader or a session object.
// Both device errors and unexpected stream loss are caught by a frame timeout.
void disconnect(void*,ACameraDevice*) {}
void deviceError(void*,ACameraDevice*,int) {}
void stateChange(void*,ACameraCaptureSession*) {}

struct Camera {
    ACameraManager* manager=nullptr;
    ACameraDevice* device=nullptr;
    AImageReader* reader=nullptr;
    ACaptureSessionOutputContainer* outputs=nullptr;
    ACaptureSessionOutput* output=nullptr;
    ACameraOutputTarget* target=nullptr;
    ACaptureRequest* request=nullptr;
    ACameraCaptureSession* session=nullptr;
    ACameraDevice_StateCallbacks devCb{nullptr,disconnect,deviceError};
    ACameraCaptureSession_stateCallbacks sesCb{nullptr,stateChange,stateChange,stateChange};
    // Temporary 32x24 sample history for absolute luma change. Includes head
    // motion and exposure shifts, not a person's velocity or a depth estimate.
    std::array<uint8_t,32*24> previous{};
    bool hadFrame=false;
    ~Camera() {
        if (session) {
            ACameraCaptureSession_stopRepeating(session);
            ACameraCaptureSession_close(session);
        }
        if (device) ACameraDevice_close(device);
        if (request) ACaptureRequest_free(request);
        if (target) ACameraOutputTarget_free(target);
        if (outputs) ACaptureSessionOutputContainer_free(outputs);
        if (output) ACaptureSessionOutput_free(output);
        if (reader) AImageReader_delete(reader);
        if (manager) ACameraManager_delete(manager);
    }
    bool select(const char* id) {
        ACameraMetadata* m=nullptr;
        if (ACameraManager_getCameraCharacteristics(manager,id,&m)!=ACAMERA_OK || !m) return false;
        ACameraMetadata_const_entry source{}, modes{};
        // Meta PCA vendor descriptor for com.meta.extra_metadata.camera_source.
        const bool passthrough=ACameraMetadata_getConstEntry(m,0x80004d00u,&source)==ACAMERA_OK &&
            source.count && source.type==ACAMERA_TYPE_INT32 && source.data.i32[0]==0;
        bool supported=false;
        if (passthrough && ACameraMetadata_getConstEntry(m,
            ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS,&modes)==ACAMERA_OK &&
            modes.type==ACAMERA_TYPE_INT32) {
            for (uint32_t i=0;i+3<modes.count;i+=4) {
                auto p=modes.data.i32+i;
                if (p[0]==AIMAGE_FORMAT_YUV_420_888 && p[1]==1280 && p[2]==960 &&
                    p[3]==ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT) {
                    supported=true; break;
                }
            }
        }
        ACameraMetadata_free(m);
        return supported;
    }
    bool open() {
        manager=ACameraManager_create();
        ACameraIdList* ids=nullptr;
        if (!manager || ACameraManager_getCameraIdList(manager,&ids)!=ACAMERA_OK || !ids)
            return false;
        for (int i=0; i<ids->numCameras; ++i) {
            const char* id=ids->cameraIds[i];
            if (select(id) && ACameraManager_openCamera(manager,id,&devCb,&device)==ACAMERA_OK)
                break;
            device=nullptr;
        }
        ACameraManager_deleteCameraIdList(ids);
        ANativeWindow* window=nullptr; // owned by reader
        int sequence=0;
        return device &&
            AImageReader_new(1280,960,AIMAGE_FORMAT_YUV_420_888,3,&reader)==AMEDIA_OK &&
            AImageReader_getWindow(reader,&window)==AMEDIA_OK &&
            ACaptureSessionOutputContainer_create(&outputs)==ACAMERA_OK &&
            ACaptureSessionOutput_create(window,&output)==ACAMERA_OK &&
            ACaptureSessionOutputContainer_add(outputs,output)==ACAMERA_OK &&
            ACameraOutputTarget_create(window,&target)==ACAMERA_OK &&
            ACameraDevice_createCaptureRequest(device,TEMPLATE_PREVIEW,&request)==ACAMERA_OK &&
            ACaptureRequest_addTarget(request,target)==ACAMERA_OK &&
            ACameraDevice_createCaptureSession(device,outputs,&sesCb,&session)==ACAMERA_OK &&
            ACameraCaptureSession_setRepeatingRequest(session,nullptr,1,&request,&sequence)==ACAMERA_OK;
    }
    bool poll(unsigned e) {
        AImage* frame=nullptr;
        if (AImageReader_acquireLatestImage(reader,&frame)!=AMEDIA_OK || !frame) return false;
        int32_t w=0,h=0,row=0,pixel=0;
        uint8_t* y=nullptr;
        int len=0;
        const bool valid=AImage_getWidth(frame,&w)==AMEDIA_OK && w==1280 &&
            AImage_getHeight(frame,&h)==AMEDIA_OK && h==960 &&
            AImage_getPlaneRowStride(frame,0,&row)==AMEDIA_OK && row>0 &&
            AImage_getPlanePixelStride(frame,0,&pixel)==AMEDIA_OK && pixel>0 &&
            AImage_getPlaneData(frame,0,&y,&len)==AMEDIA_OK && y &&
            int64_t(row)*(h-1)+int64_t(pixel)*(w-1)<len;
        if (valid) {
            int sum=0,diff=0,index=0;
            for (int v=20; v<h; v+=40) for (int u=20; u<w; u+=40) {
                const uint8_t value=y[v*row+u*pixel];
                sum+=value;
                diff+=std::abs(int(value)-int(previous[index]));
                previous[index++]=value;
            }
            const float scale=1.f/(255.f*index);
            image.set(e,sum*scale,hadFrame ? std::min(1.f,diff*scale*4.f) : 0.f);
            hadFrame=true;
        }
        AImage_delete(frame);
        return valid;
    }
};
void cameraLoop(ANativeActivity* activity) {
    Permission permission(activity);
    const auto allowed=[&] { return permission.check("horizonos.permission.HEADSET_CAMERA"); };
    while (!quitting) {
        const unsigned e=epoch.load();
        if (!(e&1u)) { std::this_thread::sleep_for(25ms); continue; }
        {
            Camera camera;
            if (allowed() && camera.open()) {
                auto check=Clock::now()+1s;
                auto timeout=Clock::now()+3s;
                while (e==epoch.load() && !quitting && Clock::now()<timeout) {
                    if (Clock::now()>=check) {
                        if (!allowed()) break;
                        check=Clock::now()+1s;
                    }
                    if (camera.poll(e)) timeout=Clock::now()+2s;
                    std::this_thread::sleep_for(32ms);
                }
            }
        }
        image.session=0;
        for (int i=0;i<40 && !quitting && e==epoch.load();++i)
            std::this_thread::sleep_for(25ms);
    }
}
#endif
} // namespace

// Called only by the owner XR thread. No stream operations on the frame path.
void modal_start(android_app* app) {
    if (audioThread.joinable()) modal_stop();
    quitting=false;
    epoch=0;
    sound.session=0;
    image.session=0;
    outputTime=0;
    fingerTime=0;
    gain=0;
    pitch=110;
    audioThread=std::thread(audioLoop,app->activity);
#if ART_CAMERA
    cameraThread=std::thread(cameraLoop,app->activity);
#endif
}

void modal_focus(bool active) {
    if (active!=bool(epoch.load()&1u)) {
        gain=0;
        fingerTime=0;
        ++epoch;
    }
}

void modal_output(float hz,float volume) {
    pitch=bounded(hz,40.f,1800.f);
    gain=bounded(volume,0,1);
    outputTime=nowMs();
}

void modal_fingers(const float* accents) {
    if(!accents) { fingerTime=0; return; }
    for(int i=0;i<FingerVoices::count;++i)
        fingerGain[i].store(accents[i],std::memory_order_relaxed);
    fingerTime=nowMs();
}

void modal_read(float& mic,float& light,float& movement,bool& hasMic,bool& hasCamera) {
    const unsigned e=epoch.load();
    hasMic=sound.fresh(e);
    hasCamera=image.fresh(e);
    mic=hasMic ? sound.value.load() : 0.f;
    light=hasCamera ? image.value.load() : 0.f;
    movement=hasCamera ? image.difference.load() : 0.f;
}

void modal_stop() {
    modal_focus(false);
    quitting=true;
    if (audioThread.joinable()) audioThread.join();
#if ART_CAMERA
    if (cameraThread.joinable()) cameraThread.join();
#endif
}
