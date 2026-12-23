"""Read the actual packed Apple device tree, independently of board.toml."""
import struct, subprocess
from pathlib import Path

def parse(blob):
    nodes={}
    def visit(parent,offset):
        if len(parent)>64:raise ValueError('ADT nesting')
        props,children=struct.unpack_from('<II',blob,offset)
        offset+=8
        row={}
        for _ in range(props):
            raw,size=struct.unpack_from('<32sI',blob,offset)
            key=raw.rstrip(b'\0').decode()
            offset+=36
            if not key or key in row or offset+size>len(blob):raise ValueError('ADT property '+key)
            row[key]=blob[offset:offset+size]
            offset+=(size+3)&~3
        name=row['name'].rstrip(b'\0').decode()
        path=parent+(name,)
        if path in nodes:raise ValueError('duplicate ADT node')
        nodes[path]=row
        for _ in range(children):offset=visit(path,offset)
        return offset
    if visit((),0)!=len(blob):raise ValueError('ADT length')
    return {k[1:]:v for k,v in nodes.items()}

def check(blob,diag):
    tree=parse(blob)
    chosen=tree['chosen',]
    mmap=tree['chosen','memory-map']
    if chosen.get('ephemeral-storage')!=struct.pack('<I',int(not diag)):
        raise ValueError('incorrect ephemeral-storage setting')
    if mmap.get('PackedRAMDisk')!=bytes(16) or 'RAMDisk' in mmap:
        raise ValueError('RAM Data missing or ambiguous')
    print('PackedRAMDisk present, /chosen/ephemeral-storage =',int(not diag))
    return tree

def compare(a,b):
    def read(root):
        return subprocess.check_output(['mtype','-i',str(root/'hes-d121/decoded.img'),
                                        '::EFI/UniXNU/Payloads/kernel.macho.adt'])
    left,right=check(read(a),False),check(read(b),True)
    diff=set()
    for path in left.keys()|right.keys():
        x,y=left.get(path,{}),right.get(path,{})
        for k in x.keys()|y.keys():
            if x.get(k)!=y.get(k):diff.add('/'+'/'.join(path+(k,)))
    print('ADT differences',sorted(diff))
    if diff-{'/chosen/ephemeral-storage','/chosen/random-seed'}:raise ValueError('other ADT differences')
    for name in ('root.img','trust.bin','owner-set.bin'):
        if (a/'d121-work'/name).read_bytes()!=(b/'d121-work'/name).read_bytes():raise ValueError(name)
    print('RAM Data, trust cache and owner set identical')

if __name__=='__main__':
    import sys
    compare(*map(Path,sys.argv[1:]))
