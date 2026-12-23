"""Select a HES-local copy of SEC only for the D112 diagnostic build."""
import shutil


def replace_once(path, old, new):
    data = path.read_text()
    assert data.count(old) == 1, (path, old)
    path.write_text(data.replace(old, new))


def install(root, uefi, board, darwin):
    scripts = root / 'hes/scripts'
    silicon = uefi / 'Silicon'
    sec = board / 'Sec112'
    shutil.copytree(silicon / 'Silicium/SiliciumPkg/Sec', sec, dirs_exist_ok=True)
    # Keep the library overrides and original SEC GUID. Do not edit shared packages.
    parent = board / 'hes.dsc'
    for vendor, pkg in [('Qualcomm', 'KaanapaliPkg'), ('Qualcomm', 'QcomPkg'),
                        ('Silicium', 'SiliciumPkg')]:
        name = pkg + '.dsc.inc'
        local = board / ('D112' + name)
        shutil.copyfile(silicon / vendor / pkg / name, local)
        replace_once(parent, f'!include {pkg}/{name}', f'!include hesPkg/{local.name}')
        parent = local
    for path in (parent, board / 'hes.fdf'):
        replace_once(path, 'SiliciumPkg/Sec/Sec.inf', 'hesPkg/Sec112/Sec.inf')
    replace_once(sec / 'Sec.inf', '[LibraryClasses]', '[LibraryClasses]\n  IoLib')
    replace_once(darwin.with_suffix('.inf'), '[LibraryClasses]', '[LibraryClasses]\n  HobLib')
    for folder in (sec, darwin.parent):
        shutil.copyfile(scripts / 'hes-sec-d112.h', folder / 'HesSec112.h')

    # Use the same fixed GR0 profile as the two later DarwinBoot observations.
    scan, marker, _ = (scripts / 'hes-route-d110.inc').read_text().partition('  DEBUG ((')
    assert marker and 'MmioWrite' not in scan and 'gBS' not in scan
    capture = '''#include <Library/IoLib.h>
#include "HesSec112.h"

STATIC VOID
HesSecCapture (HES_SEC_SAMPLE *Out, UINT32 Watch)
''' + scan + '''
  Out->State = State;
  Out->Matches = N;
  Out->Slot = Slot;
  Out->Control = Ctrl;
  Out->Fault = Fault;
  Out->Watch = MAX_UINT32;
  Out->RawSmr = Out->RawS2cr = 0;
  if (State < 4) return;
  // Watch the same raw slot across PlatformInitialize, even if now invalid.
  if (Watch >= 116) Watch = N == 1 ? Slot : 0;
  Out->Watch = Watch;
  Out->RawSmr = MmioRead32 (S + 0x800 + 4 * Watch);
  Out->RawS2cr = MmioRead32 (S + 0xC00 + 4 * Watch);
  if (N == 1 && Watch == Slot && (Out->RawSmr != Smr || Out->RawS2cr != Route))
    Out->State = 3;
}
'''
    c = sec / 'Sec.c'
    replace_once(c, '#include "Sec.h"', '#include "Sec.h"\n' + capture)
    replace_once(c, '  PlatformInitialize ();', '''  HES_SEC_PAIR Samples;
  HesSecCapture (&Samples.Pre, MAX_UINT32);
  PlatformInitialize ();
  HesSecCapture (&Samples.Post, Samples.Pre.Watch);''')
    replace_once(c, '  // Build CPU HOB', '''  // Memory and the HOB list are ready only now.
  BuildGuidDataHob (&mHesSecGuid, &Samples, sizeof (Samples));

  // Build CPU HOB''')
    replace_once(darwin, '#include <Guid/HobList.h>',
                 '#include <Guid/HobList.h>\n#include <PiDxe.h>\n#include <Library/HobLib.h>\n#include "HesSec112.h"')
    anchor = '  DEBUG ((DEBUG_ERROR, "D111 ENTRY S'
    replace_once(darwin, anchor, (scripts / 'hes-report-d112.inc').read_text() + anchor)


def preserve_ufs(uefi, board, darwin):
    # Only change the HES instance. Keep the original MDP list and platform call.
    lib = board / 'PlatformSec113'
    shutil.copytree(uefi / 'Silicon/Qualcomm/KaanapaliPkg/Library/PlatformSecLib',
                    lib, dirs_exist_ok=True)
    replace_once(board / 'D112KaanapaliPkg.dsc.inc',
                 'KaanapaliPkg/Library/PlatformSecLib/PlatformSecLib.inf',
                 'hesPkg/PlatformSec113/PlatformSecLib.inf')
    replace_once(lib / 'PlatformSecLib.inf', '[LibraryClasses]', '[LibraryClasses]\n  IoLib')
    c = lib / 'PlatformSec.c'
    replace_once(c, '#include <Library/ArmSmmuDetachLib.h>',
                 '#include <Library/ArmSmmuDetachLib.h>\n#include <Library/IoLib.h>\n'
                 'BOOLEAN HesKeepUfs (VOID);')
    replace_once(c, '0x2C01 };', '0x2C01, 0x60 };')
    replace_once(c, 'ArmSmmuDetach (MdpStreams, ARRAY_SIZE (MdpStreams));',
                 'ArmSmmuDetach (MdpStreams, ARRAY_SIZE (MdpStreams) - (HesKeepUfs () ? 0 : 1));')
    sec = board / 'Sec112/Sec.c'
    replace_once(sec, '#ifndef MDEPKG_NDEBUG\nSTATIC\nVOID\nClearFrameBuffer', '''// Recheck the entire bank immediately before the existing detach call.
BOOLEAN HesKeepUfs (VOID);
BOOLEAN HesKeepUfs (VOID)
{
  HES_SEC_SAMPLE R;
  HesSecCapture (&R, MAX_UINT32);
  return R.State == 8 && R.Matches == 1 && R.Slot == 0 &&
         R.RawSmr == 0x80000060 && R.RawS2cr == 0;
}

#ifndef MDEPKG_NDEBUG
STATIC
VOID
ClearFrameBuffer''')
    darwin.write_text(darwin.read_text().replace('D112 ', 'D113 '))
