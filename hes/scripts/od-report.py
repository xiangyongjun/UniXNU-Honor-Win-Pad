"""Summarize E6/E7 boot evidence per USB enumeration, including older control logs."""
import re
import sys
from collections import defaultdict

def report(lines):
    boots = defaultdict(list)
    for line in lines:
        entry, _, event = line.strip().partition(' ')
        if not entry.isdecimal():
            continue
        if re.search(r' (EXEC|EXIT) \d+ (opendirectoryd|WindowServer|loginwindow|Finder|Dock)\b| OD (mkdir |seed |\d+ )|^PANIC ', event):
            boots[entry].append(event)
    for entry, events in boots.items():
        print('USB', entry)
        for event in events:
            print(event)
        pending = {}
        for event in events:
            stage = re.search(r'OD mkdir (\w+) pid=(\d+) err=(\d+)',event)
            if stage:
                pending.setdefault(stage[2], []).append((stage[1],stage[3]))
            seed = re.search(r'OD seed (\d+) mkdirat err=(\d+)',event)
            if seed:
                chain = [name for name, code in pending.pop(seed[1], []) if code == seed[2]]
                if seed[2] in ('1','13','30'):
                    print('Seed mkdir rejected', 'pid='+seed[1], 'errno='+seed[2],
                          'stage='+(' -> '.join(chain) or 'unknown'))
        codes = [int(m[1]) for e in events if (m := re.search(r'OD seed \d+ renameatx_np err=(\d+)', e))]
        if 0 in codes:
            print('Search.plist publication observed')
        elif codes:
            print('No successful publication recorded, rename errors', codes)
        else:
            print('Publication unknown (existing file, earlier failure or missing events)')
        if any('PANIC ' in e and 'Failed to open /Search' in e for e in events):
            print('Search node panic confirmed')

if __name__ == '__main__':
    report(sys.stdin)
