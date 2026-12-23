  EFI_GUID *LuIds[] = {
    &gEfiUfsLU0Guid, &gEfiUfsLU1Guid, &gEfiUfsLU2Guid, &gEfiUfsLU3Guid,
    &gEfiUfsLU4Guid, &gEfiUfsLU5Guid, &gEfiUfsLU6Guid, &gEfiUfsLU7Guid
  };
  EFI_HANDLE *Paths = NULL;
  UINTN PathCount = 0;
  EFI_STATUS PathStatus = gBS->LocateHandleBuffer (
    ByProtocol, &gEfiDevicePathProtocolGuid, NULL, &PathCount, &Paths);
  if (!EFI_ERROR (PathStatus) && Paths) {
    if (PathCount) { PathProbe = 0; }
    for (UINTN P = 0; P < PathCount; ++P) {
      EFI_DEVICE_PATH_PROTOCOL *Dp = DevicePathFromHandle (Paths[P]);
      if (!Dp || !IsDevicePathValid (Dp, 4096)) { PathProbe |= 8; continue; }
      for (; !IsDevicePathEnd (Dp); Dp = NextDevicePathNode (Dp)) {
        if (DevicePathType (Dp) == MESSAGING_DEVICE_PATH &&
            DevicePathSubType (Dp) == MSG_UFS_DP) {
          PathProbe |= DevicePathNodeLength (Dp) == sizeof (UFS_DEVICE_PATH) ? 4U : 8U;
        }
        if (DevicePathType (Dp) != HARDWARE_DEVICE_PATH ||
            DevicePathSubType (Dp) != HW_VENDOR_DP) { continue; }
        if (DevicePathNodeLength (Dp) < sizeof (VENDOR_DEVICE_PATH)) {
          PathProbe |= 8;
          continue;
        }
        UINT8 *Id = (UINT8 *)Dp + sizeof (EFI_DEVICE_PATH_PROTOCOL);
        for (UINTN L = 0; L < 8; ++L) {
          if (!CompareMem (Id, LuIds[L], sizeof (EFI_GUID))) { PathProbe |= 1; }
        }
        if (!CompareMem (Id, &gEfiUfsRPMBGuid, sizeof (EFI_GUID))) { PathProbe |= 2; }
      }
    }
    FreePool (Paths);
  }
