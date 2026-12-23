"""Test normal and failed rendering, including a truncated USB log."""
import contextlib,io,runpy,tempfile
from pathlib import Path
sink=runpy.run_path(str(Path(__file__).with_name('boot-log-sink.py')))
root=Path(__file__).resolve().parents[2]
def fail(lines):
    yield next(lines)
    raise RuntimeError('injected failure')
def early(lines):
    yield next(lines)
with tempfile.TemporaryDirectory() as t:
    for i,formatter in enumerate((fail,early,sink['summarize'])):
        d=Path(t)/str(i)
        d.mkdir()
        data=['{"seconds":0,"devices":[]}\n','{"entry":7,"ep0":[]}\n','{"ep0":']
        err=io.StringIO()
        with contextlib.redirect_stderr(err):
            sink['capture'](iter(data),d,formatter)
        assert (d/'raw.jsonl').read_text()==''.join(data)
        assert ('injected failure' in err.getvalue())==(i==0)
    de=root/'private/boot-log.SwzVBv/raw.jsonl'
    if de.exists():
        d=Path(t)/'replay'
        d.mkdir()
        with de.open() as f:sink['capture'](f,d)
        assert de.read_bytes()==(d/'raw.jsonl').read_bytes()
        assert 'applekeystored[11]' in (d/'live.txt').read_text()
print('Raw capture preserved after formatter failure, early EOF and truncated input. Replay OK.')
