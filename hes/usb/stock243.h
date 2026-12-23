#pragma once
#include "preflight172.h"
#include "photo243.h"
#include "ss243.h"

namespace hesusb {
// HES-W00 warm device handoff. Offsets in the programming lists are relative
// to USB30_PRIM (not the 4 KiB XDCI window). See D243-stock-usb.md.
struct Stock243 {
    using Page=volatile uint32_t*;
    using Input=volatile const uint32_t*;
    static constexpr unsigned linkPage=0xa60d000,refPage=0x1fd5000;
    static constexpr unsigned hsPage=0x88e3000,eudPage=0x88e2000;
    static constexpr unsigned readyPhy=0x496b,readyRepeater=11;
    static constexpr unsigned gctl=0xc110,pipe=0xc2c0,phy=0xc200,mux=0xf8808;
    static constexpr unsigned valid=0x800,super=0x400,complete=0x3ff;
    struct Change {unsigned offset,mask,bits;};
    // UsbConfigDxe 6a98..6af4. Keep the two separate ORs and both stalls.
    static constexpr Change highSpeed[]={
        {mux,256,256},{mux,1,1},{mux,8,8},{mux,512,0},{mux,256,0}
    };
    static constexpr Change superSpeed[]={{pipe,1u<<18,0},{pipe,1u<<27,1u<<27}};
    // 6af8..6b9c, then 664c..6658 on the production device path.
    static constexpr Change common[]={
        {0xf8828,2,2},{gctl,1,1},{pipe,0x400,0x400},{pipe,1u<<27,1u<<27},
        {0xd010,255,5},{0xd010,0xff0000,0x60000},
        {0xc11c,1u<<24,1u<<24},{0xc11c,1u<<31,1u<<31},{0xc11c,0xe00000,0x600000},
        {phy,256,0},{phy,256,256}
    };
    // UsbfnDwc3Dxe 38cc..39bc, 3ba4..3c10. Run only in the controller's
    // first successful reset callback, before native event or endpoint setup.
    static constexpr Change afterReset[]={
        {0xc704,0xf00000,0xf00000},{0xc704,0x1f000000,0x10000000},
        {0xc100,14,14},{0xc104,0xf00,0xe00},
        {phy,256,0},{phy,64,0},{pipe,1,0},
        {gctl,1u<<16,0},{gctl,0x3000,0x2000},{gctl,0xfff80000,0x100000},
        {0xc700,0x400000,0x400000}
    };

