  // HES-W00, before ExitBootServices. Read only, including when EN is zero.
  // KPSS register layout from Linux drivers/watchdog/qcom-wdt.c.
  {
    EFI_WATCHDOG_TIMER_ARCH_PROTOCOL *Timer = NULL;
    UINT64 Period = 0;
    EFI_STATUS Result = gBS->LocateProtocol (
        &gEfiWatchdogTimerArchProtocolGuid, NULL, (VOID **)&Timer);
    if (!EFI_ERROR (Result)) {
      Result = Timer->GetTimerPeriod (Timer, &Period);
    }
    if (EFI_ERROR (Result)) {
      DEBUG ((DEBUG_ERROR, "D89 EFI ERR %r\n", Result));
    } else {
      DEBUG ((DEBUG_ERROR, "D89 EFI %lu ms\n", Period / 10000ULL));
    }

    CONST UINTN Base = 0x17600000;
    DEBUG ((DEBUG_ERROR, "D89 APSS READ\n"));
    UINT32 Enable = MmioRead32 (Base + 0x08);
    UINT32 Bark = MmioRead32 (Base + 0x10);
    UINT32 Bite = MmioRead32 (Base + 0x14);
    DEBUG ((DEBUG_ERROR, "D89 EN %x BARK %x BITE %x\n", Enable, Bark, Bite));

    for (UINTN Elapsed = 0; Elapsed <= 55; ++Elapsed) {
      if (Elapsed != 0 && EFI_ERROR (gBS->Stall (1000000))) {
        DEBUG ((DEBUG_ERROR, "D89 STALL FAILED\n"));
        break;
      }
      if (Elapsed % 5 != 0 && Elapsed < 35) {
        continue;
      }
      UINT32 Sts = MmioRead32 (Base + 0x0C);
      /* STATUS */
      DEBUG ((DEBUG_ERROR, "D89 %u ST %08x RC %x X1 %lx X2 %lu\n",
              (UINT32)Elapsed, Sts, (UINT32)R0, R1, R2));
    }
    DEBUG ((DEBUG_ERROR, "D89 LEAVING PROBE\n"));
  }
