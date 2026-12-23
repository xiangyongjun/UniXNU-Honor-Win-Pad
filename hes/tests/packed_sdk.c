// Decode the HES release with the board's firmware SDK and scratch limit.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "LzmaDec.h"
static size_t used;
static void *reserve(ISzAllocPtr p, size_t n) {
    (void)p;
    assert(n<=65536-used);
    used+=n;
    return malloc(n);
}
static void discard(ISzAllocPtr p,void *data) {(void)p; free(data);}
static Byte input[5<<20], actual[4<<20], expected[4<<20];
int main(int argc,char **argv) {
    assert(argc==3);
    FILE *img=fopen(argv[1],"rb"),*fat=fopen(argv[2],"rb");
    const long start=0x102000;
    assert(img && fat && !fseek(img,start,SEEK_SET));
    assert(fread(input,1,24,img)==24 && !memcmp(input,"HESLZMA1",8));
    UInt32 directory[96];
    assert(fread(directory,sizeof(UInt32),96,img)==96);
    ISzAlloc allocator={reserve,discard};
    for(unsigned i=0;i<96;i+=2){
        UInt32 n=directory[i+1];
        assert(n>13 && n<=sizeof(input) && !fseek(img,start+directory[i],SEEK_SET));
        assert(fread(input,1,n,img)==n);
        SizeT len=sizeof(actual), encoded=n-13;
        ELzmaStatus status;
        used=0;
        assert(LzmaDecode(actual,&len,input+13,&encoded,input,5,LZMA_FINISH_END,&status,&allocator)==SZ_OK);
        assert(len==sizeof(actual) && fread(expected,1,len,fat)==len && !memcmp(actual,expected,len));
    }
    assert(fgetc(fat)==EOF && !ferror(fat));
    puts("Firmware SDK decoded all 48 chunks with 64 KiB scratch, exact 192 MiB payload match");
}
