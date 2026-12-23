#pragma once
#include <stdint.h>
struct HesFinger { uint32_t id,x,y; };
namespace hes {
constexpr uint32_t width=1440, height=2304, maxX=23039, maxY=36863;
constexpr uint64_t splash=0xfc800000, end=0xff300000;
inline bool framebuffer(uint64_t base,uint64_t w,uint64_t h,uint64_t stride,
                        uint64_t length,unsigned depth,unsigned rotate) {
    return w==width && h==height && depth==32 && !rotate && base>=splash && base<end &&
           !(base&3) && !(stride&3) && stride>=4*w && stride<=(end-base)/h &&
           (!length || length>=stride*h);
}
inline bool valid(const HesFinger *f,unsigned n) {
    if(n>10 || (!f && n)) return false;
    unsigned seen=0;
    for(unsigned i=0;i<n;i++) {
        if(f[i].id>=10 || (seen & (1u<<f[i].id)) || f[i].x>maxX || f[i].y>maxY) return false;
        seen|=1u<<f[i].id;
    }
    return true;
}
inline unsigned buttons(uint8_t pon,bool gpio101High,bool power) {
    return ((power && (pon&128))?2u:0u) | (gpio101High?0u:4u) | ((pon&64)?8u:0u);
}
struct Debounce {
    unsigned pending=0,stable=0;
    uint64_t since=0;
    bool update(unsigned mask,uint64_t ms) {
        if(mask!=pending || ms<since) { pending=mask; since=ms; }
        if(ms-since<15 || pending==stable) return false;
        stable=pending;
        return true;
    }
};
}
extern "C" bool hes_touch_frame(const HesFinger *,unsigned);
extern "C" bool hes_start_input();
extern "C" bool hes_start_gop(bool bgrxConfirmed);
// Caller owns verified mappings for the entire polling session.
// ponObserver must be the EE0 observer channel for SID 0 peripheral 0x13.
// gpio101InOut is the TLMM GPIO101 IN_OUT register, not a bank base.
struct HesKeys {
    volatile uint32_t *ponObserver;
    volatile const uint32_t *gpio101InOut;
    hes::Debounce debounce;
    unsigned delivered;
    bool power;
};
extern "C" bool hes_keys_init(HesKeys *,volatile uint32_t *,volatile const uint32_t *,bool);
extern "C" bool hes_keys_poll(HesKeys *,uint64_t);
extern "C" void hes_keys_stop(HesKeys *);
class IOWorkLoop;
extern "C" bool hes_start_keys(IOWorkLoop *,volatile uint32_t *,volatile const uint32_t *,bool);
extern "C" void hes_stop_keys();
