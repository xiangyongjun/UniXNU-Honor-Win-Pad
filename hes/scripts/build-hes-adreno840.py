"""UniXNU archive hook. Requires a prepared kernel tree, never uses SDK fallback."""
from pathlib import Path
import argparse, os, subprocess
p=argparse.ArgumentParser()
p.add_argument('--tree',type=Path,default=Path.cwd())
args=p.parse_args()
device=Path(os.environ.get('UNIXNU_DEVICE',Path(__file__).resolve().parents[1]))
subprocess.run(['bash',device.resolve()/'gpu-check.sh',args.tree.resolve()],check=True)
