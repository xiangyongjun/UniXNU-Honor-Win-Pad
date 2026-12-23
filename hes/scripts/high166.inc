// PlaceImage reserves an extra 16 KiB after all payloads, accounted for in
// both HeadSize and TopOfKernelData. Never use unallocated window slack.
STATIC UINT32 HesHigh166 (UINT32 Low, UINT64 Base, UINT64 Owned, UINT64 Used166)
{
  if (Low != 0x280 || mEntry135 != 0x4FFFF || !HesIdle159 ()) return 7;
  if (Used166 < SIZE_16KB || Used166 > Owned || Base >= (1ULL<<36) ||
      Owned > (1ULL<<36)-Base || ((Base | Used166) & 4095)) return 1;
  UINT64 Page = Base + Used166 - SIZE_16KB;
  if ((Page >> 32) != 8) return 2;
  CONST volatile UINT64 *P = (CONST volatile UINT64 *)(UINTN)Page;
  for (UINTN I=0; I<4096/sizeof (*P); ++I) if (P[I]) return 9;
  WriteBackDataCacheRange ((VOID *)(UINTN)Page, 4096);
  EFI_TPL Old = gBS->RaiseTPL (TPL_HIGH_LEVEL);
  UINT32 Result = HesProbe159 (Page);
  gBS->RestoreTPL (Old);
  return Result;
}
