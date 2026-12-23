from pathlib import Path

def combined_probe():
    here = Path(__file__).parent
    original = (here/'hes-ufs-d46.inc').read_text()
    tail = '  }\n}\n'
    assert original.endswith(tail)
    return original[:-len(tail)] + (here/'hes-ufs-d47.inc').read_text() + tail
