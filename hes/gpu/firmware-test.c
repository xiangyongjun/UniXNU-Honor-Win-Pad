#include "IcelandGmu.h"
#include "IcelandHfi.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

// Simulate register storage and handshake only. Firmware is loaded and read
// back by the board's cold-start code, never executed on the host.
static uint32_t regs[IGM_GMU_SIZE/4], icache[0xffc000/4], dummy[4096], logbuf[4096], hfi[4096];
static unsigned fault, vrb, started;
static int read32(void *cookie, unsigned window, uint32_t off, uint32_t *out) {
    (void)cookie;
    assert(window<IGM_WINDOWS && !(off&3) && off<IGM_GMU_SIZE);
    *out=window==IGM_WIN_GMU ? regs[off/4] : 0;
    return 0;
}
static int write32(void *cookie, unsigned window, uint32_t off, uint32_t value) {
    (void)cookie;
    assert(window<IGM_WINDOWS && !(off&3) && off<IGM_GMU_SIZE);
    if (window!=IGM_WIN_GMU) return 0;
    regs[off/4]=value;
    if (off==IGM_GMU(0x1f9cb)) {
        assert(!started && value==0x61002000 && vrb);
    }
    if (off==IGM_GMU(IGM_CM3_SYSRESET) && !value) {
        assert(regs[IGM_GMU(0x1f9cb)/4]==vrb);
        ++started;
        regs[IGM_GMU(IGM_CM3_FW_INIT_RESULT)/4]=0x100;
        regs[IGM_GMU(IGM_GMU2HOST_INTR_INFO)/4]=fault;
    }
    if (off==IGM_GMU(IGM_HFI_CTRL_INIT)) regs[IGM_GMU(IGM_HFI_CTRL_STATUS)/4]=1;
    return 0;
}
static int init(void *cookie, volatile uint32_t *shared, uint32_t bytes, uint32_t addr) {
    (void)cookie;
    return shared!=hfi || bytes!=sizeof hfi || addr!=0x60008000;
}
static void cold(const uint8_t *data, size_t len, unsigned address, unsigned interrupt, enum igm_status want) {
    struct igm_io io={.read32=read32,.write32=write32};
    struct igm_config c={.firmware=data,.firmware_bytes=len,.icache={icache,sizeof icache,0x4000},
        .dummy={dummy,sizeof dummy,0x60000000},.log={logbuf,sizeof logbuf,0x60004000},
        .hfi={hfi,sizeof hfi,0x60008000},.hfi_init=init,.vrb_iova=address};
    struct igm_result r;
    memset(regs,0,sizeof regs);
    regs[IGM_GMU(IGM_CM3_SYSRESET)/4]=1;
    vrb=address; fault=interrupt; started=0;
    assert(igm_cold_start(&io,&c,&r)==want);
    if (want==IGM_IO) { assert(!started); return; }
    assert(started==1 && r.version==0x50030030 && r.hfi_version==0x20070001);
    if (want==IGM_FAULT) assert(r.phase==6 && regs[IGM_GMU(IGM_CM3_SYSRESET)/4]==1);
    else assert(r.phase==8);
}
int main(void) {
    FILE *f=fopen("private/gpu/fw/gen80200_gmu.bin","rb");
    assert(f && !fseek(f,0,SEEK_END));
    long len=ftell(f);
    assert(len>16 && len<1024*1024);
    rewind(f);
    unsigned char *data=malloc(len);
    assert(data && fread(data,1,len,f)==(size_t)len);
    fclose(f);
    struct igm_config c={.icache={0,0xffc000,0x4000},.dummy={0,0x4000,0x60000000}};
    struct igm_block b[IGM_MAX_BLOCKS];
    unsigned count,small;
    assert(!igm_plan(data,len,&c,b,IGM_MAX_BLOCKS,&count,&small));
    printf("HES GMU plan: %u payload blocks, %u short records\n",count,small);
    assert(igm_plan(data,len-1,&c,b,IGM_MAX_BLOCKS,&count,&small)!=0);
    cold(data,len,0,0,IGM_OK);
    cold(data,len,0x61002000,0,IGM_OK);
    cold(data,len,0x61002000,1u<<15,IGM_FAULT);
    cold(data,len,0x61002000,1u<<23,IGM_OK);
    cold(data,len,0x61002004,0,IGM_IO);
    puts("HES GMU simulated cold starts: 5 passed, core 50030030, HFI 20070001");
    free(data);
    for(unsigned i=1;i<IHF_GPU_LEVELS;i++) {
        assert(ihf_gpu_levels[i].khz>ihf_gpu_levels[i-1].khz);
        assert(ihf_gpu_levels[i].level>=ihf_gpu_levels[i-1].level);
        assert(ihf_gpu_levels[i].bw<IHF_BWS);
    }
    assert(ihf_gpu_levels[3].khz==222000 && ihf_gpu_levels[15].khz==1000000 &&
           ihf_gpu_levels[17].khz==1100000 && ihf_gpu_levels[18].khz==1200000);
}
