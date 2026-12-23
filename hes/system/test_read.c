#include "hes_read.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static FILE *disk[3];
static uint64_t bad=UINT64_MAX;
static unsigned calls;
static int sector(void *ctx, uint64_t n, uint8_t *b) {
    (void)ctx;
    ++calls;
    int id=0;
    uint64_t start=0;
    if(n>=124636672 && n<124637184) {id=1;start=124636672;}
    else if(n>=57510400 && n<57510400+4297728) {id=2;start=57510400;}
    else assert(n<6);
    assert(fseek(disk[id],(long)((n-start)*4096),SEEK_SET)==0);
    assert(fread(b,1,4096,disk[id])==4096);
    if(n==bad) b[0]^=1;
    return 0;
}
static int fail(void *ctx,uint64_t n,uint8_t *b){(void)ctx;(void)n;(void)b;return 1;}
int main(int argc, char **argv) {
    assert(argc==4);
    for(int i=0;i<3;i++){disk[i]=fopen(argv[1+i],"rb");assert(disk[i]);}
    uint8_t page[4096],out[1024];
    struct hes_reader r={.page=page,.sector=sector};
    assert(hes_open(&r,124637183)!=0 && !calls);
    uint64_t damaged[]={4,124636674,57510400};
    for(unsigned i=0;i<3;i++){
        bad=damaged[i];
        assert(hes_open(&r,124637184)!=0 && !r.ready);
    }
    bad=UINT64_MAX;
    assert(!hes_open(&r,124637184));
    assert(!hes_test_windows(&r));
    unsigned before=calls;
    assert(hes_read(&r,6,0,512,out));
    for(unsigned i=0;i<6;i++) {
        assert(hes_read(&r,i,UINT64_MAX,512,out));
        assert(hes_read(&r,i,r.sizes[i]-511,512,out));
        assert(hes_read(&r,i,0,0,out));
    }
    assert(calls==before);
    r.sector=fail;
    assert(hes_read(&r,0,0,512,out) && !r.ready);
    for(int i=0;i<3;i++)fclose(disk[i]);
    puts("24 window reads and rejection tests OK");
}
