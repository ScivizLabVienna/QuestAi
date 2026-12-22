// Android / OpenXR shell. The artwork owns its rendering and signal processing.
#include <jni.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include "artwork_host.h"
#include "hand_tracking.h"
#include "local_space.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <vector>

namespace {
constexpr XrViewConfigurationType stereo = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
constexpr XrPosef origin{{0,0,0,1},{0,0,0}};
constexpr auto validPose = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
constexpr auto trackedPose = validPose | XR_SPACE_LOCATION_POSITION_TRACKED_BIT |
                             XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;

bool error(const char* comment, int code=0) {
    __android_log_print(ANDROID_LOG_ERROR,"QuestArtwork","%s (%d)",comment,code);
    return false;
}
#define XR_CHECK(call) do { XrResult result_=(call); if(XR_FAILED(result_)) return error(#call,result_); } while(0)

struct Eye {
    XrSwapchain chain = XR_NULL_HANDLE;
    int32_t w=0,h=0;
    std::vector<XrSwapchainImageOpenGLESKHR> images;
};

struct Shell {
    android_app* app;
    EGLDisplay display=EGL_NO_DISPLAY;
    EGLConfig config=nullptr;
    EGLContext context=EGL_NO_CONTEXT;
    EGLSurface surface=EGL_NO_SURFACE;
    XrInstance instance=XR_NULL_HANDLE;
    XrSystemId system=XR_NULL_SYSTEM_ID;
    XrSession session=XR_NULL_HANDLE;
    XrSpace local=XR_NULL_HANDLE, head=XR_NULL_HANDLE;
    LocalSpaceChanges localChanges;
    XrHandTrackerEXT trackers[2]{};
    PFN_xrLocateHandJointsEXT locateHand=nullptr;
    PFN_xrDestroyHandTrackerEXT destroyHand=nullptr;
#ifdef XR_EXT_hand_tracking_data_source
    bool checkSource=false;
#endif
    Eye eyes[2];
    GLuint fbo=0;
    XrSessionState state=XR_SESSION_STATE_UNKNOWN;
    bool running=false, resumed=false, windowFocus=true, active=false, started=false, quit=false;

    explicit Shell(android_app* a):app(a) {}
    void focus() {
        const bool current=started && running && resumed && windowFocus && state==XR_SESSION_STATE_FOCUSED;
        if(current!=active) { active=current; art_focus(active); }
    }

    bool initEGL() {
        display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display==EGL_NO_DISPLAY || !eglInitialize(display,nullptr,nullptr) ||
            !eglBindAPI(EGL_OPENGL_ES_API)) return error("EGL display",eglGetError());
        EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT|EGL_WINDOW_BIT,
            EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,
            EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
        EGLint count=0;
        if(!eglChooseConfig(display,attrs,&config,1,&count)||count<1) return error("EGL config",eglGetError());
        EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
        context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctx);
        EGLint pb[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
        surface=eglCreatePbufferSurface(display,config,pb);
        if(context==EGL_NO_CONTEXT || surface==EGL_NO_SURFACE ||
           !eglMakeCurrent(display,surface,surface,context)) return error("GLES3 context",eglGetError());
        return true;
    }

