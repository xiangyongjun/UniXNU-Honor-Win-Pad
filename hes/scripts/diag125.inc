      {
        EFI_MEMORY_DESCRIPTOR Target125 = {0};
        UINT32 Lookup125 = EFI_ERROR (Scan) || Bytes > Capacity ? 5 :
          HesMap115 (Map, Bytes, Step, HES_FIXED124, &Target125);
        UINT32 Type125 = 255, Flags125 = 0;
        if (Lookup125 == 8) {
          Type125 = Target125.Type < 255 ? Target125.Type : 254;
          if (Target125.Attribute & EFI_MEMORY_RUNTIME) Flags125 |= 1;
          if (Target125.PhysicalStart + (Target125.NumberOfPages << 12) <
              HES_FIXED124 + HES116_SIZE) Flags125 |= 2;
        }
        if (Result != 8) Flags125 |= 4;
        Diag125 = 0x51000000U | (Flags125 << 20) | (Lookup125 << 16) | (Type125 << 8);
      }
