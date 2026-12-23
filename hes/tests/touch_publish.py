"""Run HES publication with the pinned Sheng helper and a mock HID sink."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[2]
source=(root/'hes/package/HesInput.cpp').read_text()
publish=source[source.index('extern "C" bool hes_touch_frame('):source.index('extern "C" bool hes_start_input() {')]
test=r"""
#include "HesBoard.h"
#include "TouchLid.h"
#include <cassert>
bool input=true;
unsigned native_touch_seq,native_touch_count;
int native_touch_ids[12],native_touch_xs[12],native_touch_ys[12];
struct Sink {
    unsigned calls=0;
    bool online=true;
    bool send(){++calls;return online;}
} touch;
"""+publish+r"""
int main(){
    HesFinger fingers[2]{};
    fingers[0].id=1; fingers[1].id=2;
    for(int i=0;i<120;++i)assert(hes_touch_frame(nullptr,0));
    assert(!touch.calls && !native_touch_seq);
    for(unsigned n=1;n<=2;++n)assert(hes_touch_frame(fingers,n));
    assert(hes_touch_frame(fingers,1));
    assert(touch.calls==3 && native_touch_count==1);
    touch.online=false;
    assert(!hes_touch_frame(nullptr,0));
    touch.online=true;
    assert(hes_touch_frame(nullptr,0));
    for(int i=0;i<120;++i)assert(hes_touch_frame(nullptr,0));
    assert(touch.calls==5 && !native_touch_count && native_touch_seq==10);
    assert(hes_touch_frame(fingers,1) && hes_touch_frame(nullptr,0));
    assert(touch.calls==7);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined','-Ihes/package',
                    '-Isheng/package','-x','c++','-','-o',exe],input=test,text=True,cwd=root,check=True)
    subprocess.run([exe],check=True)
print('Sheng/HES HID idle, multi-touch, lift and retry passed')
