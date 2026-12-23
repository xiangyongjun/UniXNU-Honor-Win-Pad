// Encoded as state:slot:bank, with FF for unavailable fields.
// 4 absent, 6 multiple, 7 fault, 8 exact translation, 9 bypass,
// 5 masked translation, 1 unexpected profile, 3 unstable/invalid.
STATIC UINT32
HesUsb135 (VOID)
{
  CONST UINTN Base = 0x15000000;
  if (MmioRead32 (Base + 0x20) != 0x4C017E74 ||
      MmioRead32 (Base + 0x24) != 0x60000051 ||
      MmioRead32 (Base) != 0x002D0406 || MmioRead32 (Base + 0x48))
    return 0x1FFFF;
  UINT32 Count = 0, Result = 0x4FFFF;
  for (UINT32 I = 0; I < 116; ++I) {
    UINTN M = Base + 0x800 + I * 4;
    UINT32 V = MmioRead32 (M);
    if (V == MAX_UINT32) return 0x3FFFF;
    if (!(V >> 31) || ((V ^ 0x40U) & ~(V >> 16) & 0x7FFFU)) continue;
    UINT32 R = MmioRead32 (M + 0x400);
    UINT32 Type = (R >> 16) & 3;
    if (V != MmioRead32 (M) || R != MmioRead32 (M + 0x400) ||
        Type == 3 || (!Type && (R & 255) >= 81)) return 0x3FFFF;
    UINT32 State = Type == 2 ? 7 : Type == 1 ? 9 : V == 0x80000040 ? 8 : 5;
    Result = (State << 16) | (I << 8) | (Type ? 255 : (R & 255));
    ++Count;
  }
  if (MmioRead32 (Base) != 0x002D0406 || MmioRead32 (Base + 0x48)) return 0x3FFFF;
  return Count > 1 ? 0x6FFFF : Result;
}
