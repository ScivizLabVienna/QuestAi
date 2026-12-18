#include "artist.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define artwork tide
#include "tide.h"
#undef artwork
#define artwork lattice
#include "lattice.h"
#undef artwork

static void replay(const Model *network){
    Memory mem={0},repeat={0};
    for(int k=0;k<20000;k++){
        float x[NIN]={0},copy[NIN];
        for(int i=0;i<RECENT_ENERGY;i++)x[i]=.5f+.5f*sinf(.15f*k+i);
        x[HANDS]=(k%3)*.5f;
        x[PINCH]=(k%200)>100?.82f:0;
        x[MIC_PRESENT]=(k%2);
        x[CAMERA_PRESENT]=(k%4==0);
        memcpy(copy,x,sizeof x);
        Output a=step_art(network,&mem,x,1.f/72);
        Output b=step_art(network,&repeat,copy,1.f/72);
        if(!x[MIC_PRESENT])assert(x[SOUND]==0);
        if(!x[CAMERA_PRESENT])assert(x[LIGHT]==.5f&&x[MOTION]==0);
        if(!x[HANDS])assert(!x[PINCH]&&!x[HAND_SPEED]&&x[OPENNESS]==.5f);
        if(x[HANDS]<1)assert(x[SPAN]==0&&x[TILT]==.5f&&x[INWARD]==.5f);
        for(int j=0;j<NOUT;j++){
            assert(a.v[j]==b.v[j]&&isfinite(a.v[j])&&a.v[j]>=0&&a.v[j]<=1);
        }
    }
    float x[NIN]={0};
    x[TURN]=NAN;x[HAND_SPEED]=INFINITY;x[PINCH]=1;
    Output a=step_art(network,&mem,x,NAN);
    assert(x[PINCH]==0&&x[TURN]==0&&x[HAND_SPEED]==0);
    for(int i=0;i<NOUT;i++)assert(isfinite(a.v[i]));
}
static float change(const Model* m,int input,int output){
    float x[NIN],a[NOUT],b[NOUT];
    for(int j=0;j<NIN;j++)x[j]=.5f;
    x[HANDS]=1;x[PINCH]=x[RECENT_PINCH]=0;
    x[input]=0;infer(m,x,a);
    x[input]=1;infer(m,x,b);
    return b[output]-a[output];
}
int main(void){
    replay(&tide);replay(&lattice);
    float open=change(&tide,OPENNESS,RADIUS),curl=change(&lattice,FLEX,RADIUS);
    assert(open>.20f && curl<-.25f);
    assert(change(&tide,PALM_UP,TINT)>.32f);
    assert(change(&lattice,PALM_UP,TINT)<-.25f);
    assert(change(&tide,FINGER_SPEED,DRIVE)>.10f);
    assert(change(&lattice,SPLAY,CURL)>.20f);
    assert(change(&tide,SPAN,RADIUS)>.23f);
    assert(change(&lattice,INWARD,GLOW)>.3f);
    printf("No pinch. Tide opening changes radius by %+.3f, Lattice curling by %+.3f.\n",open,curl);
    printf("PASS. %zu bytes per model. Two 20,000-frame sequences replayed twice.\n",sizeof(Model));
}
