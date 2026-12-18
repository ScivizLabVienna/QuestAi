#include "artist.h"
#include <math.h>

static float unit(float x){
    if (!isfinite(x) || x<0) return 0;
    return x>1 ? 1 : x;
}
static float layer(const int8_t *w,const int8_t *q,int n,float scale,float bias){
    int32_t sum=0;
    for(int k=0;k<n;k++) sum += (int32_t)w[k]*q[k];
    return tanhf(bias+sum*(scale/127.0f));
}
void infer(const Model *m,const float x[NIN],float y[NOUT]){
    int8_t q[NIN],h[NHID];
    for(int i=0;i<NIN;i++) q[i]=(int8_t)lroundf((2*unit(x[i])-1)*127);
    for(int j=0;j<NHID;j++) h[j]=(int8_t)lroundf(127*layer(m->w1[j],q,NIN,m->scale1[j],m->bias1[j]));
    for(int i=0;i<NOUT;i++) y[i]=unit(.5f+.5f*layer(m->w2[i],h,NHID,m->scale2[i],m->bias2[i]));
}
Output step_art(const Model *m,Memory *s,float x[NIN],float elapsed){
    float dt=fminf(.1f,unit(elapsed));
    for(int i=0;i<RECENT_ENERGY;i++) x[i]=unit(x[i]);
    if(x[HANDS]<.25f){
        x[HAND_SPEED]=x[PINCH]=0;
        x[OPENNESS]=x[PALM_UP]=x[REACH]=x[LIFT]=.5f;
    }
    if(x[HANDS]<.75f){x[SPAN]=0;x[TILT]=x[INWARD]=.5f;}
    // Partial skeletons may still provide finger data without a palm.
    if(x[MIC_PRESENT]<.5f) x[SOUND]=0;
    if(x[CAMERA_PRESENT]<.5f){x[LIGHT]=.5f;x[MOTION]=0;}
    float activity=fmaxf(x[HAND_SPEED],fmaxf(x[SOUND],fmaxf(x[MOTION],x[TURN])));
    activity=fmaxf(activity,x[FINGER_SPEED]);
    s->energy+=(activity-s->energy)*(1-expf(-dt/.48f));
    s->pinch+=(x[PINCH]-s->pinch)*(1-expf(-dt/1.35f));
    x[RECENT_ENERGY]=s->energy;
    x[RECENT_PINCH]=s->pinch;
    float target[NOUT]; infer(m,x,target);
    Output o={{0}};
    for(int i=0;i<NOUT;i++){
        float a=s->ready ? 1-expf(-dt/(i==TINT?.28f:.085f)) : 1;
        s->controls[i]+=a*(target[i]-s->controls[i]);
        o.v[i]=unit(s->controls[i]);
    }
    s->ready=1;
    return o;
}
