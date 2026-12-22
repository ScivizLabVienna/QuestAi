// QEMU virt only. Two isolated LFM3-Omni projector matrices, not whole encoders.
// Static Q8_0 weights are loaded into emulated RAM separately from this executable.
#include "material.h"
using skin::I8;
struct Block { __fp16 scale; I8 w[32]; };
static_assert(sizeof(Block)==34);
static volatile unsigned& uart(unsigned reg){
    return *reinterpret_cast<volatile unsigned*>(0x09000000ul+reg);
}
static void send(unsigned c){while(uart(0x18)&32){}uart(0)=c&255;}
static I8 x[4096];
static void project(const Block* weights, const float* bias, int width, int test){
    for(int i=0;i<width;++i){
        x[i]=test==0 ? I8(i==33?64:0) : I8((i*37+17*test)%251-125);
    }
    for(int row=0;row<2048;++row){
        float dot=0;
        for(int col=0;col<width;col+=32){
            const Block& b=*weights++;
            const int s=skin::mac16(b.w,x+col)+skin::mac16(b.w+16,x+col+16);
            dot+=float(s)*(float(b.scale)/64.f);
        }
        dot+=bias[row];
        unsigned bits;
        __builtin_memcpy(&bits,&dot,4);
        for(int i=0;i<32;i+=8)send(bits>>i);
    }
}
extern "C" void run_art(){
    const auto* vision=reinterpret_cast<const Block*>(0x41000000ul);
    const auto* audio=reinterpret_cast<const Block*>(0x41000000ul+2048*4096/32*sizeof(Block));
    const auto* bias=reinterpret_cast<const float*>(0x41000000ul+2048*(4096+2048)/32*sizeof(Block));
    for(int t=0;t<3;++t){
        project(vision,bias,4096,t);
        project(audio,bias+2048,2048,t);
    }
    asm volatile("movz x0, #8\n\tmovk x0, #0x8400, lsl #16\n\thvc #0" ::: "x0","memory");
}
