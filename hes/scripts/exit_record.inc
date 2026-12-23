    CONST UINTN ExitHci = 0x01D84000;
    CONST UINT32 ExitOffsets[12] = {0x50,0x54,0x70,0x74,0x58,0x78,0x60,0x80,0x30,0x20,0x24,0x34};
    UINT32 ExitBefore[12] = {0};
    UINT32 ExitSample[16] = {0};
    if (Check116 == 8 && Held116 != 0) {
      ExitSample[0] = 0x60000000U | ((RuntimeProbe & 15U) << 24) | ((PathProbe & 15U) << 20) | ((HostProbe & 15U) << 16);
      ExitSample[1] = (UINT32)Held116 | ((ImageProbe & 15U) << 12);
      ExitSample[2] = ((volatile UINT32 *)(UINTN)Held116)[1] ^ 0x9E3779B9U;
      for (UINT32 I = 0; I < 12; ++I) {
        ExitBefore[I] = MmioRead32 (ExitHci + ExitOffsets[I]);
        ExitSample[3+I] = ExitBefore[I];
      }
      for (UINT32 Q = 0; Q < 2; ++Q) {
        UINT32 Code = (RawTypes >> (8 * Q)) & 255;
        if (RawQueues[2*Q] != ExitSample[3+2*Q] || RawQueues[2*Q+1] != ExitSample[4+2*Q]) {
          Code = 0xFB;
        }
        // Preserve all 36 address bits. Reject out-of-range high words.
        if (ExitSample[4+2*Q] > 15) {
          ExitSample[4+2*Q] = 0;
          Code = 0xFA;
        } else if (Code < 0xFA) {
          ExitSample[4+2*Q] |= RawSpan[Q] << 4;
        }
        ExitSample[0] |= Code << (8 * Q);
      }
      ExitSample[6] = (ExitSample[6] & 15U) | (BlockProbe << 4);
    }
