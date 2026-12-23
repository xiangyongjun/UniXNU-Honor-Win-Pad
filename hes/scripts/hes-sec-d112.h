// Shared SEC / DarwinBoot diagnostic data. The two records fit a GUID HOB
// without trailing alignment padding.
STATIC CONST EFI_GUID mHesSecGuid = {
  0xde341137, 0x0e30, 0x4f36, {0xb8,0x4e,0x58,0x97,0x15,0x93,0xdb,0x31}
};
typedef struct {
  UINT32 State, Matches, Slot, Control, Fault;
  UINT32 Watch, RawSmr, RawS2cr;
} HES_SEC_SAMPLE;
typedef struct {
  HES_SEC_SAMPLE Pre, Post;
} HES_SEC_PAIR;
