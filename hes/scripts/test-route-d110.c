#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define UINT32 uint32_t
#define UINTN uintptr_t
#define CONST const
#define MAX_UINT32 UINT32_MAX
static unsigned regs[1024],waited,reads;
static unsigned MmioRead32(uintptr_t p){
 assert(p>=0x15000000 && p<0x15001000 && !(p&3));
 reads++;
 return regs[(p-0x15000000)/4];
}
static void delay(unsigned t){assert(t==1000000);waited++;}
static struct services{void (*Stall)(unsigned);} svc={delay},*gBS=&svc;
#define DEBUG(args) logline args
#define logline(l,...) printf(__VA_ARGS__)
static void sample(void)
#include "hes-route-d110.inc"
int main(void){
 regs[8]=0x4c017e74;regs[9]=0x60000051;regs[0]=0x002d0406;
 sample();assert(reads==122);
 regs[512]=0x80000060;sample();
 regs[627]=0x80010061;sample();
 regs[512]=0;regs[883]=0x10000;sample();
 regs[18]=1;sample();assert(waited==75);
}
