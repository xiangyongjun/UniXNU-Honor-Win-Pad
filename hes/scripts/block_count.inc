  if (!EFI_ERROR (Scan) && Count < 255 && Other < 15 && Ufs < 15 && Unknown < 15) {
    BlockProbe = ((UINT32)Count << 20) | (BootFlags << 12) | (Other << 8) | (Ufs << 4) | Unknown;
  }
