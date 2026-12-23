  // No stream is attached. Leave all other SCTLR bits unchanged.
  if (Result==0x88) {
    CONST UINTN Ctrl=0x15083000;
    if (!HesGuard169 (Seen)) return 4;
    MmioWrite32 (Ctrl,0xE1);
    UINT32 First=MmioRead32 (Ctrl);
    UINT32 Second=MmioRead32 (Ctrl);
    // Restore immediately, including when the bit failed to latch.
    MmioWrite32 (Ctrl,0xE0);
    UINT32 Off=MmioRead32 (Ctrl);
    if (Off==0xE1 && MmioRead32 (Ctrl)==0xE1) {
      // One bounded retry only for an unchanged, still-enabled control word.
      MmioWrite32 (Ctrl,0xE0);
      Off=MmioRead32 (Ctrl);
      Result=0x33;
    }
    if (Off!=0xE0 || MmioRead32 (Ctrl)!=0xE0) return 0x31;
    if (!HesGuard169 (Seen)) return 0x32;
    if (First!=0xE1 || Second!=0xE1) Result=0x30;
  }
