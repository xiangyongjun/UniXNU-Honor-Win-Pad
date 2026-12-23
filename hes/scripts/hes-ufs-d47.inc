// Snapshot legacy transfer queue metadata without dereferencing its DMA address.
    if ((Ver == 0x400) && (Cap == 0xD5C7031F) && (Hce & 1U) &&
        (Hcs != MAX_UINT32) && (Hcs & 1U) && !Mcq) {
      UINT32 Run = MmioRead32 (Base + 0x60);
      UINT32 Pending = MmioRead32 (Base + 0x58);
      UINT32 Low = MmioRead32 (Base + 0x50);
      UINT32 High = MmioRead32 (Base + 0x54);
      UINT32 After = MmioRead32 (Base + 0x58);
      DEBUG ((DEBUG_ERROR, "D47 RUN %x DB %08x/%08x BA %08x:%08x\n",
              Run, Pending, After, High, Low));
    } else {
      DEBUG ((DEBUG_ERROR, "D47 queue skipped\n"));
    }
