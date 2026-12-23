// Retained banks only. TTBR values never leave this function.
STATIC UINT32
HesRetained181 (CONST UINT32 *Freed)
{
  if (Freed[0]!=0xFFFFFFFAU || Freed[1]!=0xFFFFFFFFU || Freed[2]!=0x1FFFFU)
    return 1;
  UINT32 Flags=0;
  for (UINT32 B=0; B<=2; B+=2) {
    CONST UINTN Base=0x15080000 + B*4096;
    UINT32 A=MmioRead32 (0x15001000+B*4);
    UINT32 F=MmioRead32 (0x15001800+B*4);
    if (A==0xFFFFFFFFU || (A&0x30000)!=0x10000 || F==0xFFFFFFFFU || !(F&1)) {
      Flags |= 2U << B;
      continue;
    }
    UINT64 T0=MmioRead64 (Base+0x20), T1=MmioRead64 (Base+0x28);
    if (!T0 || T0==~0ULL || T1==~0ULL || T0!=MmioRead64 (Base+0x20) ||
        T1!=MmioRead64 (Base+0x28) || A!=MmioRead32 (0x15001000+B*4) ||
        F!=MmioRead32 (0x15001800+B*4)) Flags |= 0x10U << B;
    if (((T0>>48)&255)==3 || ((T1>>48)&255)==3) Flags |= 0x100U << B;
  }
  return Flags;
}
