"""Run the production EP0 loop against a fake IOKit interface without a USB device."""
from pathlib import Path
import subprocess,tempfile
src=Path(__file__).with_name('ep0-read243.c').read_text()
src=src[:src.index('int main(')]
src+=r'''
#include <assert.h>
static unsigned calls, mode;
static IOReturn port(void *d, UInt32 *v){*v=42;return 0;}
static IOReturn vid(void *d, UInt16 *v){*v=0x1209;return 0;}
static IOReturn pid(void *d, UInt16 *v){*v=1;return 0;}
static IOReturn transfer(void *d, IOUSBDevRequestTO *r){
    assert(r->bmRequestType==0xc0 && r->bRequest==0x5a && r->wValue==0x4845 && r->wLength==96);
    ++calls;
    r->wLenDone=(mode==3 && calls==3)?12:96;
    const char *prefix=mode==1 && calls==4?"HES243-DD000243":
                       mode==2 && calls==1?"HES243-DB000243":"HES243-DA000243";
    memcpy(r->pData,prefix,15);
    return 0;
}
int main(void){
    IOUSBDeviceInterface500 mock={0}, *p=&mock;
    mock.GetLocationID=port;mock.GetDeviceVendor=vid;mock.GetDeviceProduct=pid;
    mock.DeviceRequestTO=transfer;
    assert(sample(&p,41,4)==3 && calls==0);
    for(mode=0;mode<4;mode++){
        calls=0;
        int rc=sample(&p,42,4);
        assert(rc==(mode==3?4:0));
        assert(calls==(mode==0?4:mode==3?3:32));
    }
}
'''
with tempfile.TemporaryDirectory() as t:
    exe=Path(t)/'test'
    subprocess.run(['xcrun','clang','-DHES_BOOT_LOG','-fsanitize=address,undefined','-x','c','-','-o',exe,'-framework','IOKit','-framework','CoreFoundation'],input=src,text=True,check=True)
    run=subprocess.run([exe],capture_output=True,check=True)
    assert len(run.stdout)==(4+32+32+2)*96 and b'12 bytes' in run.stderr
print('EP0 port mismatch, quiet, last-slot event, panic and partial response passed')
