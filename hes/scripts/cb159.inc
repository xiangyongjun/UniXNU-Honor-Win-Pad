// SEC only, after the platform detach, before DXE. The scratch HOB has
// no valid descriptors. No ASID assignment, stream writes or SCTLR writes.
STATIC BOOLEAN HesIdle159 (VOID)
{
  CONST UINTN G = 0x15000000, C = 0x15083000;
  if (HesUsb135 () != 0x4FFFF || MmioRead32 (G+0x28) != 0x5211 ||
      MmioRead32 (G+0x800) != 0x80000060 || MmioRead32 (G+0xC00) != 0 ||
      MmioRead32 (G+0x80C) != 0x40 || MmioRead32 (G+0xC0C) != 0x20003) return FALSE;
  for (UINT32 I=0; I<116; I++) {
    UINT32 M = MmioRead32 (G+0x800+I*4);
    if (!(M >> 31)) continue;
    UINT32 R = MmioRead32 (G+0xC00+I*4);
    if (M == MAX_UINT32 || (R & 0x30000) == 0x30000 || (R & 0x300FF) == 3 ||
        M != MmioRead32 (G+0x800+I*4) || R != MmioRead32 (G+0xC00+I*4)) return FALSE;
  }
  return MmioRead32 (G+0x100C)==0x100FF && MmioRead32 (G+0x180C)==1 &&
    MmioRead32 (C)==0xE0 && MmioRead32 (C+0x10)==0x60 && MmioRead32 (C+0x30)==0 &&
    MmioRead32 (C+0x38)==0 && MmioRead32 (C+0x3C)==0 && MmioRead64 (C+0x28)==0 &&
    MmioRead32 (C+0x58)==0x400 && HesUsb135 ()==0x4FFFF;
}

STATIC UINT32 HesProbe159 (UINT64 Page)
{
  CONST UINTN T = 0x15083020;
  if (Page < 0x80000000ULL || (Page & 4095) || (Page >> 36)) return 2;
  if (!HesIdle159 () || MmioRead64 (T) || !HesIdle159 () || MmioRead64 (T)) return 3;
  MmioWrite64 (T,Page);
  UINT64 Read = MmioRead64 (T);
  if (!HesIdle159 () || MmioRead64 (T)!=Read) return 4;
  MmioWrite64 (T,0);
  if (MmioRead64 (T) || !HesIdle159 () || MmioRead64 (T)) return 5;
  if (Read != Page) return 6;
  return 0x80 | (UINT32)(Page >> 32);
}
