// Check the firmware's LZMA SDK against the uncompressed FAT, one chunk at a time.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "LzmaDec.h"
static void *allocate(ISzAllocPtr p, size_t n) {return n<=65536 ? malloc(n): NULL;}
static void release(ISzAllocPtr p, void *b) {free(b);}
static ISzAlloc funcs = {allocate, release};
static unsigned char chunk[4194304],source[4194304],ref[4194304];
int main(int argc,char **argv) {
 if(argc!=3)return 1;
 FILE *packed=fopen(argv[1],"rb"), *fat=fopen(argv[2],"rb");
 if(!packed||!fat)return 2;
 for(int i=0;i<48;i++) {
  uint32_t t[2];
  if(fseek(packed,24+i*8,SEEK_SET)||fread(t,8,1,packed)!=1||t[1]<=13||t[1]>sizeof source)return 3;
  if(fseek(packed,t[0],SEEK_SET)||fread(source,t[1],1,packed)!=1||fread(ref,sizeof ref,1,fat)!=1)return 4;
  SizeT n=sizeof chunk,m=t[1]-13;
  ELzmaStatus status;
  if(LzmaDecode(chunk,&n,source+13,&m,source,5,LZMA_FINISH_END,&status,&funcs)!=SZ_OK ||
     n!=sizeof chunk || memcmp(chunk,ref,n))return 5;
 }
 puts("Mu SDK 48/48 chunks match FAT");
 return fgetc(fat)==EOF ? 0:6;
}
