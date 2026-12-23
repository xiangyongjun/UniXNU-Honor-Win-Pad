// Read only the D135 USB bank, after proving the exact pre/post routing.
STATIC UINT32
HesCb136 (UINT32 Usb, UINT32 Pre, UINT32 Post)
{
  CONST UINTN G = 0x15000000, C = G + 0x83000;
  UINT32 Count = 0;
  if (Pre != 0x80303 || Usb != (Post ? 0x4FFFFU : 0x80303U)) return 0x10000;
  if (MmioRead32 (G + 0x28) != 0x5211 || MmioRead32 (G + 0x800) != 0x80000060 ||
      MmioRead32 (G + 0xC00) != 0) return 0x20000;
  for (UINT32 I = 0; I < 116; I++) {
    UINT32 V = MmioRead32 (G + 0x800 + 4 * I);
    if (!(V >> 31)) continue;
    UINT32 R = MmioRead32 (G + 0xC00 + 4 * I);
    if (V == MAX_UINT32 || R == MAX_UINT32) return 0x30000;
    if (!(R & 0x30000) && (R & 255) == 3) {
      if (I != 3 || V != 0x80000040 || R != 3) return 0x40000;
      Count++;
    }
  }
  if (Count != (Post ? 0U : 1U) || HesUsb135 () != Usb) return 0x50000;
  UINT32 Attr = MmioRead32 (G + 0x100C);
  UINT32 Mode = MmioRead32 (C);
  UINT32 Tcr = MmioRead32 (C + 0x30);
  UINT32 Fsr = MmioRead32 (C + 0x58);
  if (Attr == MAX_UINT32 || Mode == MAX_UINT32 || Tcr == MAX_UINT32 || Fsr == MAX_UINT32 ||
      Attr != MmioRead32 (G + 0x100C) || Mode != MmioRead32 (C) ||
      Tcr != MmioRead32 (C + 0x30) || Fsr != MmioRead32 (C + 0x58) ||
      HesUsb135 () != Usb) return 0x60000;
  return 0x80000 | ((Attr & 255) << 8) | (((Attr >> 16) & 3) << 4) |
         ((Fsr & ~0x600U) ? 4U : 0U) | (Tcr ? 2U : 0U) | (Mode & 1);
}
