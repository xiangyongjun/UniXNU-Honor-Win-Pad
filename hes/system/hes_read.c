#include "hes_read.h"
#include "hes_pins.h"

#define FIRST 57510400ULL
#define PAGE_BYTES 4096U
#define ROOT_BYTES 17603493888ULL
static uint32_t checksum(const uint8_t *p, unsigned n) {
    uint32_t c = ~0U;
    while(n--) {
        c ^= *p++;
        for(unsigned b=0;b<8;b++) c=(c>>1)^(0xedb88320U & (0U-(c&1)));
    }
    return ~c;
}
static uint64_t le64(const uint8_t *p) {
    uint64_t n=0;
    for(unsigned i=0;i<8;i++) n|=(uint64_t)p[i]<<(8*i);
    return n;
}
int hes_open(struct hes_reader *r, uint64_t sectors) {
    if(!r) return -1;
    r->ready=0;
    if(!r->sector || !r->page || sectors!=124637184ULL) return -1;
    for(unsigned i=0;i<sizeof(gpt)/sizeof(gpt[0]);i++) {
        if(r->sector(r->context,gpt[i][0],r->page) ||
           checksum(r->page,PAGE_BYTES)!=gpt[i][1]) return -2;
    }
    if(r->sector(r->context,FIRST,r->page)) return -3;
    /* Pin the complete verified D105 header, including six names and hashes. */
    for(unsigned i=0;i<PAGE_BYTES;i++) if(r->page[i]!=root_header[i]) return -4;
    uint64_t end=PAGE_BYTES;
    for(unsigned i=0;i<6;i++) {
        const uint8_t *entry=r->page+24+i*128;
        uint64_t pos=le64(entry+32), len=le64(entry+40);
        if(pos<end || pos>=ROOT_BYTES || !len || len>ROOT_BYTES-pos ||
           ((pos|len)&4095)) return -5;
        r->offsets[i]=pos;
        r->sizes[i]=len;
        end=pos+len;
    }
    r->ready=1;
    return 0;
}
int hes_read(struct hes_reader *r, unsigned w, uint64_t off, uint32_t n, uint8_t *out) {
    if(!r || !r->ready || w>=6 || !out || !n ||
       off>=r->sizes[w] || n>r->sizes[w]-off) return -1;
    uint64_t pos=r->offsets[w]+off;
    while(n) {
        unsigned skip=pos&4095, take=PAGE_BYTES-skip;
        if(take>n) take=n;
        if(r->sector(r->context,FIRST+pos/PAGE_BYTES,r->page)) {
            r->ready=0;
            return -2;
        }
        for(unsigned i=0;i<take;i++) out[i]=r->page[skip+i];
        pos+=take;
        out+=take;
        n-=take;
    }
    return 0;
}
int hes_test_windows(struct hes_reader *r) {
    uint8_t buf[1024];
    for(unsigned i=0;i<6;i++) {
        uint64_t offsets[]={0,3584,r->sizes[i]/2+17,r->sizes[i]-1024};
        for(unsigned j=0;j<4;j++) {
            if(hes_read(r,i,offsets[j],sizeof(buf),buf) ||
               checksum(buf,sizeof(buf))!=checks[i][j]) return -1;
        }
    }
    return 0;
}
