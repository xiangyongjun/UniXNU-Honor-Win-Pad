#ifndef HES_RANGE_MIN
#define HES_RANGE_MIN 0xB8000000ULL
#endif
// Inspect descriptor metadata only. Never treat a bus address as a pointer.
#define HES116_SIZE 0x10000ULL
STATIC UINT64
HesRange116 (CONST VOID *Data, UINTN Bytes, UINTN Step, UINT64 Window,
             UINT64 Length, UINT64 Queue, UINT64 Held)
{
  if (!Data || !Bytes || Step < sizeof (EFI_MEMORY_DESCRIPTOR) || Bytes % Step ||
      !Length || Window > MAX_UINT64 - Length || !Queue || (Queue & 1023) ||
      Queue > MAX_UINT64 - 1024) return 0;
#ifdef HES_FIXED124
  if (Held && Held != HES_FIXED124) return 0;
  UINT64 Pick = HES_FIXED124;
#else
  UINT64 Pick = Held;
#endif
  for (UINTN Pass = 0; Pass < 2; ++Pass) {
    UINTN Hits = 0;
    for (UINTN Off = 0; Off < Bytes; Off += Step) {
      EFI_MEMORY_DESCRIPTOR D;
      CopyMem (&D, (CONST UINT8 *)Data + Off, sizeof (D));
      UINT64 Start = D.PhysicalStart;
      if (!D.NumberOfPages || (Start & 4095) ||
          D.NumberOfPages > ((MAX_UINT64 - Start) >> 12)) return 0;
      UINT64 End = Start + (D.NumberOfPages << 12);
      if (!Pass) {
#ifndef HES_FIXED124
        if (Held || D.Type != EfiConventionalMemory || (D.Attribute & EFI_MEMORY_RUNTIME) ||
            Start >= 0xC0000000ULL || End <= HES_RANGE_MIN) continue;
        UINT64 Base = Start < HES_RANGE_MIN ? HES_RANGE_MIN : Start;
        Base = (Base + HES116_SIZE - 1) & ~(HES116_SIZE - 1);
        if (Base + HES116_SIZE <= End && (!Pick || Base < Pick)) Pick = Base;
#endif
      } else if (Start < Pick + HES116_SIZE && End > Pick) {
        if (Start > Pick || End < Pick + HES116_SIZE || ++Hits != 1 ||
            (D.Attribute & EFI_MEMORY_RUNTIME) ||
            D.Type != (Held ? EfiReservedMemoryType : EfiConventionalMemory)) return 0;
      }
    }
    if (!Pass) {
      if (Pick < HES_RANGE_MIN || Pick >= 0xC0000000ULL || (Pick & (HES116_SIZE - 1)) ||
          (Pick < Window + Length && Window < Pick + HES116_SIZE) ||
          (Pick < Queue + 1024 && Queue < Pick + HES116_SIZE)) return 0;
    } else if (Hits != 1) return 0;
  }
  return Pick;
}
