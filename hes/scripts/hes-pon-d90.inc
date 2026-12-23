// HES SPMI v8, bus 0, EE 0. Issue EXT_READL only on PMK8850 log observers.
// Linux spmi-pmic-arb.c, Qualcomm pmic-pon-log.c, IcelandButtonsProbe.cpp.
STATIC BOOLEAN
HesPonByte (UINTN Apid, UINT32 Offset, UINT8 *Value)
{
  if (Apid >= 8192 || Offset < 0x45 || Offset > 0xBF) {
    return FALSE;
  }
  UINTN Obs = 0x0C4C0000 + 0x20 * Apid;
  MmioWrite32 (Obs, (1U << 27) | (Offset << 4));
  for (UINTN Poll = 0; Poll < 1000; ++Poll) {
    UINT32 Status = MmioRead32 (Obs + 8);
    if ((Status & 1) != 0) {
      if ((Status & 0x7E) != 0) {
        return FALSE;
      }
      *Value = (UINT8)MmioRead32 (Obs + 0x18);
      return TRUE;
    }
    if (EFI_ERROR (gBS->Stall (1))) {
      break;
    }
  }
  return FALSE;
}

STATIC VOID
HesPonHistory (VOID)
{
  DEBUG ((DEBUG_ERROR, "D90 PON READ\n"));
  UINT32 Ver = MmioRead32 (0x0C400000);
  if ((Ver >> 28) != 8) {
    DEBUG ((DEBUG_ERROR, "D90 SPMI SKIP %08x\n", Ver));
    return;
  }
  UINT32 Count = MmioRead32 (0x0C400004) & 0x1FFF;
  UINTN Id[2] = {8192, 8192};
  for (UINT32 I = 0; I < Count; ++I) {
    UINT32 Ppid = MmioRead32 (0x0C403000 + 4 * I) & 0x1FFF;
    if (Ppid == 0x74 || Ppid == 0x75) {
      UINT32 Owner = MmioRead32 (0x0C42A000 + 4 * I) & 7;
      if (Id[Ppid - 0x74] == 8192 || Owner == 0) {
        Id[Ppid - 0x74] = I;
      }
    }
  }
  DEBUG ((DEBUG_ERROR, "D90 SPMI %x ID %u %u\n", Ver, (UINT32)Id[0], (UINT32)Id[1]));
  UINT8 Last, Ptr, Bank;
  if (!HesPonByte (Id[0], 0x45, &Last) || Last > 1 ||
      !HesPonByte (Id[0], 0x46, &Ptr) || Ptr < 0x4B || Ptr > 0xBF ||
      !HesPonByte (Id[0], 0x47, &Bank) || Bank > Last || Id[Last] >= 8192) {
    DEBUG ((DEBUG_ERROR, "D90 PON HEADER ERR\n"));
    return;
  }
  // The push pointer denotes the next byte. Entries can straddle banks.
  CONST UINT32 Size = 0xBF - 0x4B + 1;
  UINT32 Total = Size * (Last + 1);
  UINT32 Pos = Bank * Size + Ptr - 0x4B;
  UINT32 Shown = 0;
  for (UINT32 N = 1; N <= Total / 4 && Shown < 10; ++N) {
    UINT8 Entry[4];
    Pos = (Pos + Total - 4) % Total;
    for (UINT32 J = 0; J < 4; ++J) {
      UINT32 Index = (Pos + J) % Total;
      if (!HesPonByte (Id[Index / Size], 0x4B + Index % Size, &Entry[J])) {
        DEBUG ((DEBUG_ERROR, "D90 PON READ ERR %u\n", N));
        return;
      }
    }
    UINT32 Event = Entry[1];
    UINT32 Data = (Entry[2] << 8) | Entry[3];
    if (Event == 6 || Event == 7 || Event == 12 ||
        ((Event == 9 || Event == 10) && Data != 0)) {
      CONST CHAR8 *Label = "FAULT";
      if (Event == 6) {
        Label = Data == 0x83 ? "PMIC WDT" : Data == 0x84 ? "PS HOLD" :
                Data == 0x85 ? "SW RESET" : "TRIGGER";
      } else if (Event == 7) {
        Label = "TYPE";
      } else if (Event == 12) {
        Label = "FUNDAMENTAL";
      }
      DEBUG ((DEBUG_ERROR, "D90 P%02u E%02x %04x %a\n", N, Event, Data, Label));
      ++Shown;
    }
  }
  if (Shown == 0) {
    DEBUG ((DEBUG_ERROR, "D90 PON NO MATCH\n"));
  }
}
