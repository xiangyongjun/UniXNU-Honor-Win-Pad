#pragma once
#include <stdint.h>
namespace hes {
struct Mode {
    unsigned hz,clockHz,vfront,vback,vpulse;
    const uint8_t *phy,*commands;
    unsigned phyBytes,commandBytes;
};
enum class DbvOrder { Unknown,LowFirst,HighFirst };
// All callbacks synchronous, serialized on the display workloop.
// The platform owns DSI clocks, TE sync, DSC and commit/rollback.
struct DisplayOps {
    void *ctx;
    bool (*commit)(void *,const Mode &);
    bool (*lowPower)(void *,const uint8_t *,unsigned);
    bool (*refresh)(void *,unsigned,unsigned,unsigned);
};
const Mode *mode(unsigned hz);
bool brightnessPacket(unsigned level,DbvOrder order,uint8_t (&packet)[19]);
}
extern "C" bool hes_panel_attach(const hes::DisplayOps *,unsigned,hes::DbvOrder);
extern "C" bool hes_panel_switch(unsigned);
extern "C" bool hes_panel_brightness(unsigned);
extern "C" bool hes_panel_present(unsigned,unsigned,unsigned);
