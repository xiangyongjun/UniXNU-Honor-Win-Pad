"""Persist USB records before rendering. A failed formatter never closes the reader pipe."""
import os, runpy, sys, traceback
from pathlib import Path
summarize=runpy.run_path(str(Path(__file__).with_name('boot-events.py')))['summarize']

def capture(source,dest,formatter=summarize):
    with (dest/'raw.jsonl').open('x',buffering=1) as raw:
        def records():
            for line in source:
                raw.write(line)
                yield line
        stream=records()
        try:
            with (dest/'live.txt').open('x',buffering=1) as live:
                for msg in formatter(stream):
                    print(msg,file=live)
        except Exception:
            traceback.print_exc()
            print('Live summary unavailable. Continuing raw capture.',file=sys.stderr,flush=True)
        for _ in stream:
            pass
        raw.flush()
        os.fsync(raw.fileno())

if __name__=='__main__':
    capture(sys.stdin,Path(sys.argv[1]))
