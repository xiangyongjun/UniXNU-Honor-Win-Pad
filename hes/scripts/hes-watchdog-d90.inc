  // D90: pet only, do not arm a stopped timer or reprogram either timeout.
  {
    CONST UINTN Base = 0x17600000;
    UINT32 En = MmioRead32 (Base + 8);
    UINT32 Bark = MmioRead32 (Base + 0x10);
    UINT32 Bite = MmioRead32 (Base + 0x14);
    DEBUG ((DEBUG_ERROR, "D90 EN %x BARK %x BITE %x\n", En, Bark, Bite));
    BOOLEAN Valid = (En & ~3U) == 0 && Bark != 0 && Bite != 0 &&
                    Bark != MAX_UINT32 && Bite != MAX_UINT32;
    for (UINT32 Sec = 0; Sec <= 75; ++Sec) {
      if (Sec != 0 && EFI_ERROR (gBS->Stall (1000000))) {
        DEBUG ((DEBUG_ERROR, "D90 STALL FAILED\n"));
        break;
      }
      BOOLEAN Pet = Valid && Sec != 0 && Sec % 5 == 0;
      if (Sec % 5 != 0 && Sec != 6 && (Sec < 38 || Sec > 45)) {
        continue;
      }
      UINT32 Before = MmioRead32 (Base + 0x0C);
      if (Pet && Before != MAX_UINT32) {
        if (Sec == 5) {
          DEBUG ((DEBUG_ERROR, "D90 APSS PET\n"));
        }
        MmioWrite32 (Base + 4, 1);
        MemoryFence ();
      } else {
        Pet = FALSE;
      }
      UINT32 After = MmioRead32 (Base + 0x0C);
      /* STATUS */
      DEBUG ((DEBUG_ERROR, "D90 %u P%u %x>%x X2 %lu\n",
              Sec, (UINT32)Pet, Before, After, R2));
      if (Sec == 5 || R0 != 0 || R1 != 0) {
        DEBUG ((DEBUG_ERROR, "D90 RC %x X1 %lx\n", (UINT32)R0, R1));
      }
      // If the first write is ignored, collect evidence from earlier resets.
      if (Sec == 5 && (!Pet || After >= Before)) {
        HesPonHistory ();
      }
    }
    DEBUG ((DEBUG_ERROR, "D90 END\n"));
  }