    bool initXR() {
        PFN_xrInitializeLoaderKHR init=nullptr;
        XR_CHECK(xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",
            reinterpret_cast<PFN_xrVoidFunction*>(&init)));
        XrLoaderInitInfoAndroidKHR androidLoader{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        androidLoader.applicationVM=app->activity->vm;
        androidLoader.applicationContext=app->activity->clazz;
        if(!init) return error("Missing Android loader");
        XR_CHECK(init(reinterpret_cast<const XrLoaderInitInfoBaseHeaderKHR*>(&androidLoader)));

        XrInstanceCreateInfoAndroidKHR androidInfo{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
        androidInfo.applicationVM=app->activity->vm;
        androidInfo.applicationActivity=app->activity->clazz;
        std::vector<const char*> extensions={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,
                                             XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
        uint32_t count=0;
        XR_CHECK(xrEnumerateInstanceExtensionProperties(nullptr,0,&count,nullptr));
        std::vector<XrExtensionProperties> available(count);
        for(auto& ext:available) ext.type=XR_TYPE_EXTENSION_PROPERTIES;
        XR_CHECK(xrEnumerateInstanceExtensionProperties(nullptr,count,&count,available.data()));
        const auto supports=[&](const char* name) {
            return std::any_of(available.begin(),available.end(),[&](const auto& ext) {
                return std::strcmp(ext.extensionName,name)==0;
            });
        };
        const bool hands=supports(XR_EXT_HAND_TRACKING_EXTENSION_NAME);
        if(hands) {
            extensions.push_back(XR_EXT_HAND_TRACKING_EXTENSION_NAME);
#ifdef XR_EXT_hand_tracking_data_source
            checkSource=supports(XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME);
            if(checkSource) extensions.push_back(XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME);
#endif
        }
        XrInstanceCreateInfo ii{XR_TYPE_INSTANCE_CREATE_INFO};
        ii.next=&androidInfo;
        std::snprintf(ii.applicationInfo.applicationName,XR_MAX_APPLICATION_NAME_SIZE,"QuestArtwork");
        ii.applicationInfo.applicationVersion=2;
        ii.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);
        ii.enabledExtensionCount=static_cast<uint32_t>(extensions.size());
        ii.enabledExtensionNames=extensions.data();
        XR_CHECK(xrCreateInstance(&ii,&instance));
        XrSystemGetInfo sys{XR_TYPE_SYSTEM_GET_INFO};
        sys.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        XR_CHECK(xrGetSystem(instance,&sys,&system));
        PFN_xrGetOpenGLESGraphicsRequirementsKHR query=nullptr;
        XR_CHECK(xrGetInstanceProcAddr(instance,"xrGetOpenGLESGraphicsRequirementsKHR",
            reinterpret_cast<PFN_xrVoidFunction*>(&query)));
        XrGraphicsRequirementsOpenGLESKHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
        if(!query) return error("Missing OpenGL ES binding");
        XR_CHECK(query(instance,system,&req));
        if(!initEGL()) return false;
        GLint major=0,minor=0;
        glGetIntegerv(GL_MAJOR_VERSION,&major);
        glGetIntegerv(GL_MINOR_VERSION,&minor);
        if(XR_MAKE_VERSION(major,minor,0)<req.minApiVersionSupported) return error("Insufficient GLES version");
        XrGraphicsBindingOpenGLESAndroidKHR gl{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};
        gl.display=display; gl.config=config; gl.context=context;
        XrSessionCreateInfo si{XR_TYPE_SESSION_CREATE_INFO};
        si.next=&gl; si.systemId=system;
        XR_CHECK(xrCreateSession(instance,&si,&session));

        XrReferenceSpaceCreateInfo space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        space.poseInReferenceSpace=origin;
        space.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
        XR_CHECK(xrCreateReferenceSpace(session,&space,&local));
        space.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;
        XR_CHECK(xrCreateReferenceSpace(session,&space,&head));
        if(!hands || !initHands())
            __android_log_print(ANDROID_LOG_WARN,"QuestArtwork","Hand tracking unavailable, using neutral hand inputs");
        return swapchains();
    }

    bool initHands() {
        XrSystemHandTrackingPropertiesEXT support{XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT};
        XrSystemProperties props{XR_TYPE_SYSTEM_PROPERTIES};
        props.next=&support;
        XR_CHECK(xrGetSystemProperties(instance,system,&props));
        if(!support.supportsHandTracking) return false;
        PFN_xrCreateHandTrackerEXT createHand=nullptr;
        XR_CHECK(xrGetInstanceProcAddr(instance,"xrCreateHandTrackerEXT",
            reinterpret_cast<PFN_xrVoidFunction*>(&createHand)));
        XR_CHECK(xrGetInstanceProcAddr(instance,"xrLocateHandJointsEXT",
            reinterpret_cast<PFN_xrVoidFunction*>(&locateHand)));
        XR_CHECK(xrGetInstanceProcAddr(instance,"xrDestroyHandTrackerEXT",
            reinterpret_cast<PFN_xrVoidFunction*>(&destroyHand)));
        if(!createHand || !locateHand || !destroyHand) return false;

        XrHandTrackerCreateInfoEXT ci{XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT};
        ci.handJointSet=XR_HAND_JOINT_SET_DEFAULT_EXT;
#ifdef XR_EXT_hand_tracking_data_source
        XrHandTrackingDataSourceEXT source=XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT;
        XrHandTrackingDataSourceInfoEXT request{XR_TYPE_HAND_TRACKING_DATA_SOURCE_INFO_EXT};
        request.requestedDataSourceCount=1;
        request.requestedDataSources=&source;
        if(checkSource) ci.next=&request;
#endif
        for(int i=0;i<2;++i) {
            ci.hand=i?XR_HAND_RIGHT_EXT:XR_HAND_LEFT_EXT;
            XrHandTrackerEXT tracker=XR_NULL_HANDLE;
            const auto result=createHand(session,&ci,&tracker);
            if(XR_SUCCEEDED(result)) trackers[i]=tracker;
            else error(i?"Right hand tracker unavailable":"Left hand tracker unavailable",result);
        }
        return trackers[0] || trackers[1];
    }

    bool swapchains() {
        XrViewConfigurationView cfg[2]{{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};
        uint32_t n=0;
        XR_CHECK(xrEnumerateViewConfigurationViews(instance,system,stereo,2,&n,cfg));
        if(n!=2) return error("Stereo views required");
        XR_CHECK(xrEnumerateSwapchainFormats(session,0,&n,nullptr));
        std::vector<int64_t> formats(n);
        XR_CHECK(xrEnumerateSwapchainFormats(session,n,&n,formats.data()));
        int64_t chosen=0;
        for(auto f:{GL_SRGB8_ALPHA8,GL_RGBA8})
            if(std::find(formats.begin(),formats.end(),f)!=formats.end()) {chosen=f;break;}
        if(!chosen) return error("No compatible color format");
        for(int i=0;i<2;++i) {
            Eye& eye=eyes[i];
            XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
            ci.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
            ci.format=chosen;
            ci.width=cfg[i].recommendedImageRectWidth; ci.height=cfg[i].recommendedImageRectHeight;
            ci.arraySize=ci.faceCount=ci.sampleCount=ci.mipCount=1;
            eye.w=static_cast<int32_t>(ci.width); eye.h=static_cast<int32_t>(ci.height);
            XR_CHECK(xrCreateSwapchain(session,&ci,&eye.chain));
            XR_CHECK(xrEnumerateSwapchainImages(eye.chain,0,&n,nullptr));
            if(!n) return error("Empty swapchain");
            eye.images.resize(n);
            for(auto& image:eye.images) image.type=XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR;
            XR_CHECK(xrEnumerateSwapchainImages(eye.chain,n,&n,
                reinterpret_cast<XrSwapchainImageBaseHeader*>(eye.images.data())));
        }
        glGenFramebuffers(1,&fbo);
        return fbo!=0;
    }

    bool events() {
        for(;;) {
            XrEventDataBuffer buffer{XR_TYPE_EVENT_DATA_BUFFER};
            XrResult result=xrPollEvent(instance,&buffer);
            if(result==XR_EVENT_UNAVAILABLE) return true;
            if(XR_FAILED(result)) return error("xrPollEvent",result);
            if(buffer.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING){quit=true;return true;}
            if(buffer.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) {
                localChanges.observe(session,*reinterpret_cast<const XrEventDataReferenceSpaceChangePending*>(&buffer));
                continue;
            }
            if(buffer.type!=XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) continue;
            const auto& change=*reinterpret_cast<const XrEventDataSessionStateChanged*>(&buffer);
            if(change.session!=session) continue;
            state=change.state;
            if(state==XR_SESSION_STATE_READY && !running) {
                XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                begin.primaryViewConfigurationType=stereo;
                XR_CHECK(xrBeginSession(session,&begin));
                running=true;
            } else if(state==XR_SESSION_STATE_STOPPING && running) {
                XR_CHECK(xrEndSession(session));
                running=false;
            } else if(state==XR_SESSION_STATE_EXITING || state==XR_SESSION_STATE_LOSS_PENDING) {
                quit=true;
            }
            focus();
            if(quit) return true;
        }
    }

    hand_tracking::Sample hand(int i,XrTime time,ArtJoint (&out)[XR_HAND_JOINT_COUNT_EXT]) const {
        if(!trackers[i]) return {};
        XrHandJointsLocateInfoEXT info{XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT};
        info.baseSpace=local;
        info.time=time;
        XrHandJointLocationEXT joints[XR_HAND_JOINT_COUNT_EXT]{};
        XrHandJointLocationsEXT locations{XR_TYPE_HAND_JOINT_LOCATIONS_EXT};
        locations.jointCount=XR_HAND_JOINT_COUNT_EXT;
        locations.jointLocations=joints;
#ifdef XR_EXT_hand_tracking_data_source
        XrHandTrackingDataSourceStateEXT source{XR_TYPE_HAND_TRACKING_DATA_SOURCE_STATE_EXT};
        if(checkSource) locations.next=&source;
#endif
        if(XR_FAILED(locateHand(trackers[i],&info,&locations))) return {};
#ifdef XR_EXT_hand_tracking_data_source
        if(checkSource && (!source.isActive || source.dataSource!=XR_HAND_TRACKING_DATA_SOURCE_UNOBSTRUCTED_EXT))
            return {};
#endif
        return hand_tracking::decode(locations,out);
    }

    void update(XrTime time) {
        ArtPose p{}; p.qw=1;
        p.localSpaceChanged=localChanges.advance(time);
        XrSpaceLocation h{XR_TYPE_SPACE_LOCATION};
        if(XR_SUCCEEDED(xrLocateSpace(head,local,time,&h)) && (h.locationFlags&trackedPose)==trackedPose) {
            p.head=true;
            const auto& pos=h.pose.position;
            const auto& q=h.pose.orientation;
            p.hx=pos.x; p.hy=pos.y; p.hz=pos.z; p.qw=q.w; p.qx=q.x; p.qy=q.y; p.qz=q.z;
        }
        const auto l=hand(0,time,p.joints[0]),r=hand(1,time,p.joints[1]);
        p.left=l.tracked; p.lx=l.palm.x; p.ly=l.palm.y; p.lz=l.palm.z;
        p.ltips=l.tips; p.lpinch=l.pinch; p.lshape=l.shape; p.lopen=l.open;
        p.lorient=l.orient; p.lnormalX=l.normal.x; p.lnormalY=l.normal.y; p.lnormalZ=l.normal.z;
        p.right=r.tracked; p.rx=r.palm.x; p.ry=r.palm.y; p.rz=r.palm.z;
        p.rtips=r.tips; p.rpinch=r.pinch; p.rshape=r.shape; p.ropen=r.open;
        p.rorient=r.orient; p.rnormalX=r.normal.x; p.rnormalY=r.normal.y; p.rnormalZ=r.normal.z;
        art_update(double(time)*1e-9,p);
    }

    bool drawEye(Eye& eye,const XrView& view,XrCompositionLayerProjectionView& out) {
        uint32_t ix=0;
        XrSwapchainImageAcquireInfo acq{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
        XR_CHECK(xrAcquireSwapchainImage(eye.chain,&acq,&ix));
        XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
        wi.timeout=XR_INFINITE_DURATION;
        XR_CHECK(xrWaitSwapchainImage(eye.chain,&wi));
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,eye.images[ix].image,0);
        const bool complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        if(complete) art_draw(view,eye.w,eye.h);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glFlush();
        XrSwapchainImageReleaseInfo rel{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
        XR_CHECK(xrReleaseSwapchainImage(eye.chain,&rel));
        if(!complete) return error("Incomplete eye framebuffer");
        out.pose=view.pose; out.fov=view.fov;
        out.subImage.swapchain=eye.chain;
        out.subImage.imageRect.extent={eye.w,eye.h};
        return true;
    }

    bool frame() {
        XrFrameState fs{XR_TYPE_FRAME_STATE};
        XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};
        XR_CHECK(xrWaitFrame(session,&wait,&fs));
        XrFrameBeginInfo begin{XR_TYPE_FRAME_BEGIN_INFO};
        XR_CHECK(xrBeginFrame(session,&begin));
        XrCompositionLayerProjectionView proj[2]{{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},
                                                   {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
        XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        layer.space=local; layer.viewCount=2; layer.views=proj;
        const auto* base=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer);
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
        end.displayTime=fs.predictedDisplayTime; end.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        bool ok=true;
        if(fs.shouldRender && resumed) {
            XrView views[2]{{XR_TYPE_VIEW},{XR_TYPE_VIEW}};
            XrViewLocateInfo loc{XR_TYPE_VIEW_LOCATE_INFO};
            loc.viewConfigurationType=stereo; loc.space=local; loc.displayTime=end.displayTime;
            XrViewState vs{XR_TYPE_VIEW_STATE};
            uint32_t n=0;
            const XrResult result=xrLocateViews(session,&loc,&vs,2,&n,views);
            const auto required=XR_VIEW_STATE_ORIENTATION_VALID_BIT|XR_VIEW_STATE_POSITION_VALID_BIT;
            if(XR_FAILED(result)) ok=error("xrLocateViews",result);
            else if(n==2 && (vs.viewStateFlags&required)==required) {
                if(active) update(end.displayTime);
                ok=drawEye(eyes[0],views[0],proj[0]) && drawEye(eyes[1],views[1],proj[1]);
                if(ok) {end.layerCount=1; end.layers=&base;}
            }
        }
        XR_CHECK(xrEndFrame(session,&end));
        return ok;
    }

    ~Shell() {
        if(active) art_focus(false);
        if(started) art_stop();
        if(fbo) glDeleteFramebuffers(1,&fbo);
        for(auto& eye:eyes) if(eye.chain) xrDestroySwapchain(eye.chain);
        for(auto tracker:trackers) if(tracker) destroyHand(tracker);
        if(head) xrDestroySpace(head);
        if(local) xrDestroySpace(local);
        if(session) xrDestroySession(session);
        if(instance) xrDestroyInstance(instance);
        if(display!=EGL_NO_DISPLAY) {
            eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
            if(surface!=EGL_NO_SURFACE) eglDestroySurface(display,surface);
            if(context!=EGL_NO_CONTEXT) eglDestroyContext(display,context);
            eglTerminate(display);
        }
    }
};

bool pump(android_app* app,int delay) {
    // Drain queued lifecycle events without starving the render loop.
    for(int count=0;count<16 && !app->destroyRequested;++count) {
        void* data=nullptr;
        int id=ALooper_pollOnce(count?0:delay,nullptr,nullptr,&data);
        if(id==ALOOPER_POLL_ERROR) return error("Android looper");
        if(id<0) break;
        if(data) {
            auto* src=static_cast<android_poll_source*>(data);
            src->process(app,src);
        }
    }
    return true;
}
} // namespace

extern "C" void android_main(android_app* app) {
    JavaVM* vm=app->activity->vm;
    JNIEnv* env=nullptr;
    if(vm->AttachCurrentThread(&env,nullptr)==0) {
        Shell s(app);
        app->userData=&s;
        app->onAppCmd=[](android_app* a,int32_t command){
            auto& x=*static_cast<Shell*>(a->userData);
            if(command==APP_CMD_RESUME) x.resumed=true;
            if(command==APP_CMD_PAUSE || command==APP_CMD_DESTROY) x.resumed=false;
            if(command==APP_CMD_GAINED_FOCUS) x.windowFocus=true;
            if(command==APP_CMD_LOST_FOCUS) x.windowFocus=false;
            x.focus();
        };
        while(!app->destroyRequested && (!s.resumed || !app->window))
            if(!pump(app,-1)) {s.quit=true;break;}
        if(!app->destroyRequested && !s.quit && s.initXR()) {
            art_start(app); s.started=true;
            while(!app->destroyRequested && !s.quit) {
                if(!pump(app,s.running?0:10) || app->destroyRequested || !s.events() || s.quit) break;
                if(s.running && !s.frame()) break;
            }
        }
        app->onAppCmd=nullptr;
        app->userData=nullptr;
    } else error("JNI attach failed");
    if(!app->destroyRequested) {
        ANativeActivity_finish(app->activity);
        while(!app->destroyRequested && pump(app,-1)) {}
    }
    if(env) vm->DetachCurrentThread();
}
