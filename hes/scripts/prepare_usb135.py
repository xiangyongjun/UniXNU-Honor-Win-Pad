from prepare_sec112 import replace_once

def install_usb135(root,board,darwin):
    sec=board/'Sec112/Sec.c'
    code=(root/'hes/scripts/usb135.inc').read_text()
    assert 'MmioWrite' not in code and 'gBS' not in code
    for path in (sec,darwin):
        anchor='#include "HesSec112.h"'
        replace_once(path,anchor,anchor+'''
STATIC EFI_GUID mUsb135Guid = {
  0xd1354a21, 0x1eeb, 0x44be, {0x97,0x33,0xb4,0x8a,0x26,0x4c,0x17,0x50}
};
''')
    replace_once(sec,'STATIC VOID\nHesSecCapture',code+'\nSTATIC VOID\nHesSecCapture')
    replace_once(sec,'  PlatformInitialize ();','''  UINT32 Usb135[2];
  Usb135[0] = HesUsb135 ();
  PlatformInitialize ();
  Usb135[1] = HesUsb135 ();''')
    anchor='  BuildGuidDataHob (&mHesSecGuid, &Samples, sizeof (Samples));'
    replace_once(sec,anchor,anchor+'\n  BuildGuidDataHob (&mUsb135Guid, Usb135, sizeof (Usb135));')
    anchor='STATIC VOID HesEarly (VOID)'
    replace_once(darwin,anchor,code+'\nSTATIC UINT32 mEntry135;\n'+anchor)
    replace_once(darwin,'  HesEarly ();','  mEntry135 = HesUsb135 ();\n  HesEarly ();')
    anchor='  DEBUG ((DEBUG_ERROR, "D110 FW S'
    replace_once(darwin,anchor,'''  {
    VOID *H = GetFirstGuidHob (&mUsb135Guid);
    UINTN Used = AsciiStrLen (Args->CommandLine);
    if (H != NULL && GET_GUID_HOB_DATA_SIZE (H) == 2 * sizeof (UINT32) &&
        AsciiStrStr (Args->CommandLine, "usb135") == NULL &&
        sizeof (Args->CommandLine) - Used >= sizeof (" usb135a=999999 usb135b=999999 usb135c=999999 usb135d=999999")) {
      CONST UINT32 *U = GET_GUID_HOB_DATA (H);
      if (U[0] <= 0x9FFFF && U[1] <= 0x9FFFF)
        AsciiSPrint (Args->CommandLine + Used, sizeof (Args->CommandLine) - Used,
                     " usb135a=%u usb135b=%u usb135c=%u usb135d=%u",
                     U[0], U[1], mEntry135, HesUsb135 ());
    }
  }
'''+anchor)