    Page d,q,link,ref;
    Input m31,eud;
    Ss243 lane;
    bool ss;
    void (*sync)();
    void (*waitUs)(unsigned);
    unsigned fault=0;
    enum Reason : unsigned {mapping=1,ownership,phyState,repeaterState,unexpected,
                            unstable,readback,lostIdle,finalState};
    bool reject(unsigned step,Reason reason,unsigned detail=0){
        if(!fault)fault=0xc0000000u|(step<<16)|(unsigned(reason)<<12)|(detail&4095);
        return false;
    }
    bool wrapperReady() const {
        if(!d || !q || !ref || !link || !m31 || !eud || lane.q!=q ||
           !lane.common || lane.guard())return false;
        for(unsigned i=10;i<=11;++i)if((lane.gcc[i]&0x80000001)!=1)return false;
        unsigned branch=lane.gcc[28],present=q[0x830/4];
        return branch!=~0u && (branch&0x80000001)==(ss?1:0x80000001u) &&
            present!=~0u && bool(present&(1u<<24))==ss && !(eud[0]&1);
    }
    bool powered() const {
        return wrapperReady() && d[72]==0x33313130 && d[80]==0x4020400a;
    }
    bool laneReady() const {
        // The existing 0xc16 handoff has both SS resets asserted. An already
        // running SS link must have a live PIPE, no DP owner and both starts.
        if(!powered())return false;
        unsigned combo=lane.combo(d,sync),pcs=lane.sample(d,sync);
        return combo==(ss?0x826u:0xc16u) && (pcs&~0x400u)==(ss?0x8aeu:0x871u);
    }
    bool idle(bool allowHsSuspend=false) const {
        sync();
        if(!powered())return false;
        Preflight172 p{};
        auto read=[&](unsigned off){return d[off/4];};
        p.sample(read,true);
        sync();
        if(!powered())return false;
        p.sample(read,false);
        return !p.flags && !(d[128]&(allowHsSuspend?0x80000000u:0x80000040u)) &&
            !(d[176]&0x80020000);
    }
    Page reg(unsigned offset) const {
        if(offset==0xf8808 || offset==0xf8810 || offset==0xf8828)
            return q+(offset-0xf8000)/4;
        if(offset==0xd010)return link+4;
        switch(offset){
            case 0xc100:case 0xc104:case gctl:case 0xc11c:case phy:case pipe:
            case 0xc700:case 0xc704:return d+(offset-0xc000)/4;
            default:return nullptr;
        }
    }
    bool update(unsigned step,Page p,unsigned mask,unsigned bits,unsigned expected=~0u){
        if(fault || !p || (bits&~mask))return reject(step,mapping);
        // Only the post-reset steps through the SUSPHY clear may see bit 6.
        if(!idle(step>=33 && step<=38))return reject(step,lostIdle);
        unsigned old=*p;
        if(old==~0u)return reject(step,unexpected);
        if(expected!=~0u && old!=expected)return reject(step,unstable);
        unsigned next=(old&~mask)|bits;
        sync();
        if(!powered() || (d[449]&0xc0000000) || *p!=old)return reject(step,unstable);
        *p=next;
        sync();
        if(!powered() || *p!=next)return reject(step,readback);
        return true;
    }
    bool switchUtmi(unsigned expected){
        if(!idle() || ss || !refsOn() || (expected&0x109))return reject(11,lostIdle);
        // While CLK_DIS is set, only read the always-on wrapper and clock
        // controls. A DWC3 read here could wait for the clock we just gated.
        auto p=q+0x808/4;
        unsigned step=11;
        for(auto c:highSpeed){
            sync();
            if(!wrapperReady() || !refsOn() || *p!=expected)return reject(step,unstable);
            expected=(expected&~c.mask)|c.bits;
            *p=expected;
            sync();
            if(!wrapperReady() || *p!=expected)return reject(step,readback);
            if(step==11 || step==14)waitUs(100);
            ++step;
        }
        return true;
    }
    template<unsigned N> bool apply(unsigned step,const Change (&seq)[N]){
        for(unsigned i=0;i<N;++i){
            auto c=seq[i];
            if(!update(step+i,reg(c.offset),c.mask,c.bits))return false;
        }
        return true;
    }
    bool refsOn() const {
        unsigned hs=ref[0x5c/4];
        if(hs==~0u || !(hs&1))return false;
        unsigned usb3=ref[0x4c/4];
        return usb3!=~0u && (usb3&1);
    }
    // One 12-bit sample. Bit 5 flips its expectation after the successful
    // reset because Usbfn clears ENBLSLPM. No writes on a failed reset.
    unsigned sample(bool post) const {
        unsigned last=0;
        for(unsigned pass=0;pass<2;++pass){
            sync();
            if(!powered())return 1;
            unsigned a=q[0x808/4],b=q[0x828/4],c=d[68],p=d[176],l=link[4],
                     u=d[0x11c/4],h=d[128],s=q[0x810/4],speed=d[448];
            if(a==~0u || b==~0u || c==~0u || p==~0u || l==~0u || u==~0u ||
               h==~0u || s==~0u || speed==~0u)return 2;
            unsigned v=valid|(ss?super:0u)|
                unsigned((a&(ss?0x109u:0x309u))==(ss?0u:9u))|
                (b&2)|((c&1)<<2)|
                (unsigned((p&0x8000400)==0x8000400 && (!ss || !(p&0x40000)))<<3)|
                (unsigned((l&0xff00ff)==0x60005)<<4)|
                (unsigned((h&0x80000140)==(post?0u:256u))<<5)|
                (unsigned((u&0x81e00000)==0x81600000)<<6)|
                (unsigned((s&0x10100000)==0x10100000)<<7)|
                (unsigned((speed&7)==(ss?5u:0u))<<8)|(unsigned(refsOn())<<9);
            if(pass && last!=v)return 3;
            last=v;
        }
        return last;
    }
    bool start(unsigned rep){
        if(fault || !sync || !waitUs || !d || !q || !link || !ref || !m31 || !eud)
            return reject(1,mapping);
        if(!idle() || !laneReady())return reject(2,ownership);
        if(rep!=readyRepeater)return reject(3,repeaterState,rep);
        unsigned state=Photo243::phy(m31,sync);
        if(state!=readyPhy)return reject(4,phyState,state>>2);
        const unsigned cfg=d[448],saved=q[0x808/4],session=q[0x810/4];
        if(d[68]!=0x102004 || (cfg&7)!=5 || (saved&0x109) ||
           (session&0x10100000)!=0x10000000)return reject(5,unexpected);
        // Preflight all additional windows before changing clocks or speed.
        for(auto c:common){
            auto ptr=reg(c.offset);
            unsigned old=*ptr;
            sync();
            if(old==~0u || !powered() || *ptr!=old)return reject(6,unstable,c.offset);
        }
        // UsbConfigDxe a498..a4c4 enables both USB reference clocks before
        // selecting the route. Do not touch UFS (+0x54) or pulse live clocks.
        if(!refsOn()){
            unsigned usb3=ref[0x4c/4],usb2=ref[0x5c/4];
            if(usb3==~0u || usb2==~0u)return reject(usb3==~0u?7:8,unexpected);
            if(!(usb3&1) && !update(7,ref+0x4c/4,1,1,usb3))return false;
            if(!(usb2&1) && !update(8,ref+0x5c/4,1,1,usb2))return false;
            waitUs(1500);
        }
        if(!refsOn() || !laneReady() || Photo243::phy(m31,sync)!=readyPhy)
            return reject(9,ownership);
        if(!ss && !update(10,d+448,7,0,cfg))return false;
        if(ss ? !apply(11,superSpeed) : !switchUtmi(saved))return false;
        if(!apply(16,common))return false;
        if(!laneReady() || (q[0x810/4]&0x10100000)!=0x10000000)
            return reject(27,ownership);
        if(!update(28,q+0x810/4,1u<<20,1u<<20,session))return false;
        unsigned check=sample(false);
        if(!idle() || (check&(valid|complete))!=(valid|complete))return reject(29,finalState,check);
        return true;
    }
    bool finishReset(){
        if(fault || !idle(true) || !refsOn() || !laneReady())return reject(32,ownership);
        if(!apply(33,afterReset) || !update(44,d+448,7,ss?5u:0u))return false;
        if(!idle())return reject(45,lostIdle);
        return true;
    }
};
}
