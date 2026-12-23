#include "HesPanel.h"
#include "HesBoard.h"
#include "PanelData.h"
namespace hes {
const Mode *mode(unsigned hz) {
    for(const auto &m:modes) if(m.hz==hz) return &m;
    return nullptr;
}
bool brightnessPacket(unsigned level,DbvOrder order,uint8_t (&out)[19]) {
    if((order!=DbvOrder::LowFirst && order!=DbvOrder::HighFirst) ||
       level>16383 || (level && level<8)) return false;
    static_assert(sizeof(blTemplate)==sizeof(out));
    __builtin_memcpy(out,blTemplate,sizeof out);
    unsigned low=order==DbvOrder::LowFirst?17:18;
    out[low]=level&255;
    out[35-low]=level>>8;
    return true;
}
}
namespace {
hes::DisplayOps ops{};
const hes::Mode *active;
hes::DbvOrder dbv;
}
extern "C" bool hes_panel_attach(const hes::DisplayOps *bus,unsigned hz,hes::DbvOrder order) {
    auto m=hes::mode(hz);
    if(active || !bus || !bus->refresh || !m) return false;
    ops=*bus; dbv=order; active=m;
    return true;
}
extern "C" bool hes_panel_switch(unsigned hz) {
    auto next=hes::mode(hz);
    if(!active || !next || !ops.commit) return false;
    if(next==active) return true;
    if(!ops.commit(ops.ctx,*next)) return false;
    active=next;
    return true;
}
extern "C" bool hes_panel_brightness(unsigned level) {
    uint8_t packet[19];
    return active && ops.lowPower && hes::brightnessPacket(level,dbv,packet) &&
           ops.lowPower(ops.ctx,packet,sizeof packet);
}
extern "C" bool hes_panel_present(unsigned w,unsigned h,unsigned stride) {
    if(w!=hes::width || h!=hes::height || stride<4*w || (stride&3)) return false;
    // Without a DSI host, preserve the original firmware GOP path.
    return !active || ops.refresh(ops.ctx,w,h,stride);
}
