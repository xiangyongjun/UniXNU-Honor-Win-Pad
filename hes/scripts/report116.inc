      if (Result == 8) {
        UINT64 Pick = HesRange116 (Map, Bytes, Step, Address, WindowSize, Q, 0);
        Check116 = 1;
        if (Pick) {
          EFI_PHYSICAL_ADDRESS Requested = Pick;
          Check116 = 2;
          if (!EFI_ERROR (gBS->AllocatePages (AllocateAddress, EfiReservedMemoryType, 16, &Requested))) {
            Held116 = Requested;
            Queue116 = Q;
            Bytes = Capacity;
            Scan = gBS->GetMemoryMap (&Bytes, Map, &TempKey, &Step, &TempVersion);
            Check116 = 3;
            if (Requested == Pick && !EFI_ERROR (Scan) && Bytes <= Capacity &&
                HesRange116 (Map, Bytes, Step, Address, WindowSize, Q, Held116) == Pick) {
              Check116 = 8;
            } else {
              Status = gBS->FreePages (Held116, 16);
              Held116 = 0;
              if (EFI_ERROR (Status)) { goto Fail; }
            }
          }
        }
      }
