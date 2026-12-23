#include "HesSoccp.h"
#include "QcomSmem.h"
namespace {
QcomGlink channelBus;
bool ready;
volatile uint32_t *doorbell;
void notify(void *) {
    __asm__ volatile("dmb oshst" ::: "memory");
    doorbell[3]=13u<<16;
}
struct Range {uint32_t offset,size;};
bool overlap(Range a,Range b) {
    return a.offset<b.offset+b.size && b.offset<a.offset+a.size;
}
}
extern "C" bool hes_soccp_start(volatile uint8_t *memory,uint32_t bytes,
        volatile uint32_t *ipcc,uint32_t ipccSize,unsigned capDiv,unsigned tempMul) {
    if(ready || !memory || bytes!=0x200000 || !ipcc || ipccSize!=0x1000 ||
       ((uintptr_t(memory)|uintptr_t(ipcc))&3)) return false;
    QcomSmem smem={memory,bytes};
    QcomSmemPartition part{};
    if(qcom_smem_partition(&smem,QCOM_SMEM_HOST_APPS,19,&part)!=QcomSmemOk) return false;
    Range r[3]{};
    for(unsigned i=0;i<3;i++) {
        auto &v=r[i];
        if(qcom_smem_find(&smem,&part,478+i,&v.offset,&v.size)!=QcomSmemOk ||
           v.offset>=bytes || v.size>bytes-v.offset || (v.offset&3) ||
           v.size<(i?64u:16u) || v.size%8) return false;
        for(unsigned j=0;j<i;j++) if(overlap(v,r[j])) return false;
    }
    auto d=reinterpret_cast<volatile uint32_t *>(memory+r[0].offset);
    for(unsigned i=0;i<4;i++) if(d[i]>=r[1+i/2].size || (d[i]&7)) return false;
    QcomGlinkFifo tx={d+1,d,memory+r[1].offset,r[1].size};
    QcomGlinkFifo rx={d+3,d+2,memory+r[2].offset,r[2].size};
    doorbell=ipcc;
    qcom_glink_init(&channelBus,tx,rx,notify,nullptr);
    ready=hes_battery_attach(&channelBus,capDiv,tempMul);
    return ready;
}
extern "C" bool hes_soccp_poll(uint64_t now) {
    if(!ready || qcom_glink_poll(&channelBus)<0) return false;
    hes_battery_poll(now);
    return qcom_glink_poll(&channelBus)>=0;
}
