STATIC UINT32 mRead169 = MAX_UINT32;
// Disabled CB3 only. Never write SCTLR, CBAR, ASID or stream routing.
// Keep the exact baseline for each field until its write has been observed.
STATIC BOOLEAN HesGuard169 (CONST UINT64 *Expected)
{
  CONST UINTN C=0x15083000;
  for (UINT32 I=0; I<2; ++I) {
    if (!HesDetached168 () || MmioRead32 (C+0x10)!=Expected[0] ||
        MmioRead32 (C+0x30)!=Expected[1] || MmioRead32 (C+0x38)!=Expected[2] ||
        MmioRead64 (C+0x20)!=Expected[3]) return FALSE;
  }
  return TRUE;
}

STATIC UINT32 HesContext168 (UINT64 Page)
{
  CONST UINTN Reg[]={0x15083010,0x15083030,0x15083038,0x15083020};
  CONST UINT64 Initial[]={0x60,0,0,0};
  // Same TCR2, TCR and MAIR0 as StrictDomain, without enabling walks.
  CONST UINT64 Target[]={0x38011,0x803518,0xF404FF44,Page};
  UINT64 Seen[]={0x60,0,0,0};
  UINT32 Done=0, Result=0x88;
  if ((Page>>32)!=8 || (Page&4095)) return 2;
  while (Done<4) {
    if (!HesGuard169 (Seen)) return Done?4:3;
    UINT32 I=Done++;
    if (I==3) MmioWrite64 (Reg[I],Target[I]);
    else MmioWrite32 (Reg[I],(UINT32)Target[I]);
    Seen[I]=I==3?MmioRead64 (Reg[I]):MmioRead32 (Reg[I]);
    if (I==0) {
      mRead169=(UINT32)Seen[I];
      // SEP, AS and PASIZE must match. Accept only the exact initial
      // non-field bits, never mask other unexpected readback changes.
      if (Seen[I]==(Target[I]|Initial[I])) continue;
    }
    if (Seen[I]!=Target[I]) { Result=0x10+I; break; }
  }
  while (Done) {
    if (!HesGuard169 (Seen)) return 4;
    UINT32 I=--Done;
    if (I==3) MmioWrite64 (Reg[I],Initial[I]);
    else MmioWrite32 (Reg[I],(UINT32)Initial[I]);
    Seen[I]=Initial[I];
    if (!HesGuard169 (Seen)) return 0x20+I;
  }
  return Result;
}
