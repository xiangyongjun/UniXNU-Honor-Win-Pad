"""Locate F6 interrupt and F8 preemption sites in the kernel used for capture."""
from bisect import bisect_right
from pathlib import Path
import re
import sys

def preemption(body):
    match=re.fullmatch(r'PREEMPT count=(\d{1,10}) first_net=(\d{1,10}) first_gross=(\d{1,10}) '
                       r'bt=([0-9a-f]{8})/([0-9a-f]{8})/([0-9a-f]{8}) resume=([0-9a-f]{8})',body)
    if not match:return None
    count,net,gross=map(int,match.groups()[:3])
    pcs=tuple(int(pc,16) for pc in match.groups()[3:])
    if (not 0<count<=0xffffffff or not 120000<=net<240000 or not net<=gross<=0xffffffff
            or any(pc&3 for pc in pcs)):
        return None
    return count,net,gross,pcs


def locate(collection, low):
    """Return named function and actual BL destination, never guess across images."""
    if not 0 < low <= 0xffffffff or low & 3:
        return None
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'upstream/kits/XnuPrelink'))
    try:
        from kc_image import Image
    finally:
        sys.path.pop(0)
    images = [(name, Image(collection.data, pos)) for name, (_, pos) in collection.entries.items()]
    if not images:
        images = [('com.apple.kernel', collection)]
    candidates = []
    for name, image in images:
        for s in image.sections:
            if s['name'] != '__text' or not s['size']:
                continue
            va = s['va'] + ((low - s['va']) & 0xffffffff)
            if va + 4 <= s['va'] + s['size']:
                candidates.append((name, image, s, va))
    if len(candidates) != 1:
        return None
    name, image, section, pc = candidates[0]
    ins = int.from_bytes(image.read(pc, 4), 'little')
    if ins >> 26 != 0x25:
        return None
    delta = (ins & 0x3ffffff) - ((ins & 0x2000000) << 1)
    target = pc + 4 * delta
    targets=[candidate for _,candidate in images if any(
        s['name']=='__text' and s['va']<=target<s['va']+s['size'] for s in candidate.sections)]
    if len(targets)!=1:
        return None
    names=targets[0].symbols().get(target,[])
    if not names:return None
    starts = image.function_starts()
    index = bisect_right(starts, pc)
    if not index or starts[index-1] < section['va']:
        return None
    start = starts[index-1]
    caller = image.symbols().get(start, [])
    if not caller:
        return None
    return f'{name} {caller[0]}+0x{pc-start:x} → {names[0]}'


def report(collection, lines):
    # IRQ DMA contains a per-boot running maximum, never sum its samples.
    peaks = {}
    preempt = {}
    for line in lines:
        if first:=re.fullmatch(r'(\d+) tick=\d+ (PREEMPT .*)',line.strip()):
            usb=int(first[1])
            rec=preemption(first[2])
            if rec and (usb not in preempt or
                        (rec[0]>preempt[usb][0] and rec[1:]==preempt[usb][1:])):
                preempt[usb]=rec
            continue
        m = re.match(r'^(\d+) tick=\d+ IRQ DMA irq_slow=(\d{1,10}) irq_peak_ticks=(\d{1,10}) irq_site=(\d{1,10}) ', line)
        if not m:
            continue
        usb, count, ticks, site = map(int, m.groups())
        if not 0 < count <= 0xffffffff or not 12000 <= ticks < 0xd0000 or site > 0xffffffff:
            continue
        if usb not in peaks or ticks >= peaks[usb][0]:
            peaks[usb] = ticks, site, count
    if not peaks:
        yield '未采到超过 500 微秒的 F6 峰值记录。'
    for usb, (ticks, site, count) in peaks.items():
        where = locate(collection, site) or '没有可核实的直接调用'
        yield f'USB {usb}  累计 {count} 次，峰值 {ticks/24:.2f} 微秒，恢复位置 {site:#010x}  {where}'
    for usb,(count,net,gross,pcs) in preempt.items():
        yield f'USB {usb}  禁止抢占超限 {count} 次，首次净时长 {net/24000:.3f} 毫秒，总时长 {gross/24000:.3f} 毫秒'
        for name,site in zip(('入口 0','入口 1','入口 2','恢复'),pcs):
            if site:
                where=locate(collection,site) or '没有可核实的直接调用'
                yield f'  {name} {site:#010x}  {where}'
