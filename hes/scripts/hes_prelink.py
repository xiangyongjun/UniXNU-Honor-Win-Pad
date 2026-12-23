"""Shared prelink and audit root selection for the fixed HES desktop payload."""
import os, tomllib
from pathlib import Path

def selected_roots():
    profile=Path(__file__).resolve().parents[2]/'upstream/profiles/os/macos-27.3-26C5035r/profile.toml'
    roots=tomllib.loads(profile.read_text())['kernel']['prelink']['roots']
    if os.getenv('HES_A840_ONLY')=='1' and os.getenv('HES_METAL')=='1':
        # 38 MiB limit. Keep the pre-484b8a6 selection. Transitive
        # dependencies of retained roots are still resolved and audited.
        optional={'com.apple.filesystems.smbfs','com.apple.kec.Compression','com.apple.kext.triggers'}
        roots=[x for x in roots if x not in optional]
    return roots

if __name__=='__main__':
    print(*selected_roots(),sep='\n')
