"""List possible stream matches from the HES running.dts, without assigning ownership."""
import argparse
import re
from pathlib import Path


def candidates(text, smr):
    if not 0x80000000 <= smr <= 0xffffffff:
        raise ValueError("expected a valid SMR")
    stack = []
    for line in text.splitlines():
        line = line.strip()
        if line.endswith('{'):
            stack.append(line[:-1].strip())
        elif line.startswith('};') and stack:
            stack.pop()
        elif line.startswith('iommus = <'):
            cells = [int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', line)]
            if len(cells) % 3:
                continue
            for i in range(0, len(cells), 3):
                phandle, sid, mask = cells[i:i+3]
                if phandle == 0x22 and not ((sid ^ smr) & ~(mask | (smr >> 16)) & 0x7fff):
                    yield '/'.join(stack).replace('//', '/'), sid, mask


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('smr', type=lambda x: int(x, 16))
    args = parser.parse_args()
    for name, sid, mask in candidates(Path('private/running.dts').read_text(), args.smr):
        print(name, hex(sid), hex(mask))
