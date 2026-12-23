// Inside NativeRamBlock. Compiled only for the temporary HES Data profile.
private:
  HesRamPages ramPages;
  void reportPages(bool initial = false) {
    native_ram_block_resident_bytes = sparse.resident;
    if (!ramPages.sample(sparse.resident) && !initial) return;
    char line[96];
    snprintf(line, sizeof(line), "MARK RAM4K n=%u trim=%u zero=%u upl=%u/%u vm=%u",
             unsigned(sparse.resident / 4096), ramPages.trims, ramPages.zeros,
             __atomic_load_n(&hes_upl_4k[0], __ATOMIC_RELAXED),
             __atomic_load_n(&hes_upl_4k[1], __ATOMIC_RELAXED), unsigned(hesVmMode));
    hes_record(line);
  }

public:
  IOReturn doUnmap(IOBlockStorageDeviceExtent *ranges, UInt32 count, IOStorageUnmapOptions options) override {
    if (!gate) return kIOReturnNotReady;
    if (options & kIOStorageUnmapOptionReserved) return kIOReturnUnsupported;
    if ((options & kIOStorageUnmapOptionWhole) && count != 1) return kIOReturnBadArgument;
    IOLockLock(gate);
    IOReturn result = kIOReturnSuccess;
    if (!online) result = kIOReturnNotReady;
    else if (!ramPages.enabled || direct || overlay.active) result = kIOReturnUnsupported;
    else if (!ramPages.unmap(sparse, ranges, count)) result = kIOReturnBadArgument;
    else reportPages();
    IOLockUnlock(gate);
    return result;
  }
