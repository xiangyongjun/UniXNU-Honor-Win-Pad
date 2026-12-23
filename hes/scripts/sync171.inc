// Detached CB3 only. No global sync, no invalidation by ASID.
STATIC UINT32 HesSync171 (VOID)
{
  CONST UINTN C=0x15083000;
  if (MmioRead32 (C+0x7F4)!=0) return 1;
  MmioWrite32 (C+0x7F0, MAX_UINT32);
  for (UINT32 Delay=1; Delay<=1024; Delay*=2) {
    for (UINT32 Spin=0; Spin<10; ++Spin) {
      UINT32 State=MmioRead32 (C+0x7F4);
      if (!State) return MmioRead32 (C+0x7F4)==0 ? 0 : 2;
      if (State!=1) return 2;
    }
    if (Delay<1024) MicroSecondDelay (Delay);
  }
  return 3;
}
