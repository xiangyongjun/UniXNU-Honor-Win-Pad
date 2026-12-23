#pragma once
#include "QcomUcsi.h"
namespace hes {
// Use only on a port already managed by firmware. Never reset PPM or change roles.
struct Connector {
    enum Phase {Idle, Discover, StatusWrite, StatusRead, AckWrite, AckRead, Failed};
    Phase phase=Idle;
    QcomUcsi wire{};
    uint8_t packet[QCOM_UCSI_MAX_MESSAGE]{};
    uint32_t length=0, status=0;
    uint64_t due=0, deadline=0, expires=0;
    bool waiting=false;
    bool valid(uint64_t ms) const {return expires && ms<expires;}
    bool sink() const {return (status&(1u<<19)) && !(status&(1u<<20));}
    bool pd() const {return sink() && ((status>>16)&7)==3;}
    void fail() {phase=Failed; length=0; waiting=false; expires=0;}
    void tick(uint64_t ms) {
        if(phase==Failed) return;
        if(phase!=Idle && ms>=deadline) {fail(); return;}
        if(waiting || length || ms<due) return;
        if(phase==Idle) {phase=Discover; deadline=ms+1000;}
        if(phase==StatusWrite || phase==AckWrite)
            length=ucsi_write_request(&wire,packet,phase==StatusWrite?kUcsiStatus:kUcsiAckCommand);
        else length=ucsi_read_request(packet);
    }
    void sent() {waiting=true; length=0;}
    void receive(const uint8_t *d,unsigned n,uint64_t ms) {
        if(n<12 || ucsi_get32(d)!=QCOM_UCSI_OWNER) return;
        auto op=ucsi_get32(d+8);
        if(op==kUcsiOpNotify) {expires=0; due=0; return;}
        if(!waiting || ucsi_get32(d+4)!=1) return;
        if(phase==StatusWrite || phase==AckWrite) {
            if(op!=kUcsiOpWrite) return;
            if(n!=16 || ucsi_get32(d+12)) {fail(); return;}
            phase=phase==StatusWrite?StatusRead:AckRead;
            waiting=false; due=ms+20; return;
        }
        if(op!=kUcsiOpRead) return;
        if((n!=64 && n!=QCOM_UCSI_MAX_MESSAGE) || ucsi_get32(d+n-4)) {fail(); return;}
        waiting=false;
        auto cci=ucsi_get32(d+12+kUcsiOffCci);
        if(cci&kUcsiCciBusy) {due=ms+20; return;}
        if(phase==Discover) {
            if((cci&(kUcsiCciCommandComplete|kUcsiCciError)) || !ucsi_get32(d+12)) {fail();return;}
            wire.buffer_bytes=n-16; phase=StatusWrite;
        } else if(n!=wire.buffer_bytes+16) fail();
        else if(phase==StatusRead && (cci&kUcsiCciCommandComplete)) {
            if((cci&kUcsiCciError) || ((cci>>8)&255)<4) {fail();return;}
            status=ucsi_get32(d+12+kUcsiOffMessageIn);
            phase=AckWrite;
        } else if(phase==AckRead && (cci&kUcsiCciAckComplete)) {
            phase=Idle; due=ms+5000; expires=ms+11000;
        } else due=ms+20;
    }
};
}
