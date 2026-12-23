{
  VOID *Hob112 = GetFirstGuidHob (&mHesSecGuid);
  if (Hob112 == NULL || GET_GUID_HOB_DATA_SIZE (Hob112) != sizeof (HES_SEC_PAIR)) {
    DEBUG ((DEBUG_ERROR, "D112 SEC DATA MISSING\n"));
  } else {
    CONST HES_SEC_PAIR *Pair = GET_GUID_HOB_DATA (Hob112);
    for (UINTN J = 0; J < 2; ++J) {
      CONST HES_SEC_SAMPLE *R = J == 0 ? &Pair->Pre : &Pair->Post;
      DEBUG ((DEBUG_ERROR, "D112 %a S%u N%u SLOT %08x\n",
              J == 0 ? "PRE" : "POST", R->State, R->Matches, R->Slot));
      DEBUG ((DEBUG_ERROR, "D112 CTRL %08x FAULT %08x\n", R->Control, R->Fault));
      DEBUG ((DEBUG_ERROR, "D112 RAW %08x SMR %08x S2CR %08x\n",
              R->Watch, R->RawSmr, R->RawS2cr));
    }
  }
}
