// Eight dedicated pages. Four table pages, two data pages and two guards.
// No pointer from a descriptor is dereferenced.
STATIC BOOLEAN HesVerify167 (CONST volatile UINT64 *P, UINT64 Page)
{
  for (UINTN I=0; I<4096; ++I) {
    UINT64 Want=0;
    if (I==0) Want=(Page+4096)|3;
    if (I==514) Want=(Page+8192)|3;
    if (I==1280) Want=(Page+12288)|3;
    if (I==1536 || I==1537) Want=(Page+16384+(I-1536)*4096)|0x0060000000000F47ULL;
    if (P[I]!=Want) return FALSE;
  }
  return TRUE;
}
STATIC UINT32 HesHigh167 (UINT32 Low, UINT64 Base, UINT64 Owned, UINT64 Used167)
{
  if (Low != 0x280 || mEntry135 != 0x4FFFF || !HesIdle159 ()) return 7;
  if (Used167 < SIZE_32KB || Used167 > Owned || Base >= (1ULL<<36) ||
      Owned > (1ULL<<36)-Base || ((Base | Used167) & 4095)) return 1;
  UINT64 Page = Base + Used167 - SIZE_32KB;
  if ((Page >> 32) != 8 || ((Page+SIZE_32KB-1)>>32)!=8) return 2;
  volatile UINT64 *P = (volatile UINT64 *)(UINTN)Page;
  for (UINTN I=0; I<4096; ++I) if (P[I]) return 9;
  P[0]=(Page+0x1000)|3;
  P[512+2]=(Page+0x2000)|3;
  P[1024+256]=(Page+0x3000)|3;
  for (UINTN I=0; I<2; ++I) P[1536+I]=(Page+0x4000+4096*I)|0x0060000000000F47ULL;
  WriteBackDataCacheRange ((VOID *)(UINTN)Page, SIZE_32KB);
  if (!HesVerify167 (P,Page)) return 10;
  EFI_TPL Old = gBS->RaiseTPL (TPL_HIGH_LEVEL);
  UINT32 Result = HesProbe159 (Page);
  gBS->RestoreTPL (Old);
  if (Result!=0x88) return Result;
  if (!HesVerify167 (P,Page)) return 11;
  ZeroMem ((VOID *)(UINTN)Page, SIZE_32KB);
  WriteBackDataCacheRange ((VOID *)(UINTN)Page, SIZE_32KB);
  for (UINTN I=0; I<4096; ++I) if (P[I]) return 12;
  return 0x98;
}
