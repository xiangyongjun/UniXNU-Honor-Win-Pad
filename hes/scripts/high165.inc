// Before the final memory map. This only tests the disabled bank.
// TPL serializes local callbacks, never grants XNU a stream or ASID.
STATIC UINT32 HesHigh165 (UINT32 Low)
{
  EFI_PHYSICAL_ADDRESS Page = 0x8FFFFFFFFULL;
  UINT32 Result = 2;
  if (Low != 0x280 || mEntry135 != 0x4FFFF || !HesIdle159 ()) return 7;
  if (EFI_ERROR (gBS->AllocatePages (AllocateMaxAddress, EfiReservedMemoryType, 1, &Page))) return 1;
  if ((Page >> 32) == 8 && !(Page & 4095)) {
    ZeroMem ((VOID *)(UINTN)Page, 4096);
    WriteBackDataCacheRange ((VOID *)(UINTN)Page, 4096);
    EFI_TPL Old = gBS->RaiseTPL (TPL_HIGH_LEVEL);
    Result = HesProbe159 (Page);
    gBS->RestoreTPL (Old);
  }
  // Keep reserved if restoration or ownership was uncertain.
  if (Result != 4 && Result != 5 && EFI_ERROR (gBS->FreePages (Page, 1))) return 8;
  return Result;
}
