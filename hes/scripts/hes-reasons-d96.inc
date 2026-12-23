  {
    DiagDraw (L"D96 RESTART REASON", 2);
    UINT32 Reason = MmioRead32 (0x1468065C);
    HES_ROW (3, L"D96 IMEM %08x", Reason);
    HesPonHistory ();
    UINT32 Ver = MmioRead32 (0x0C400000);
    UINTN Id = 8192;
    if ((Ver >> 28) == 8) {
      UINT32 Count = MmioRead32 (0x0C400004) & 0x1FFF;
      for (UINT32 I = 0; I < Count; ++I) {
        if ((MmioRead32 (0x0C403000 + 4 * I) & 0x1FFF) == 0x71) {
          UINT32 Owner = MmioRead32 (0x0C42A000 + 4 * I) & 7;
          if (Id == 8192 || Owner == 0) { Id = I; }
        }
      }
    }
    UINT8 Raw;
    if (HesPonByte (Id, 0x48, &Raw)) {
      HES_ROW (4, L"D96 SDAM %02x CODE %02x", (UINT32)Raw, (UINT32)(Raw >> 1));
    } else {
      DiagDraw (L"D96 SDAM UNAVAILABLE", 4);
    }
    for (UINT32 Sec = 0; Sec < 55; ++Sec) {
      HES_ROW (6, L"D96 UEFI SEC %u    ", Sec);
      if (EFI_ERROR (gBS->Stall (1000000))) { break; }
    }
  }
