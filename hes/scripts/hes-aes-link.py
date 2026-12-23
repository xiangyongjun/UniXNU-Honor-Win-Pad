"""Resolve Darwin 26 AES imports during the native split-segment relocation pass."""
from pathlib import Path
import sys, json
sys.path.insert(0,str(Path.cwd()/'kits/XnuPrelink'))
import fileset_segmented as fs
from kc_image import Image
from fileset_layout import relocate_native,split_references
from emit_prelink import main

def resolve(data,layout):
    cache=layout.cache
    family='com.apple.iokit.IOCryptoAcceleratorFamily'
    kext=Image(cache.data,cache.entries[family][1])
    exports={n:a for a,names in kext.symbols().items() for n in names}
    imports={a:n.replace('HSAES','IOAES') for a,names in layout.native.symbols().items()
             for n in names if n.startswith('__ZN16HSAESAccelerator')}
    assert len(imports)==11,imports
    targets={a:exports[n] for a,n in imports.items()}
    seen=set()
    class BoardLayout:
        def __getattr__(self,k):
            return getattr(layout,k)
        def section_address(self,i,off,new=False):
            old=layout.section_address(i,off)
            if new and old in targets:
                seen.add(old)
                return targets[old]
            return layout.section_address(i,off,new)
        def translate(self,a):
            if a in targets:
                seen.add(a)
                return targets[a]
            return layout.translate(a)
    pointers,counts=relocate_native(data,BoardLayout())
    assert seen==set(targets),[imports[i] for i in set(targets)-seen]
    assert not set(p[0] for p in pointers.values()).intersection(layout.translate(a) for a in targets)
    print('HES resolved AES imports',len(seen))
    return pointers,counts

fs.relocate_native=resolve
main()
