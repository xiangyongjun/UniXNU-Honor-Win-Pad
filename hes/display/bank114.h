#pragma once
#include "card.h"
#include "ufs107.h"
#include "smmu108.h"
#include "../system/route109.h"

// A..D keep the D108 layout. E is CBAR.TYPE and SCTLR, or FFFFFFFF and reason.
static unsigned hesBankPanel(volatile uint32_t *screen, unsigned pass, const HesRoute &s, uint64_t result){
    unsigned y=pass==1?340:1060;
    bool ok=(result>>40)==0x410c88;
    unsigned status=ok?(result==0x410c88010a9f00e0ULL?8:9):unsigned(result&255);
    hesRoutePanel(screen,pass,status,s,false);
    for(unsigned row=y;row<y+144;row++)
        for(unsigned x=0;x<panelW;x++)screen[row*panelW+x]=0xff101d32;
    char label[]="D114 P0 S0";
    label[6]+=pass;label[9]+=status;
    cardText(screen,panelW,85,y+20,label,20,status==8?0xff50efbc:0xffffbd4a);
    hesRow(screen,y+568,'E',ok?uint32_t(result>>32)&3:0xffffffffU,uint32_t(result));
    return status;
}
