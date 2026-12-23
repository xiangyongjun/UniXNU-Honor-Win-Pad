// Inventory only. Do not start controllers, issue I/O or modify media.
{
  EFI_HANDLE *Handles = NULL;
  UINTN Count = 0;
  UINT32 Other = 0, Ufs = 0, Unknown = 0;
  EFI_STATUS Scan = gBS->LocateHandleBuffer (ByProtocol, &gEfiBlockIoProtocolGuid, NULL, &Count, &Handles);
  if (!EFI_ERROR (Scan)) {
    for (UINTN I = 0; I < Count; I++) {
      EFI_BLOCK_IO_PROTOCOL *Io = NULL;
      EFI_DEVICE_PATH_PROTOCOL *Node;
      if (Handles[I] == Request->Volume) { continue; }
      if (EFI_ERROR (gBS->HandleProtocol (Handles[I], &gEfiBlockIoProtocolGuid, (VOID **)&Io)) ||
          Io == NULL || Io->Media == NULL) { Unknown++; continue; }
      if (!Io->Media->MediaPresent || Io->Media->LogicalPartition) { continue; }
      Other++;
      Node = DevicePathFromHandle (Handles[I]);
      if (Node == NULL || !IsDevicePathValid (Node, 4096)) { Unknown++; continue; }
      while (!IsDevicePathEnd (Node)) {
        if (DevicePathType (Node) == MESSAGING_DEVICE_PATH &&
            DevicePathSubType (Node) == MSG_UFS_DP &&
            DevicePathNodeLength (Node) >= sizeof (UFS_DEVICE_PATH)) {
          Ufs++;
          break;
        }
        Node = NextDevicePathNode (Node);
      }
    }
    FreePool (Handles);
  }
  DEBUG ((DEBUG_ERROR, "D45 BLK %u OTHER %u UFS %u UNK %u %r\n",
          (UINT32)Count, Other, Ufs, Unknown, Scan));
}
