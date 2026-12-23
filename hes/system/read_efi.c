#include <Uefi.h>
#include <Protocol/BlockIo.h>
#include "hes_read.h"
#ifdef HES_D109
extern uint64_t hes_compare_route(struct hes_reader *);
#endif

#ifdef HES_D123
#include "window123.h"
static EFI_STATUS probe123(EFI_BOOT_SERVICES *bs,struct hes_reader *r){
    EFI_PHYSICAL_ADDRESS addr=0xb8000000ULL;
    const UINT64 tag=0x4123000000000000ULL;
#ifdef HES_ENUM127
    unsigned count=0,first=0,open=0,range=0;
    for(unsigned i=0;i<=2048;i++){
        EFI_STATUS status=EFI_NOT_FOUND;
        if(i<2048){
            addr=0xb8000000ULL+((UINT64)i<<16);
            status=bs->AllocatePages(AllocateAddress,EfiLoaderData,16,&addr);
            if(status==EFI_SUCCESS){
                if(bs->FreePages(addr,16)!=EFI_SUCCESS)return tag|3;
                if(addr!=0xb8000000ULL+((UINT64)i<<16))return tag|2;
            }else if(status!=EFI_NOT_FOUND && status!=EFI_OUT_OF_RESOURCES)return tag|4;
        }
        if(status==EFI_SUCCESS){
            if(!open)first=i;
            open=1;
        }else if(open){
            if(count==HES_ENUM127)range=(first<<12)|i;
            count++;open=0;
        }
    }
    return 0x4127000000000000ULL|((UINT64)count<<24)|range;
#else
#ifdef HES_SLOT126
    _Static_assert(HES_SLOT126>=0x522 && HES_SLOT126<2048,"D126 range");
    unsigned slot=HES_SLOT126;
    addr+=((UINT64)slot<<16);
    if(bs->AllocatePages(AllocateAddress,EfiLoaderData,16,&addr)!=EFI_SUCCESS)return tag|1;
#else
#ifndef HES_FIRST_SLOT
#define HES_FIRST_SLOT 0
#endif
    unsigned slot=HES_FIRST_SLOT;
    for(;slot<2048;slot++){
        addr=0xb8000000ULL+((UINT64)slot<<16);
        EFI_STATUS status=bs->AllocatePages(AllocateAddress,EfiLoaderData,16,&addr);
        if(status==EFI_SUCCESS)break;
        if(status!=EFI_NOT_FOUND && status!=EFI_OUT_OF_RESOURCES)return tag|4;
    }
    if(slot==2048)return tag|1;
#endif
    unsigned result=2;
    if(addr==0xb8000000ULL+((UINT64)slot<<16)){
        uint8_t *base=(uint8_t *)(UINTN)addr;
        result=window123(r,base);
        for(unsigned i=0;i<65536;i++)((volatile uint8_t *)base)[i]=0;
    }
    if(EFI_ERROR(bs->FreePages(addr,16)))return tag|3;
    return tag|((UINT64)slot<<16)|result;
#endif
}
#endif
static EFI_GUID guid = EFI_BLOCK_IO_PROTOCOL_GUID;
static UINT8 page[4096] __attribute__((aligned(4096)));
static int read_sector(void *ctx, uint64_t lba, uint8_t *buf) {
    EFI_BLOCK_IO_PROTOCOL *io=ctx;
    return EFI_ERROR(io->ReadBlocks(io,io->Media->MediaId,lba,4096,buf));
}
EFI_STATUS EFIAPI Probe(EFI_HANDLE image, EFI_SYSTEM_TABLE *st) {
    EFI_BOOT_SERVICES *bs=st->BootServices;
    EFI_HANDLE *list=NULL;
    UINTN count=0;
    EFI_STATUS rc=bs->LocateHandleBuffer(ByProtocol,&guid,NULL,&count,&list);
    if(EFI_ERROR(rc)) return rc;
    rc=EFI_NOT_FOUND;
    for(UINTN i=0;i<count;i++) {
        EFI_BLOCK_IO_PROTOCOL *io=NULL;
        if(EFI_ERROR(bs->HandleProtocol(list[i],&guid,(VOID**)&io)) || !io || !io->Media) continue;
        EFI_BLOCK_IO_MEDIA *m=io->Media;
        if(!m->MediaPresent || m->LogicalPartition || m->BlockSize!=4096 ||
           m->LastBlock!=124637183 || m->IoAlign>4096) continue;
        struct hes_reader reader;
        reader.context=io;
        reader.sector=read_sector;
        reader.page=page;
        rc=EFI_CRC_ERROR;
        if(hes_open(&reader,m->LastBlock+1)) continue;
#ifdef HES_D123
        rc=probe123(bs,&reader);
#elif defined(HES_D109)
        rc=hes_compare_route(&reader);
#else
        rc=EFI_DEVICE_ERROR;
        if(hes_test_windows(&reader)) continue;
        rc=EFI_SUCCESS;
#endif
        break;
    }
    bs->FreePool(list);
    return rc;
}
