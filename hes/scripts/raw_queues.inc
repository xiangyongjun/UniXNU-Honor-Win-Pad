    UINT32 RawQueues[4] = {0};
    UINT32 RawSpan[2] = {0,0};
    UINT32 RawTypes = 0;
    if (Check116 == 8 && Held116 != 0) {
      CONST UINT32 RawOffsets[4] = {0x50,0x54,0x70,0x74};
      for (UINT32 I = 0; I < 4; ++I) {
        RawQueues[I] = MmioRead32 (0x01D84000 + RawOffsets[I]);
      }
      // Compare numeric addresses only. Controller addresses may be IOVAs.
      for (UINT32 Q = 0; Q < 2; ++Q) {
        UINT64 Bus = ((UINT64)RawQueues[1+2*Q] << 32) | RawQueues[2*Q];
        UINT32 Code = 0xFF;
        if (Bus != 0 && !(Bus & 1023) && !(Bus >> 36) &&
            Stride >= sizeof (EFI_MEMORY_DESCRIPTOR) && !(Stride & 7) &&
            MapSize != 0 && MapSize % Stride == 0) {
          Code = 0xFE;
          for (UINTN Pos = 0; Pos < MapSize; Pos += Stride) {
            CONST EFI_MEMORY_DESCRIPTOR *Desc = (CONST EFI_MEMORY_DESCRIPTOR *)((CONST UINT8 *)Map + Pos);
            if (Bus >= Desc->PhysicalStart && ((Bus - Desc->PhysicalStart) >> 12) < Desc->NumberOfPages) {
              if (Code != 0xFE) { Code = 0xFD; break; }
              UINT64 PageOffset = (Bus - Desc->PhysicalStart) >> 12;
              if (!(Desc->PhysicalStart & 4095) && Desc->NumberOfPages <= 0x3FFF && PageOffset < Desc->NumberOfPages) {
                RawSpan[Q] = (UINT32)((Desc->NumberOfPages << 14) | PageOffset);
              }
              Code = Desc->Type < 0x78 ? Desc->Type : 0x78;
              if (Desc->Attribute & EFI_MEMORY_RUNTIME) { Code |= 0x80; }
            }
          }
        }
        RawTypes |= Code << (8 * Q);
      }
    }
