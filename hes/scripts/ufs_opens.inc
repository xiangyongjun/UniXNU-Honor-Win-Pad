  // Only inspect the handle database. Never connect or open a controller.
  HostProbe = 0;
  EFI_HANDLE *Hosts = NULL;
  UINTN HostCount = 0;
  EFI_STATUS HostStatus = gBS->LocateHandleBuffer (
    ByProtocol, &gEdkiiUfsHostControllerProtocolGuid, NULL, &HostCount, &Hosts);
  if (HostStatus != EFI_NOT_FOUND) {
    if (EFI_ERROR (HostStatus) || !Hosts || !HostCount) {
      HostProbe = 8;
    } else {
      HostProbe = 1;
      for (UINTN H = 0; H < HostCount; ++H) {
        EFI_OPEN_PROTOCOL_INFORMATION_ENTRY *Entries = NULL;
        UINTN N = 0;
        EFI_STATUS Info = gBS->OpenProtocolInformation (
          Hosts[H], &gEdkiiUfsHostControllerProtocolGuid, &Entries, &N);
        if (EFI_ERROR (Info) || (N && !Entries)) {
          HostProbe |= 8;
          continue;
        }
        for (UINTN J = 0; J < N; ++J) {
          if (!Entries[J].OpenCount) { HostProbe |= 8; continue; }
          HostProbe |= 2;
          if (Entries[J].Attributes & (EFI_OPEN_PROTOCOL_BY_DRIVER |
              EFI_OPEN_PROTOCOL_BY_CHILD_CONTROLLER | EFI_OPEN_PROTOCOL_EXCLUSIVE)) {
            HostProbe |= 4;
          }
        }
        if (Entries) { FreePool (Entries); }
      }
    }
    if (!EFI_ERROR (HostStatus) && Hosts) { FreePool (Hosts); }
  }
