      if (Handles[I] == Request->Volume) {
        BootFlags |= 1U;
        Node = DevicePathFromHandle (Handles[I]);
        if (Node != NULL && IsDevicePathValid (Node, 4096)) {
          BootFlags |= 2U;
          if (DevicePathType (Node) == HARDWARE_DEVICE_PATH &&
              DevicePathSubType (Node) == HW_VENDOR_DP &&
              DevicePathNodeLength (Node) == sizeof (VENDOR_DEVICE_PATH) &&
              IsDevicePathEnd (NextDevicePathNode (Node)) &&
              CompareMem ((UINT8 *)Node + sizeof (EFI_DEVICE_PATH_PROTOCOL), &RamId, sizeof (RamId)) == 0) {
            BootFlags |= 4U;
          }
        }
        if (!EFI_ERROR (gBS->HandleProtocol (Handles[I], &gEfiBlockIoProtocolGuid, (VOID **)&Io)) &&
            Io && Io->Media && Io->Media->MediaPresent && Io->Media->ReadOnly &&
            !Io->Media->LogicalPartition && Io->Media->BlockSize == 512) { BootFlags |= 8U; }
        continue;
      }
