#ifndef QUEST_ARTIST_H
#define QUEST_ARTIST_H
#define ART_MODEL_LAYOUT 2
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Each APK links one immutable network. All input/output channels are 0..1. */
enum { NIN=24, NHID=24, NOUT=7 };
enum { TRANSLATION, TURN, LOOK_UP, HAND_SPEED, SPAN, PINCH, SOUND, LIGHT,
       MOTION, HANDS, MIC_PRESENT, CAMERA_PRESENT, OPENNESS, PALM_UP, REACH,
       LIFT, TILT, INWARD, FLEX, SPLAY, CONTACT, FINGER_SPEED, RECENT_ENERGY, RECENT_PINCH };
enum { DRIVE, RADIUS, CURL, TINT, PITCH, LEVEL, GLOW };
typedef struct {
    int8_t w1[NHID][NIN], w2[NOUT][NHID];
    float scale1[NHID], bias1[NHID], scale2[NOUT], bias2[NOUT];
} Model;
typedef struct { float energy,pinch,controls[NOUT]; int ready; } Memory;
typedef struct { float v[NOUT]; } Output;
void infer(const Model *m,const float x[NIN],float y[NOUT]);
/* x[0..21] supplied by input adapters. x[22..23] are computed here. */
Output step_art(const Model *m,Memory *s,float x[NIN],float elapsed);
#ifdef __cplusplus
}
#endif
#endif
