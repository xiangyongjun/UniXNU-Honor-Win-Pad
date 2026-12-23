"""Verify the HES touch entry in the kernel used for a release."""
from pathlib import Path
import sys,subprocess,re,plistlib
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'upstream/kits/XnuPrelink'))
from kc_image import Image
work=Path(sys.argv[1])/'d121-work'
kernel=work/'kernel.macho'
data=kernel.read_bytes()
info=Image(data)
sec=next(s for s in info.segments if s['name']=='__PRELINK_INFO')
entries=plistlib.loads(data[sec['fileoff']:sec['fileoff']+sec['filesize']].split(b'\0')[0])['_PrelinkInfoDictionary']
assert any(e.get('CFBundleIdentifier')=='com.apple.iokit.IOHIDFamily' for e in entries)
symbols=subprocess.check_output(['xcrun','nm',kernel],text=True)
def sym(name):
    return int(re.search('(?m)^([0-9a-f]+) S _'+name+'$',symbols)[1],16)
for name in ('hes_goodix_irq','native_hid_touch_allocate','hes_start_digitizer','geni_spi_transfer','armcpu_spi_share','qcom_rpmh_active_request','hes_touch_frame'):
    sym(name)
if '#define HES_TOUCH_GPI 1' in (work/'display/HesProbe.cpp').read_text():
    sym('hes_touch_attach')
    assert all(mark in data for mark in (b'MARK THP BUS %s',b'MARK THP BUS STOP',b'MARK THP SPI FAIL'))
    print('Goodix SE2 GPI route transition and transport markers linked')
    source=work/'hes/package/HesTouchBoard.cpp'
    if source.is_file() and 'markTransport("IDENT"' in source.read_text():
        assert b'IDENT\0' in data and b'HEADER\0' in data
        print('Goodix firmware layout and short header classification included')
    if source.is_file() and 'markTransport("REJECT"' in source.read_text():
        assert all(mark in data for mark in (b'MARK THP EDGE ISR',b'MARK THP EDGE LATCH',
                                            b'MARK THP LEVEL LOW',b'REJECT\0'))
        print('Goodix ISR, latch, low level and full-frame rejection markers linked')
    if source.is_file() and 'markTransport("MATRIX"' in source.read_text():
        assert b'MATRIX\0' in data and b'ROUTE\0' in data
        assert 'Reference reference[2]' in (source.parent/'HesGoodix.h').read_text()
        print('Goodix route, matrix format markers and per-kind baselines included')
for caller,callee in [('hes_note_frame','hes_first_mark'),('hes_first_mark','hes_touch_boot')]:
    start,target=sym(caller),sym(callee)
    assert any(int.from_bytes(info.read(pc,4),'little')==(0x94000000|(((target-pc)//4)&0x3ffffff)) for pc in range(start,start+100,4)),caller
hid=(work/'display/touch/NativeHidInput.cpp').read_text()
assert 'transformCoordinate(xs[i],23040),y=transformCoordinate(ys[i],36864)' in hid
assert 'entry->metaCast("IOHIDEventService")' in hid
assert all(mark in data for mark in (b'MARK THP FRAME',b'MARK THP CONTACT',b'MARK THP CALIBRATED',b'MARK THP PAIRED'))
print('Goodix boot calls, SPI, RPMh, IRQ, IOHIDFamily, coordinate ranges and calibration markers OK')
