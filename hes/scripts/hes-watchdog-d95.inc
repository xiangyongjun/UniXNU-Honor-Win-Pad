// HES stock UEFI 0x2d0c0, 0x2cf14, 0x2cfd4, 0x2d044, 0x2cf8c.
STATIC UINT32 HesCall93 (UINT32 Id, UINT32 A, UINT32 B, UINT32 *Ctl, UINT32 *Age)
{
  register UINT64 X0 __asm__("x0") = Id;
  register UINT64 X1 __asm__("x1") = A;
  register UINT64 X2 __asm__("x2") = B;
  __asm__ volatile ("smc #0" : "+r"(X0), "+r"(X1), "+r"(X2)
    :: "memory", "cc", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10",
       "x11", "x12", "x13", "x14", "x15", "x16", "x17");
  if (Ctl) { *Ctl = (UINT32)X1; }
  if (Age) { *Age = (UINT32)X2; }
  return (UINT32)X0;
}

#define READ93() HesCall93 (0x86000006, 0, 0, &Ctl, &Age)
#define PET93() HesCall93 (0x86000007, 0, 0, NULL, NULL)
#define ROW93(N, ...) do { CHAR16 Msg[60]; UnicodeSPrint (Msg, sizeof (Msg), __VA_ARGS__); DiagDraw (Msg, 5 + (N)); } while (0)
STATIC VOID HesRun93 (VOID)
{
  UINT32 Ctl, Age, Rc, Sec = 0;
  Rc = READ93 ();
  ROW93 (0, L"D95 START RC %x X1 %x X2 %u", Rc, Ctl, Age);
  if (Rc || Ctl || MmioRead32 (0x17600008) != 0 ||
      MmioRead32 (0x17600010) != 819125 || MmioRead32 (0x17600014) != 819125) {
    DiagDraw (L"D95 SKIP STATE", 1);
    return;
  }
  Rc = HesCall93 (0x86000008, 25000, 25000, NULL, NULL);
  ROW93 (1, L"D95 SET TIME RC %x", Rc);
  if (!Rc) {
    Rc = PET93 ();
    ROW93 (2, L"D95 PRE PET RC %x", Rc);
  }
  if (!Rc) {
    Rc = READ93 ();
    ROW93 (3, L"D95 PRE STATUS RC %x X1 %x X2 %u", Rc, Ctl, Age);
  }
  if (!Rc && !Ctl) {
    Rc = HesCall93 (0x86000005, 3, 0, NULL, NULL);
    ROW93 (4, L"D95 ENABLE RC %x", Rc);
  }
  if (!Rc) {
    Rc = READ93 ();
    ROW93 (5, L"D95 ON STATUS RC %x X1 %x X2 %u", Rc, Ctl, Age);
  }
  BOOLEAN Passed = FALSE;
  // X1 bit 0 is enable; bit 31 reports expiry independently.
  while (!Rc && (Ctl & 1U)) {
    UINT32 Before = Age;
    Rc = PET93 ();
    ROW93 (6, L"D95 PET RC %x    ", Rc);
    if (!Rc) { Rc = READ93 (); }
    ROW93 (15, L"D95 EXPIRED BIT %u", Ctl >> 31);
    ROW93 (8 + (Sec / 5) % 4, L"D95 %u RC %x X1 %x X2 %u > %u        ", Sec, Rc, Ctl, Before, Age);
    if (Rc || !(Ctl & 1U) || Age > 1000) { break; }
    if (Sec == 75) { Passed = TRUE; break; }
    for (UINT32 I = 0; I < 5; ++I) {
      if (EFI_ERROR (gBS->Stall (1000000))) { Rc = 1; break; }
      ++Sec;
      ROW93 (7, L"D95 UEFI SEC %u   ", Sec);
    }
    if (!Rc) { Rc = READ93 (); }
  }
  ROW93 (12, L"D95 EXIT RC %x X1 %x X2 %u", Rc, Ctl, Age);
  // Never hand off a timer armed by this probe without confirming it stopped.
  for (UINT32 Try = 0; ; ++Try) {
    Rc = HesCall93 (0x86000005, 2, 0, NULL, NULL);
    UINT32 Check = READ93 ();
    if (!Check && !(Ctl & 1)) { break; }
    PET93 ();
    ROW93 (13, L"D95 STOP RETRY %u RC %x X1 %x     ", Try, Rc, Ctl);
    gBS->Stall (1000000);
  }
  ROW93 (14, L"D95 %s SEC %u OFF X1 %x       ", Passed ? L"PASS" : L"ABORT", Sec, Ctl);
  ROW93 (13, L"D95 OFF RC %x                     ", Rc);
  gBS->Stall (20000000);
}
#undef READ93
#undef PET93
#undef ROW93
