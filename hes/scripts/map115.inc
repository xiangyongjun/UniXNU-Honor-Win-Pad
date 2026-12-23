// Compare numeric addresses only. Never dereference a controller bus address.
STATIC UINT32
HesMap115 (CONST VOID *Data, UINTN Bytes, UINTN Step, UINT64 Q,
           EFI_MEMORY_DESCRIPTOR *Found)
{
  if (!Data || !Bytes || Step < sizeof (*Found) || Bytes % Step ||
      !Q || (Q & 1023) || Q > MAX_UINT64 - 1024) return 1;
  UINT32 Hits = 0;
  for (UINTN Off = 0; Off < Bytes; Off += Step) {
    EFI_MEMORY_DESCRIPTOR D;
    CopyMem (&D, (CONST UINT8 *)Data + Off, sizeof (D));
    if (!D.NumberOfPages || (D.PhysicalStart & 4095) ||
        D.NumberOfPages > ((MAX_UINT64 - D.PhysicalStart) >> 12)) return 2;
    UINT64 End = D.PhysicalStart + (D.NumberOfPages << 12);
    if (Q >= D.PhysicalStart && Q < End) {
      if (Q + 1024 > End || ++Hits > 1) return 3;
      *Found = D;
    }
  }
  return Hits == 1 ? 8 : 4;
}
