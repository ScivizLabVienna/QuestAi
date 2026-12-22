// The same application runs with PL011 in QEMU and stdio as a host oracle.
#include "membrane_trace.h"
#include "chimes.h"
#include ART_MODEL
#ifdef VIRTUAL_BOARD
extern "C" void *memset(void* d,int c,__SIZE_TYPE__ n) {
    auto p=static_cast<unsigned char*>(d);
    while(n--) *p++=static_cast<unsigned char>(c);
    return d;
}
extern "C" void *memcpy(void* d,const void* s,__SIZE_TYPE__ n) {
    auto p=static_cast<unsigned char*>(d);
    auto q=static_cast<const unsigned char*>(s);
    while(n--) *p++=*q++;
    return d;
}
static volatile unsigned& uart(unsigned reg){
    return *reinterpret_cast<volatile unsigned*>(0x09000000ul+reg);
}
static void put(char c){while(uart(0x18)&32){} uart(0)=unsigned(c);}
static int get(){while(uart(0x18)&16){} return uart(0)&255;}
#else
#include <cstdio>
static void put(char c){std::putchar(c);}
static int get(){return std::getchar();}
#endif
static void text(const char* s){while(*s) put(*s++);}
static void hex(unsigned v){for(int i=28;i>=0;i-=4) put("0123456789abcdef"[(v>>i)&15]);}
using namespace skin;
static Body body;
static Chimes bank;
static unsigned digest;
static void absorb(float x){
    unsigned u;__builtin_memcpy(&u,&x,sizeof(u));digest=(digest^u)*16777619u;
}
static void frame(Frame f) {
    body.step(MATERIAL,f,1.f/90.f);
    absorb(body.center.x);absorb(body.center.y);absorb(body.center.z);absorb(body.stretch);
    absorb(body.response.pitch);absorb(body.response.light);absorb(body.ring);
    // Sample a fixed projected stencil of the deformed surface, not just model weights.
    for(int j=-4;j<=4;++j) for(int i=-4;i<=4;++i){
        float light;auto p=body.surface(unit({float(i),float(j),2}),light);
        absorb(p.x);absorb(p.y);absorb(p.z);absorb(light);
    }
    bank.prepare(18000,body.accents);
    for(int i=0;i<200;++i) absorb(body.ring*bank.mix(0.f,112+177*body.response.pitch));
}
static void result(){hex(digest);put(' ');hex(body.contacts);put('\n');}
extern "C" void run_art(){
    // Synthetic boot rehearsal, then serial live mode. Each byte '0'..'9' or
    // 'L'/'R' + 3 unsigned bytes moves a pad, in 2 mm units about its home.
    // 'a'..'j', 'l'/'r' lifts it; '.' ticks; '!' resets; 'q' stops.
    digest=2166136261u;
    for(int k=0;k<1080;++k){
        frame(rehearsal::sample(k));
        if(k%90==89)result();
    }
    text("READY\n");
    Frame f=rehearsal::blank();
    for(;;){
        int c=get();if(c<0 || c=='q')break;
        if(c=='!'){body={};bank={};f=rehearsal::blank();digest=2166136261u;continue;}
        if(c=='.'){frame(f);result();continue;}
        int set=c>='0'&&c<='9'?c-'0':(c=='L'?10:(c=='R'?11:-1));
        int lift=c>='a'&&c<='j'?c-'a':(c=='l'?10:(c=='r'?11:-1));
        if(set>=0){
            int x=get(),y=get(),z=get();if(x<0||y<0||z<0)break;
            V v={float(x-128),float(y-128),float(z-128)};
            f.pad[set]={rehearsal::rest+v*.002f,set>=10?.023f:.009f,true};
            if(set>=10)f.palmUp[set-10]=1;
        }
        if(lift>=0) f.pad[lift]={};
    }
    text("END\n");
#ifdef VIRTUAL_BOARD
    // QEMU virt's PSCI SYSTEM_OFF, not a physical headset entry point.
    asm volatile("movz x0, #8\n\tmovk x0, #0x8400, lsl #16\n\thvc #0" ::: "x0","memory");
#endif
}
#ifndef VIRTUAL_BOARD
int main(){run_art();}
#endif
