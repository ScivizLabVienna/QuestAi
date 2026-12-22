#pragma once
// One installation per binary. No runtime, heap, BLAS, system calls or external files.
namespace skin {
using I8 = signed char;
struct Model {
    I8 first[32][16], second[8][32];
    float bias1[32], bias2[8], scale1, scale2;
};
static_assert(sizeof(Model)==936, "unexpected material layout");
inline float sat(float x) { return x<0 ? 0 : (x>1 ? 1 : x); }
inline I8 quant(float x) { return I8(sat(x)*127.f+.5f); }

// Baseline ARMv8-A NEON, not the optional dot-product ISA. The 16-bit
// products widen before accumulation. No overread or alignment assumption.
inline int mac16(const I8* w,const I8* x) {
#if defined(__aarch64__) && !defined(SKIN_SCALAR)
    int sum;
    asm("ldr q0, [%1]\n\t"
        "ldr q1, [%2]\n\t"
        "smull v2.8h, v0.8b, v1.8b\n\t"
        "smull2 v3.8h, v0.16b, v1.16b\n\t"
        "saddlp v2.4s, v2.8h\n\t"
        "sadalp v2.4s, v3.8h\n\t"
        "addv s2, v2.4s\n\t"
        "fmov %w0, s2" : "=r"(sum) : "r"(w), "r"(x) : "v0","v1","v2","v3","memory");
    return sum;
#else
    int sum=0;
    for(int i=0;i<16;++i) sum+=int(w[i])*x[i];
    return sum;
#endif
}
struct Response {
    float softness, impulse, drag, recoil, echo, tension, pitch, light;
};
inline Response infer(const Model& m, const float (&input)[16]) {
    I8 q[16], h[32];
    for(int i=0;i<16;++i) q[i]=quant(input[i]);
    for(int i=0;i<32;++i) h[i]=quant(m.bias1[i]+m.scale1*mac16(m.first[i],q));
    float y[8];
    for(int i=0;i<8;++i) {
        const auto w=m.second[i];
        y[i]=sat(m.bias2[i]+m.scale2*(mac16(w,h)+mac16(w+16,h+16)));
    }
    return {y[0],y[1],y[2],y[3],y[4],y[5],y[6],y[7]};
}
} // namespace skin
