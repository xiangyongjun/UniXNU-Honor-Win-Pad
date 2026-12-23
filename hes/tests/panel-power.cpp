#include <initializer_list>
#include "../package/HesUcsi.h"
#include "../package/HesPanel.h"
#include "../package/HesPower.h"
#include "BatteryFixture.h"
#include <cassert>
#include <cstdio>
using namespace hes;
static bool allow=false;
static unsigned commits=0;
static bool commit(void *,const Mode &m) {++commits; return allow && m.hz==120;}
static bool bl(void *,const uint8_t *p,unsigned n){return n==19 && p[16]==0x51 && p[17]==8 && p[18]==0;}
static bool refresh(void *,unsigned,unsigned,unsigned){return allow;}
static void connectorTest(unsigned buffer,unsigned status,bool isPD) {
    Connector port;
    uint8_t rep[QCOM_UCSI_MAX_MESSAGE]={};
    ucsi_put32(rep,QCOM_UCSI_OWNER);
    ucsi_put32(rep+4,1);
    auto read=[&](unsigned ms,unsigned cci){
        port.tick(ms);
        assert(port.length==12 && ucsi_get32(port.packet+8)==kUcsiOpRead);
        port.sent();
        ucsi_put32(rep+8,kUcsiOpRead); ucsi_put32(rep+12,0x200);
        ucsi_put32(rep+16,cci); ucsi_put32(rep+28,status);
        port.receive(rep,buffer+16,ms);
    };
    auto command=[&](unsigned ms,unsigned cmd){
        port.tick(ms);
        assert(port.length==buffer+16 && ucsi_get32(port.packet+8)==kUcsiOpWrite);
        assert(ucsi_get32(port.packet+20)==cmd && !ucsi_get32(port.packet+24));
        port.sent(); ucsi_put32(rep+8,kUcsiOpWrite); ucsi_put32(rep+12,0);
        port.receive(rep,16,ms);
    };
    read(1,0); command(2,kUcsiStatus); read(23,kUcsiCciBusy);
    read(45,kUcsiCciCommandComplete|(4<<8)); command(46,kUcsiAckCommand);
    read(68,kUcsiCciAckComplete);
    assert(port.valid(69) && port.pd()==isPD && !port.valid(12000));
}
int main(){
    connectorTest(48,(1<<19)|(3<<16),true);
    connectorTest(528,(1<<19)|(1<<20)|(3<<16),false);
    connectorTest(528,0,false);
    Connector stalled; stalled.tick(0); stalled.sent(); stalled.tick(1001);
    assert(stalled.phase==Connector::Failed && !stalled.length);
    for(unsigned rate: {60u,90u,120u,165u,185u,240u}) {
        auto m=mode(rate); assert(m && m->clockHz && m->phyBytes==14 && m->commandBytes);
    }
    uint8_t packet[19];
    assert(!mode(100) && !brightnessPacket(8,DbvOrder::Unknown,packet));
    assert(!brightnessPacket(7,DbvOrder::LowFirst,packet));
    assert(!brightnessPacket(16384,DbvOrder::LowFirst,packet));
    assert(brightnessPacket(16383,DbvOrder::HighFirst,packet) && packet[17]==63 && packet[18]==255);
    DisplayOps bus={nullptr,commit,bl,refresh};
    assert(hes_panel_attach(&bus,60,DbvOrder::LowFirst));
    assert(!hes_panel_switch(120) && !hes_panel_present(1440,2304,5760));
    allow=true;
    assert(hes_panel_switch(120) && commits==2 && hes_panel_brightness(8));
    assert(hes_panel_present(1440,2304,5760) && !hes_panel_present(1440,2304,5759));
    Poll poll;
    uint32_t req[6];
    static_assert(sizeof(capture)/sizeof(capture[0])==Fields);
    for(unsigned i=0;i<Fields;i++){
        assert(poll.request(req,0) && !poll.request(req,1));
        assert(req[0]==32778 && req[1]==1 && (req[2]==48 || req[2]==50) && !req[3] && !req[5]);
        uint32_t rep[6]={32778,1,req[2],req[4]+1,uint32_t(capture[i]),0};
        auto b=reinterpret_cast<uint8_t*>(rep);
        assert(!poll.receive(b,24)); rep[3]--;
        assert(!poll.receive(b,23) && poll.receive(b,24));
    }
    Power p;
    auto &s=poll.data;
    assert(decode(s,{100,10},p) && p.charging && !p.full && !p.pd && p.pct==100 && p.usbMv==4727 && p.usbMa==541 && p.tempCenti==2000 && p.cycles==0);
    for(int t: {6,7,8}) {
        s.raw[UsbAdapter]=t;
        assert(decode(s,{100,10},p) && p.pd && p.pps==(t==8));
    }
    for(int unknown:{9,255,65535}){
        s.raw[UsbAdapter]=unknown;
        assert(decode(s,{100,10},p) && p.online && !p.adapter && !p.pps && !p.pd && p.pct==100);
    }
    s.raw[UsbAdapter]=8;
    s.raw[Online]=0;
    assert(decode(s,{100,10},p) && !p.pd && !p.charging && !p.usbMv);
    s.raw[Capacity]=10001; assert(!decode(s,{100,10},p));
    poll={}; assert(poll.request(req,0)); poll.timeout(400);
    assert(!poll.pending && poll.index==1 && !decode(poll.data,{100,10},p));
    puts("HES DSI mock transfer, BATTMGR GET, CDP, PD, PPS and timeout tests passed");
}
