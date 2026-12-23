// Synchronous UEFI application. No writes, controller initialization or handoff.
#include <Uefi.h>
#include <Protocol/BlockIo.h>
static EFI_GUID blockGuid = EFI_BLOCK_IO_PROTOCOL_GUID;
static UINT8 buf[4096] __attribute__((aligned(4096)));
static UINT32 crc(const UINT8 *data, UINTN size) {
    UINT32 v = ~0U;
    while (size--) {
        v ^= *data++;
        for (int bit=0;bit<8;bit++) v=(v>>1)^(0xedb88320U & (0U-(v&1)));
    }
    return ~v;
}
EFI_STATUS EFIAPI Probe(EFI_HANDLE image, EFI_SYSTEM_TABLE *st) {
    EFI_BOOT_SERVICES *bs = st->BootServices;
    EFI_HANDLE *handles = NULL;
    UINTN count = 0;
    EFI_STATUS result = EFI_NOT_FOUND;
    EFI_STATUS status = bs->LocateHandleBuffer(ByProtocol,&blockGuid,NULL,&count,&handles);
    if (EFI_ERROR(status)) return status;
    for (UINTN i=0; i<count; i++) {
        EFI_BLOCK_IO_PROTOCOL *io = NULL;
        if (EFI_ERROR(bs->HandleProtocol(handles[i],&blockGuid,(VOID**)&io)) || !io || !io->Media) continue;
        EFI_BLOCK_IO_MEDIA *m = io->Media;
        if (!m->MediaPresent || m->LogicalPartition || m->BlockSize!=4096 ||
            m->LastBlock!=124637183 || m->IoAlign>4096) continue;
        result=EFI_CRC_ERROR;
        UINTN j=0;
        for (;j<sizeof(samples)/sizeof(samples[0]);j++) {
            if (EFI_ERROR(io->ReadBlocks(io,m->MediaId,samples[j][0],sizeof(buf),buf)) ||
                crc(buf,sizeof(buf))!=samples[j][1]) break;
        }
        if (j==sizeof(samples)/sizeof(samples[0])) { result=EFI_SUCCESS; break; }
    }
    bs->FreePool(handles);
    if (st->ConOut && st->ConOut->OutputString)
        st->ConOut->OutputString(st->ConOut, result==EFI_SUCCESS ?
#ifdef HES_ROOT_PROBE
         L"HES GPT + ROOT SAMPLES MATCH\r\n" :
#else
         L"HES GPT MATCH\r\n" :
#endif
         result==EFI_NOT_FOUND ? L"HES NO DISK\r\n" : L"HES READ OR CRC ERROR\r\n");
    return result;
}
