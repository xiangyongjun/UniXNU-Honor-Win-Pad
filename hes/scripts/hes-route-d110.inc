// HES GR0 non-extended profile. Never touch a queue or context bank.
{
  CONST UINTN S = 0x15000000;
  UINT32 Id = MmioRead32 (S + 0x20);
  UINT32 Ctrl = MmioRead32 (S);
  UINT32 Fault = MmioRead32 (S + 0x48);
  UINT32 N = 0, Slot = MAX_UINT32, Smr = 0, Route = 0, State = 1;
  if (Id == 0x4C017E74 && MmioRead32 (S + 0x24) == 0x60000051 &&
      Ctrl == 0x002D0406 && !Fault) {
    State = 4;
    for (UINT32 I = 0; I < 116; ++I) {
      UINT32 V = MmioRead32 (S + 0x800 + I * 4);
      if (V == MAX_UINT32) { State = 3; break; }
      if (!(V >> 31) || ((V ^ 0x60U) & ~(V >> 16) & 0x7FFFU)) continue;
      if (++N == 1) {
        Slot = I;
        Smr = V;
        Route = MmioRead32 (S + 0xC00 + I * 4);
        UINT32 Type = (Route >> 16) & 3;
        State = Type == 0 && (Route & 255) < 81 ? 8 : Type == 1 ? 9 : Type == 2 ? 7 : 3;
        if (State == 3) break;
      } else State = 6;
    }
    if (MmioRead32 (S) != Ctrl || MmioRead32 (S + 0x48) ||
        (N == 1 && (MmioRead32 (S + 0x800 + Slot * 4) != Smr ||
                    MmioRead32 (S + 0xC00 + Slot * 4) != Route))) State = 3;
  }
  DEBUG ((DEBUG_ERROR, "D110 FW S%u N%u SLOT %08x\n", State, N, Slot));
  DEBUG ((DEBUG_ERROR, "D110 CTRL %08x FAULT %08x\n", Ctrl, Fault));
  DEBUG ((DEBUG_ERROR, "D110 SMR %08x S2CR %08x\n", Smr, Route));
  for (UINTN I = 0; I < 15; ++I) gBS->Stall (1000000);
}
