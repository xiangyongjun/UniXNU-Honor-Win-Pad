#pragma once
#include "HesBoard.h"
namespace hes {
// Decoded Linux MT protocol A. Never interpret a THP SPI packet as input events.
struct TouchA {
    HesFinger points[10]{},current{};
    unsigned count=0,mask=0;
    bool drop=false;
    enum Result { More,Frame,Cancelled };
    void endContact() {
        if(!mask) return;
        if(mask!=7 || count>=10) drop=true;
        else points[count++]=current;
        mask=0;
    }
    // Tracking IDs need not be dense. Reserve continuing fingers before
    // assigning newcomers so a reorder cannot steal a live HID identifier.
    uint32_t previous[10]{};
    unsigned active=0;
    bool mapContacts() {
        uint32_t raw[10]{};
        unsigned used=0;
        for(unsigned i=0;i<count;i++) {
            raw[i]=points[i].id;
            if(raw[i]>INT32_MAX || points[i].x>maxX || points[i].y>maxY) return false;
            for(unsigned j=0;j<i;j++) if(raw[j]==raw[i]) return false;
            points[i].id=10;
            for(unsigned j=0;j<10;j++) {
                if((active & (1u<<j)) && previous[j]==raw[i]) {
                    points[i].id=j;
                    used|=1u<<j;
                    break;
                }
            }
        }
        for(unsigned i=0;i<count;i++) {
            if(points[i].id!=10) continue;
            // Prefer IDs absent from both frames to leave room for tip-up.
            unsigned freeSlots=0x3ffu & ~(used|active);
            if(!freeSlots) freeSlots=0x3ffu & ~used;
            if(raw[i]<10 && (freeSlots & (1u<<raw[i]))) points[i].id=raw[i];
            else points[i].id=__builtin_ctz(freeSlots); // count <= 10
            used|=1u<<points[i].id;
        }
        for(unsigned i=0;i<count;i++) previous[points[i].id]=raw[i];
        active=used;
        return true;
    }
    Result push(unsigned type,unsigned code,int32_t value) {
        if(type==0 && code==3) {drop=true; return More;} // SYN_DROPPED
        if(type==0 && code==0) {
            endContact();
            const bool ok=!drop && mapContacts();
            if(!ok) active=count=0;
            drop=false;
            return ok ? Frame : Cancelled;
        }
        if(drop) return More;
        if(type==0 && code==2) endContact(); // SYN_MT_REPORT
        if(type==3) {
            unsigned bit=0;
            if(code==0x39) {bit=1; current.id=value;}
            if(code==0x35) {bit=2; current.x=value;}
            if(code==0x36) {bit=4; current.y=value;}
            if(mask&bit) drop=true;
            mask|=bit;
        }
        return More;
    }
    // After each SYN_REPORT the consumer takes the frame, then clears it.
    void consume() {count=0; mask=0; current={};}
};
}
extern "C" bool hes_touch_event(unsigned type,unsigned code,int32_t value);
extern "C" void hes_touch_cancel();
