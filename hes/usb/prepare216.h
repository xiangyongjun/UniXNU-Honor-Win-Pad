#pragma once
// HES live.dtb dwc3@a600000: GIC SPI 133, level high. ArmCpu retains
// the handler until shutdown, so it must not capture the child or its map.
extern "C" IOReturn armcpu_spi_attach(uint32_t,bool,void(*)(void*),void*,uint32_t*,uint64_t*);
extern "C" IOReturn armcpu_spi_mask(uint32_t,bool);
namespace hes216 {
constexpr unsigned irq=32+133;
static unsigned arrivals;
static void oneShot(void*){
    armcpu_spi_mask(irq,true);
    __atomic_fetch_add(&arrivals,1u,__ATOMIC_RELAXED);
}
static bool powered(volatile const uint32_t *r){
    return r && r[72]==0x33313130u && r[80]==0x4020400au &&
           (r[451]&(1u<<22)) && r[451]!=~0u && !(r[449]&0xc0000000u) && r[456]==0;
}
static unsigned prepare(volatile const uint32_t *r){
    unsigned flags=32;
    if(!powered(r))return flags;
    flags|=1;
    uint32_t config=0;
    if(armcpu_spi_attach(irq,false,oneShot,nullptr,&config,nullptr)!=kIOReturnSuccess)return flags;
    flags|=2;
    if(armcpu_spi_mask(irq,true)==kIOReturnSuccess)flags|=4;
    if((config&0xff05u)==0xa001u)flags|=8;
    if(__atomic_load_n(&arrivals,__ATOMIC_RELAXED))flags|=16;
    return flags;
}
}
