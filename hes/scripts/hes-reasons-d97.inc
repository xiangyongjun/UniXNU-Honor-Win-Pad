  {
    DiagDraw (L"D97 RESTART REASON", 2);
    UINT32 Reason = MmioRead32 (0x1468065C);
    HES_ROW (3, L"D97 IMEM %08x", Reason);
    HesPonHistory ();
    UINT32 Ver = MmioRead32 (0x0C400000);
    UINTN Id = 8192;
    if ((Ver >> 28) == 8) {
      UINT32 Count = MmioRead32 (0x0C400004) & 0x1FFF;
      for (UINT32 I = 0; I < Count; ++I) {
        if ((MmioRead32 (0x0C403000 + 4 * I) & 0x1FFF) == 0x15) {
          UINT32 Owner = MmioRead32 (0x0C42A000 + 4 * I) & 7;
          if (Id == 8192 || Owner == 0) { Id = I; }
        }
      }
    }
    UINT8 En, Kick, Lo, Hi, Type;
    HES_ROW (4, L"D97 PMIC WDT APID %u", (UINT32)Id);
    if (HesPonByte (Id, 0x46, &En) && HesPonByte (Id, 0x47, &Kick) &&
        HesPonByte (Id, 0x4A, &Lo) && HesPonByte (Id, 0x4B, &Hi) &&
        HesPonByte (Id, 0x50, &Type)) {
      HES_ROW (5, L"D97 R46 %02x R47 %02x", (UINT32)En, (UINT32)Kick);
      HES_ROW (7, L"D97 R4A %04x R50 %02x", (UINT32)(Lo | (Hi << 8)), (UINT32)Type);
    } else {
      DiagDraw (L"D97 PMIC WDT READ ERR", 5);
    }
    for (UINT32 Sec = 0; Sec < 55; ++Sec) {
      HES_ROW (6, L"D97 UEFI SEC %u    ", Sec);
      if (EFI_ERROR (gBS->Stall (1000000))) { break; }
    }
  }
