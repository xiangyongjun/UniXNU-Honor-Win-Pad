    // Compare numbers only. A queue base can be an IOVA.
    UINT32 RuntimeProbe = 8;
    if (Check116 == 8 && Held116 && RawTypes == 0x8585 && RawSpan[0] &&
        gST && gST->RuntimeServices &&
        gST->RuntimeServices->Hdr.HeaderSize >= sizeof (EFI_RUNTIME_SERVICES)) {
      CONST EFI_RUNTIME_SERVICES *Rt = gST->RuntimeServices;
      CONST UINTN Entries[] = {
        (UINTN)Rt->GetTime, (UINTN)Rt->SetTime, (UINTN)Rt->GetWakeupTime,
        (UINTN)Rt->SetWakeupTime, (UINTN)Rt->SetVirtualAddressMap,
        (UINTN)Rt->ConvertPointer, (UINTN)Rt->GetVariable,
        (UINTN)Rt->GetNextVariableName, (UINTN)Rt->SetVariable,
        (UINTN)Rt->GetNextHighMonotonicCount, (UINTN)Rt->ResetSystem,
        (UINTN)Rt->UpdateCapsule, (UINTN)Rt->QueryCapsuleCapabilities,
        (UINTN)Rt->QueryVariableInfo
      };
      UINT64 Tr = ((UINT64)RawQueues[1] << 32) | RawQueues[0];
      UINT64 Tm = ((UINT64)RawQueues[3] << 32) | RawQueues[2];
      UINT64 Offset = RawSpan[0] & 0x3FFF;
      UINT64 Pages = RawSpan[0] >> 14;
      if (!(Tr & 4095) && Tr && Tm == Tr + 4096 &&
          (Tr >> 12) >= Offset && Offset + 1 < Pages &&
          RawSpan[1] == RawSpan[0] + 1) {
        UINT64 StartPage = (Tr >> 12) - Offset;
        RuntimeProbe = 0;
        for (UINTN R = 0; R < sizeof (Entries) / sizeof (Entries[0]); ++R) {
          UINT64 Page = Entries[R] >> 12;
          if (!Entries[R]) { RuntimeProbe |= 8; continue; }
          if (Page >= StartPage && Page - StartPage < Pages) { RuntimeProbe |= 1; }
          if (Page == (Tr >> 12)) { RuntimeProbe |= 2; }
          if (Page == (Tm >> 12)) { RuntimeProbe |= 4; }
        }
      }
    }
