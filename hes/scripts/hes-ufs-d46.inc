// HES live DT ufs_mem. Observe only. No queue takeover or link commands.
{
  CONST UINTN Base = 0x01D84000;
  UINT32 Ver, Cap, Hce, Hcs, Mcq;
  DEBUG ((DEBUG_ERROR, "D46 UFS before VER\n"));
  Ver = MmioRead32 (Base + 0x08);
  if ((Ver == 0) || (Ver == MAX_UINT32) || (Ver > 0x4FF)) {
    DEBUG ((DEBUG_ERROR, "D46 UFS unexpected VER %08x\n", Ver));
  } else {
    Cap = MmioRead32 (Base);
    Hce = MmioRead32 (Base + 0x34);
    Hcs = MmioRead32 (Base + 0x30);
    Mcq = (Ver >= 0x400) ? (MmioRead32 (Base + 0x300) & 1U) : 0;
    DEBUG ((DEBUG_ERROR, "D46 VER %x CAP %08x HCE %x HCS %08x MCQ %u\n",
            Ver, Cap, Hce, Hcs, Mcq));
  }
}
