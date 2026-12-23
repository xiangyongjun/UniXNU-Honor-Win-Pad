from precheck243 import sample,read_only
from fastboot_lab import EXPECTED

def trial(a,b):
    answers=iter([a,b])
    def call(*args):
        if args==("devices",):return "pad fastboot"
        assert args[:3]==("-s","pad","getvar")
        key=args[3]
        value=next(answers) if key=="slot-retry-count:a" else {
            **EXPECTED,"slot-successful:a":"no","slot-unbootable:a":"no"}[key]
        return f"{key}: {value}\n"
    return sample("pad",call)

for n in range(8):
    r=trial(n,n)
    assert r["retries"]==n and r["exhausted"]==(n==0)
for a,b in ((7,6),(0,7),(1,0),(8,8),(-1,-1)):
    try:trial(a,b)
    except ValueError:continue
    raise AssertionError("unstable or invalid count")
for command in ("flash","reboot","set_active","oem"):
    try:read_only("-s","pad",command,"test")
    except ValueError:continue
    raise AssertionError("operation accepted")
print("D243 read-only slot preflight passed")
