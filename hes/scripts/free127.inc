// Require one non-runtime conventional descriptor covering the entire slot.
STATIC UINT32 Free127(CONST VOID *Data, UINTN Bytes, UINTN Step, UINT32 Slot) {
  UINT64 Base = 0xB8000000ULL + ((UINT64)Slot << 16);
  UINT32 Hits = 0;
  if (!Data || !Bytes || Step < sizeof(EFI_MEMORY_DESCRIPTOR) || Bytes % Step || Slot >= 2048) return 0;
  for (UINTN Off=0; Off<Bytes; Off+=Step) {
    EFI_MEMORY_DESCRIPTOR D;
    CopyMem(&D,(CONST UINT8 *)Data+Off,sizeof(D));
    UINT64 Start=D.PhysicalStart;
    if ((Start & 4095) || !D.NumberOfPages || D.NumberOfPages > ((MAX_UINT64-Start)>>12)) return 0;
    UINT64 End=Start+(D.NumberOfPages<<12);
    if (Start >= Base+65536 || End <= Base) continue;
    if (++Hits != 1 || Start>Base || End<Base+65536 || D.Type!=EfiConventionalMemory ||
        (D.Attribute & EFI_MEMORY_RUNTIME)) return 0;
  }
  return Hits==1;
}
