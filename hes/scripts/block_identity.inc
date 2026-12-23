  UINT32 BootFlags = 0;
  EFI_GUID RamId = { 0xA9C6827C, 0x1BD8, 0x410C, { 0x88, 0x5A, 0xC4, 0x65, 0x00, 0xF7, 0xD8, 0x36 } };
  EFI_GUID *Kinds[] = { &gEfiUfsDeviceConfigProtocolGuid, &gEfiExtScsiPassThruProtocolGuid };
  for (UINTN K = 0; K < 2; ++K) {
    UINTN Needed = 0;
    EFI_STATUS Probe = gBS->LocateHandle (ByProtocol, Kinds[K], NULL, &Needed, NULL);
    UINT32 Result = Probe == EFI_NOT_FOUND ? 0U :
      (Probe == EFI_BUFFER_TOO_SMALL && Needed && !(Needed % sizeof (EFI_HANDLE)) ? 1U : 2U);
    BootFlags |= Result << (4 + 2*K);
  }
