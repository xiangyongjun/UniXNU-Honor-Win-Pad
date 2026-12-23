#pragma once
static void hesRow(volatile uint32_t *screen,unsigned y,char id,uint32_t a,uint32_t b){
    char label[]="0 00000000 00000000";
    label[0]=id;
    for(unsigned i=0;i<8;i++){
        label[9-i]="0123456789ABCDEF"[a&15];a>>=4;
        label[18-i]="0123456789ABCDEF"[b&15];b>>=4;
    }
    cardText(screen,panelW,85,y,label,16,0xffe2efff);
}
