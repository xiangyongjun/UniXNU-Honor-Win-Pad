# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Build helper for HES AppleUSBXDCI (26C5035r)."""
import json
from pathlib import Path


def build(
    pkg: Path,
    out: Path,
    slide: int,
    abi_sha: str,
    pure_target: int,
    objcopy: str,
    compile_cpp,
    assemble,
    make_late,
    object_symbols,
    object_vtable,
    discriminator,
    require,
):
    usb_dir = pkg / 'usb'
    usb_out = out / 'usb'
    usb_out.mkdir(parents=True, exist_ok=True)

    # 1. Generate OriginalUsbXdciABI.h from usb-xdci-26C5035r.json
    usb_abi = json.loads((pkg / 'usb-xdci-26C5035r.json').read_text())
    require(usb_abi['kernelcache_sha256'] == abi_sha, 'usb-xdci-26C5035r.json kernelcache mismatch')
    usb_slots = [(int(t, 16), int(d, 16)) for t, d in usb_abi['slots']]
    usb_methods = {int(k): v for k, v in usb_abi['methods'].items()}
    if __import__('os').getenv('HES_REV')=='243':
        # Use the linked AppleUSBXDCI method signatures. The object vtable
        # check below must validate both slots against the original ABI.
        usb_methods[356]=dict(name='sendEndpointCommand',returns='IOReturn',
                              parameters='int,unsigned,unsigned short,bool,bool,unsigned,unsigned,unsigned')
        usb_methods[358]=dict(name='readReg',returns='unsigned',parameters='unsigned')
        usb_methods[359]=dict(name='writeReg',returns='void',parameters='unsigned,unsigned')
    usb_pure = {i for i, (t, _) in enumerate(usb_slots) if t == pure_target}
    usb_names = ({int(k): v for k, v in usb_abi['macros'].items()} if 'macros' in usb_abi else
                 {179: 'XDCI_KEEP_CONFIGURATIONS', 227: 'XDCI_DESIRED_POWER', 267: 'XDCI_TRANSPORT_ACTIVE',
                  268: 'XDCI_POWER_ON', 269: 'XDCI_POWER_OFF', 270: 'XDCI_PARAMETERS',
                  275: 'XDCI_CONTROLLER_RESET', 277: 'XDCI_PERIODIC_USAGE', 278: 'XDCI_PERIODIC_SET'})
    usb_header = '// Generated from usb-xdci-26C5035r.json; opaque private storage only.\n#pragma once\n#include <IOKit/IOService.h>\n'
    for slot, macro in usb_names.items():
        usb_header += f'#define {macro} {usb_methods[slot]["name"]}\n'
    usb_header += f'''class AppleUSBXDCI : public IOService {{
 OSDeclareAbstractStructors(AppleUSBXDCI)
 unsigned char originalPrivate[{usb_abi['instance_size']}-sizeof(IOService)];
public:
 void free() override;
 bool init(OSDictionary *properties=nullptr) override;
 IOReturn setProperties(OSObject *) override;
 bool start(IOService *) override;
 void stop(IOService *) override;
 bool terminate(IOOptionBits options=0) override;
 IOWorkLoop *getWorkLoop() const override;
 IOReturn callPlatformFunction(const OSSymbol *,bool,void *,void *,void *,void *) override;
 IOReturn setPowerState(unsigned long,IOService *) override;
 unsigned long maxCapabilityForDomainState(IOPMPowerFlags) override;
 unsigned long initialPowerStateForDomainState(IOPMPowerFlags) override;
 IOReturn powerStateWillChangeTo(IOPMPowerFlags,unsigned long,IOService *) override;
 IOReturn powerStateDidChangeTo(IOPMPowerFlags,unsigned long,IOService *) override;
'''
    for i in range(usb_abi.get('base_slots', 168), len(usb_slots)):
        m = usb_methods[i]
        suffix = '=0' if i in usb_pure else ''
        usb_header += f' virtual {m["returns"]} {m["name"]}({m["parameters"]}){suffix};\n'
    usb_header += f'}};\nstatic_assert(sizeof(AppleUSBXDCI)=={usb_abi["instance_size"]},"Original controller instance size");\n'
    (usb_out / 'OriginalUsbXdciABI.h').write_text(usb_header)

    dwc3_o=usb_out/'HesXdci.o'
    compile_cpp(pkg.parent.parent/'hes/usb/HesXdci.cpp',dwc3_o,('-I',str(usb_out)) + (('-DHES_XDCI217',) if __import__('os').getenv('HES_REV')=='217' else ('-DHES_XDCI217','-DHES_XDCI218') if __import__('os').getenv('HES_REV')=='218' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219') if __import__('os').getenv('HES_REV') in ('219','220','221','222','223','224') else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225') if __import__('os').getenv('HES_REV') in ('225','226') else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227') if __import__('os').getenv('HES_REV')=='227' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228') if __import__('os').getenv('HES_REV')=='228' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229') if __import__('os').getenv('HES_REV')=='229' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230') if __import__('os').getenv('HES_REV')=='230' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231') if __import__('os').getenv('HES_REV')=='231' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232') if __import__('os').getenv('HES_REV')=='232' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233') if __import__('os').getenv('HES_REV')=='233' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234') if __import__('os').getenv('HES_REV')=='234' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235') if __import__('os').getenv('HES_REV')=='235' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236') if __import__('os').getenv('HES_REV')=='236' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237') if __import__('os').getenv('HES_REV')=='237' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237','-DHES_USABLE238') if __import__('os').getenv('HES_REV')=='238' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237','-DHES_USABLE238') if __import__('os').getenv('HES_REV')=='239' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237','-DHES_USABLE238') if __import__('os').getenv('HES_REV')=='240' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237','-DHES_USABLE238') if __import__('os').getenv('HES_REV')=='241' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237','-DHES_USABLE238') if __import__('os').getenv('HES_REV')=='242' else ('-DHES_XDCI217','-DHES_XDCI218','-DHES_XDCI219','-DHES_NATIVE225','-DHES_TRACE227','-DHES_PARAM228','-DHES_PARAM229','-DHES_MAP230','-DHES_PUBLISH231','-DHES_DELAY232','-DHES_CLIENT233','-DHES_CONFIG234','-DHES_OVERRIDE235','-DHES_TRANSPORT236','-DHES_PM237','-DHES_USABLE238','-DHES_PHASE243') if __import__('os').getenv('HES_REV')=='243' else ()))
    usb_raw = dwc3_o.read_bytes()
    usb_found = object_symbols(usb_raw)
    usb_bindings = {n: int(v, 16) + slide for n, v in usb_abi['bindings'].items()}
    usb_vt = '__ZTV12QcomDwc3Xdci'
    usb_entries = object_vtable(usb_raw, usb_found, usb_vt, len(usb_slots))
    require(all(usb_entries), f'{usb_vt}: expected {len(usb_slots)} AppleUSBXDCI entries')
    for i, (name, word) in enumerate(usb_entries):
        require((word >> 63) and ((word >> 48) & 1) and ((word >> 49) & 3) == 0 and ((word >> 32) & 0xffff) == usb_slots[i][1],
                f'{usb_vt} slot {i} ({name}) diversity mismatch')
        if '12AppleUSBXDCI' in name:
            require(i not in usb_pure, f'{usb_vt} slot {i} abstract')
            require(usb_bindings.setdefault(name, usb_slots[i][0] + slide) == usb_slots[i][0] + slide, f'{name} conflict')
        elif not name.startswith(('__ZN12QcomDwc3Xdci', '__ZNK12QcomDwc3Xdci')):
            require(i < usb_abi.get('base_slots', 168), f'{usb_vt} slot {i} ({name}) unexpected')
    usb_by_div = {d: i for i, (_, d) in enumerate(usb_slots)}
    for name in sorted({n for n, _, k in usb_found if k == 1 and '12AppleUSBXDCI' in n} - set(usb_bindings)):
        slot = usb_by_div.get(discriminator(name[1:]))
        require(slot is not None and slot not in usb_pure, f'{name}: concrete AppleUSBXDCI slot')
        usb_bindings[name] = usb_slots[slot][0] + slide

    USB_DATA = {'__ZN12AppleUSBXDCI10gMetaClassE', '__ZTV12AppleUSBXDCI',
                '__ZN12AppleUSBXHCI10gMetaClassE', '__ZTV12AppleUSBXHCI'}
    usb_text, usb_addrs = '.text\n.p2align 2\n', ''
    for name, va in sorted(usb_bindings.items()):
        if name in USB_DATA:
            usb_addrs += f'.globl {name}\n.set {name}, {va:#x}\n'
        else:
            usb_addrs += f'.globl {name}.original\n.set {name}.original, {va:#x}\n'
            usb_text += f'.globl {name}\n{name}:\n bti c\n b {name}.original\n'
    (usb_out / 'usb-bindings.S').write_text(usb_text)
    (usb_out / 'usb-addresses.S').write_text(usb_addrs)
    assemble(usb_out / 'usb-bindings.S', usb_out / 'usb-bindings.o')
    assemble(usb_out / 'usb-addresses.S', usb_out / 'usb-addresses.o')
    usb_late = usb_out / 'HesXdci.late.o'
    make_late(objcopy, dwc3_o, usb_late, 'HesXdci.cpp')

    return [usb_late,usb_out/'usb-bindings.o',usb_out/'usb-addresses.o']
