    if (Run == 1 && !Pending && !After && Hce == 1 &&
        MmioRead32 (Base + 0x50) == Low && MmioRead32 (Base + 0x54) == High &&
        !MmioRead32 (Base + 0x58) && MmioRead32 (Base + 0x60) == 1) {
      UINT64 Q = ((UINT64)High << 32) | Low;
      UINTN Bytes = Capacity, Step = 0, TempKey = 0;
      UINT32 TempVersion = 0;
      EFI_MEMORY_DESCRIPTOR D = {0};
      EFI_STATUS Scan = gBS->GetMemoryMap (&Bytes, Map, &TempKey, &Step, &TempVersion);
      UINT32 Result = EFI_ERROR (Scan) || Bytes > Capacity ? 5 :
                      HesMap115 (Map, Bytes, Step, Q, &D);
      DEBUG ((DEBUG_ERROR, "D115 MAP S%u Q %08x%08x\n", Result, High, Low));
      if (Result == 8) {
        UINT64 End = D.PhysicalStart + (D.NumberOfPages << 12);
        DEBUG ((DEBUG_ERROR, "D115 TYPE %u XNU %u HEAP %u\n", D.Type,
                (UINT32)(Q >= Address && Q - Address < WindowSize),
                (UINT32)(Q >= 0xB8000000ULL && Q < 0xC3DD0000ULL)));
        DEBUG ((DEBUG_ERROR, "D115 LO %08x%08x HI %08x%08x\n",
                (UINT32)(D.PhysicalStart >> 32), (UINT32)D.PhysicalStart,
                (UINT32)(End >> 32), (UINT32)End));
      }
    } else {
      DEBUG ((DEBUG_ERROR, "D115 MAP S6\n"));
    }
