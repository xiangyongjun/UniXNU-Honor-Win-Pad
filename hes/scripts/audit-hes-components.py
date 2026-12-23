"""Compare a packaged HES fileset with the same-build upstream macOS profile."""
from pathlib import Path
import json, sys
from hes_prelink import selected_roots
base = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(base/'upstream/kits/XnuPrelink'))
from kc_image import Image
from fileset_emit import dependency_closure, prelink_info

roots = selected_roots()
excluded = {r[1:] for r in roots if r.startswith('!')}
required = {r for r in roots if not r.startswith('!')}
source = Image((base/'private/d12-work/mac17j').read_bytes())
expected = dependency_closure(source, roots)
image = Image(Path(sys.argv[1]).read_bytes())
present = {e['CFBundleIdentifier'] for e in prelink_info(image)[1]['_PrelinkInfoDictionary']}
issues = dict(missing_roots=sorted(required-present), missing_dependencies=sorted(expected-required-present),
              missing_executables=sorted((expected & source.entries.keys())-image.entries.keys()),
              excluded_present=sorted(excluded & (present | image.entries.keys())))
print(json.dumps(dict(roots=len(required), closure=len(expected), packaged=len(present),
                      excluded=sorted(excluded), **issues),indent=2))
sys.exit(int(any(issues.values())))
