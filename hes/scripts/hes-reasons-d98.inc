  {
    DiagDraw (L"D98 RESTART REASON", 2);
    UINT32 Reason = MmioRead32 (0x1468065C);
    HES_ROW (3, L"D98 IMEM %08x", Reason);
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
    BOOLEAN Match = FALSE;
    UINT8 En, Kick, Lo, Hi, Type;
    HES_ROW (4, L"D98 PMIC WDT APID %u", (UINT32)Id);
    if (HesPonByte (Id, 0x46, &En) && HesPonByte (Id, 0x47, &Kick) &&
        HesPonByte (Id, 0x4A, &Lo) && HesPonByte (Id, 0x4B, &Hi) &&
        HesPonByte (Id, 0x50, &Type)) {
      Match = En == 0x80 && Kick == 0 && Lo == 0x4C && Hi == 0x1D && Type == 7;
      HES_ROW (5, L"D98 R46 %02x R47 %02x", (UINT32)En, (UINT32)Kick);
      HES_ROW (7, L"D98 R4A %04x R50 %02x", (UINT32)(Lo | (Hi << 8)), (UINT32)Type);
    } else {
      DiagDraw (L"D98 PMIC WDT READ ERR", 5);
    }
    UINT32 Owner = Id < 8192 ? (MmioRead32 (0x0C42A000 + 4 * Id) & 7) : 255;
    HES_ROW (1, L"D98 OWNER %u MATCH %u", Owner, (UINT32)Match);
    for (UINT32 Sec = 0; Sec <= 75; ++Sec) {
      HES_ROW (6, L"D98 UEFI SEC %u    ", Sec);
      if (Sec == 30) {
        // One EXT_WRITEL byte, only on the D97 mapping and EE0-owned channel.
        if (Match && Ver == 0x80000001 && Id == 609 && Owner == 0 &&
            (MmioRead32 (0x0C403000 + 4 * Id) & 0x1FFF) == 0x15 &&
            (MmioRead32 (0x0C42A000 + 4 * Id) & 7) == 0 &&
            HesPonByte (Id, 0x47, &Kick) && Kick == 0) {
          UINTN Ch = 0x0C900000 + 0x200 * Id;
          UINT32 Status = 0;
          DiagDraw (L"D98 PET ONCE", 8);
          MmioWrite32 (Ch + 0x10, 0x80);
          MmioWrite32 (Ch, 0x47U << 4);
          for (UINT32 N = 0; N < 1000; ++N) {
            Status = MmioRead32 (Ch + 8);
            if ((Status & 1) || EFI_ERROR (gBS->Stall (1))) { break; }
          }
          HES_ROW (8, L"D98 PET ST %08x", Status);
        } else {
          DiagDraw (L"D98 PET SKIPPED", 8);
        }
      }
      if (EFI_ERROR (gBS->Stall (1000000))) { break; }
    }
  }
