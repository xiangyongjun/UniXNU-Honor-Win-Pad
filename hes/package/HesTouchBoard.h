#pragma once
#include <stdint.h>
namespace hes {
// GPIO40..43 in HES live.dtb: qup1_se2, function 1, drive 4 mA, no pull.
// Match pinctrl-msm: claim AP ownership only when EGPIO_PRESENT is set.
constexpr unsigned spiPin(unsigned ctl){
    return (ctl&~0x3ffu)|0x44u|((ctl&(1u<<11))?(1u<<12):0u);
}
// HES stock-117 thp.ko, touch_driver_power_on_for_9966. CS stays
// under SE2 control. Keep reset asserted if either active vote fails.
template<class Reset,class Supply,class Sleep>
bool goodixPowerOn(Reset reset,Supply supply,Sleep sleep){
    if(!reset(false) || !supply(0,1800))return false;
    sleep(7);
    if(!supply(1,3200))return false;
    sleep(12);
    if(!reset(true))return false;
    sleep(200);
    return true;
}
// Auto-login must reach the desktop and complete another compositor
// submission before we load HID or touch the power rails. A splash swap
// and an idle cursor can otherwise satisfy the old timer by themselves.
struct TouchStart {
    unsigned ticks=0, baseline=0;
    bool armed=false;
    static constexpr unsigned display=(1u<<12)|(1u<<13);
    static constexpr unsigned desktop=(1u<<2)|(1u<<3);
    static bool desktopReady(unsigned events){
        return !(events&(1u<<15)) && (events&display)==display && (events&desktop);
    }
    bool ready(unsigned events,unsigned submitted,bool autoLogin,bool seenSubmit=false){
        if((events&(1u<<15)) || (events&display)!=display)return false;
        if(!autoLogin)return (events&desktop) || ticks++>=150;
        if(!(events&desktop))return false;
        // A static desktop may never submit again after this worker wakes.
        if(seenSubmit)return true;
        if(!armed){baseline=submitted;armed=true;return false;}
        return submitted!=baseline;
    }
};
constexpr unsigned qupVotes=(15u<<18)|(1u<<24);
inline unsigned sourceRate(unsigned cfg,unsigned m,unsigned n){
    unsigned sel=(cfg>>8)&7,div=cfg&31;
    uint64_t hz=sel==0?19200000:sel==1?600000000:sel==6?300000000:0;
    if(div)hz=hz*2/(div+1);
    if(cfg&0x3000){
        m&=65535;n=(~n&65535)+m;
        if(!m || !n)return 0;
        hz=hz*m/n;
    }
    return unsigned(hz);
}
struct SpiClock {
    unsigned src=0,level=0,actual=0;
    void consider(unsigned rate,unsigned i,unsigned os){
        if(!rate || i>7 || !os || os>2)return;
        unsigned div=(rate-1)/(os*10000000u)+1;
        unsigned hz=rate/(os*div);
        if(hz>actual){src=rate;level=i;actual=hz;}
    }
};
}
