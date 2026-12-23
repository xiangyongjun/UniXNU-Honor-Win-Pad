from pathlib import Path
import runpy,io,contextlib
report=runpy.run_path(str(Path(__file__).with_name('od-report.py')))['report']
events="""1 tick=1 #priority-1 OD mkdir mac pid=4 err=1
1 tick=2 #priority-2 OD mkdir auth pid=7 err=13
1 tick=3 #priority-3 OD mkdir create pid=4 err=1
1 tick=4 #priority-4 OD seed 4 mkdirat err=1
1 tick=5 #priority-5 OD seed 7 mkdirat err=13
1 tick=6 #priority-6 OD seed 4 mkdirat err=1
1 tick=7 #priority-7 OD mkdir lookup pid=7 err=1
2 tick=1 #priority-1 OD seed 7 mkdirat err=1
2 tick=2 #priority-2 OD seed 8 renameatx_np err=0
"""
out=io.StringIO()
with contextlib.redirect_stdout(out):
    report(events.splitlines())
s=out.getvalue()
assert 'stage=mac -> create' in s and 'stage=auth' in s
assert s.count('stage=unknown')==2 and s.count('publication observed')==1
print('Nested VFS failures, interleaved PIDs, retry and USB isolation passed')
