// Two 12-bit status fields. No addresses leave SEC. Zero TTBR1 is permitted.
STATIC UINT32
HesRetained183 (CONST UINT32 *Freed, UINT32 *Modes)
{
  *Modes=0x54000000U;
  if (Freed[0]!=0xFFFFFFFAU || Freed[1]!=0xFFFFFFFFU || Freed[2]!=0x1FFFFU)
    return 0x1000000U;
  UINT32 Result=0;
  for (UINT32 B=0; B<=2; B+=2) {
    CONST UINTN Base=0x15080000 + B*4096;
    UINT32 A=MmioRead32 (0x15001000+B*4), F=MmioRead32 (0x15001800+B*4);
    UINT32 Flags=0;
    if (A==0xFFFFFFFFU || F==0xFFFFFFFFU) Flags |= 0x800;
    if ((A&0x30000)!=0x10000) Flags |= 0x200;
    if (!(F&1)) Flags |= 0x400;
    if (!Flags) {
      UINT32 S=MmioRead32 (Base), T=MmioRead32 (Base+0x30);
      UINT64 T0=MmioRead64 (Base+0x20), T1=MmioRead64 (Base+0x28);
      UINT64 U0=MmioRead64 (Base+0x20), U1=MmioRead64 (Base+0x28);
      UINT32 S2=MmioRead32 (Base), T2=MmioRead32 (Base+0x30);
      // SCTLR.M and TCR.EPD0/1 per arm-smmu.h. Report no base addresses.
      UINT32 M=1U | ((S&1U)<<1) | ((!S)<<2) | ((!T)<<3) |
               (((T>>7)&1U)<<4) | (((T>>23)&1U)<<5) | ((!T1)<<6) |
               ((S==0xFFFFFFFFU || S2==0xFFFFFFFFU)<<7) |
               ((T==0xFFFFFFFFU || T2==0xFFFFFFFFU)<<8) |
               ((S!=S2)<<9) | ((T!=T2)<<10) | ((!T0)<<11);
      *Modes |= M << (B*6);
      if (!T0 || !U0) Flags |= 1;
      if (T0==~0ULL || U0==~0ULL) Flags |= 2;
      if (T1==~0ULL || U1==~0ULL) Flags |= 4;
      if (T0!=U0) Flags |= 8;
      if (T1!=U1) Flags |= 16;
      if (A!=MmioRead32 (0x15001000+B*4)) Flags |= 32;
      if (F!=MmioRead32 (0x15001800+B*4)) Flags |= 64;
      if (((T0>>48)&255)==3 || ((U0>>48)&255)==3) Flags |= 128;
      if (((T1>>48)&255)==3 || ((U1>>48)&255)==3) Flags |= 256;
    }
    Result |= Flags << (B*6);
  }
  return Result;
}
