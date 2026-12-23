      if (Check116 == 8 && Held116 != 0) {
        // The allocation is page aligned. Its low 12 bits carry the change mask.
        for (UINT32 I = 0; I < 12; ++I) {
          if (MmioRead32 (ExitHci + ExitOffsets[I]) != ExitBefore[I]) {
            ExitSample[1] |= 1U << I;
          }
        }
        UINT32 Hash = 2166136261U;
        for (UINT32 I = 0; I < 15; ++I) {
          Hash = (Hash ^ ExitSample[I]) * 16777619U;
        }
        ExitSample[15] = Hash;
        volatile UINT32 *Dest = (volatile UINT32 *)(UINTN)(Held116 + HES116_SIZE - 64);
        for (UINT32 I = 1; I < 16; ++I) {
          Dest[I] = ExitSample[I];
        }
        Dest[0] = ExitSample[0];
        DarwinFlush (Held116 + HES116_SIZE - 64, 64);
      }
