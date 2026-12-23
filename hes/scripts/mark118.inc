  if (Check116 == 8 && Held116 != 0) {
    UINTN Used118 = AsciiStrLen (Args->CommandLine);
    if (AsciiStrStr (Args->CommandLine, "hestag118=") != NULL ||
        sizeof (Args->CommandLine) - Used118 < sizeof (" hestag118=2147483647 heshold117=2048")) {
      Status = EFI_BAD_BUFFER_SIZE;
      goto Fail;
    }
    UINT64 Ticks118;
    __asm__ volatile ("mrs %0, cntvct_el0" : "=r" (Ticks118));
    UINT32 Tag118 = ((UINT32)Ticks118 & 0x7FFFFFFFU) | 1U;
    volatile UINT32 *Words118 = (volatile UINT32 *)(UINTN)Held116;
    for (UINT32 I = 0; I < 16384; ++I) {
      Words118[I] = ((I & 1) ? Tag118 : (UINT32)Held116) ^ (0x9E3779B9U * I);
    }
    DarwinFlush (Held116, HES116_SIZE);
    AsciiSPrint (Args->CommandLine + Used118, sizeof (Args->CommandLine) - Used118,
                 " hestag118=%u", Tag118);
  }
