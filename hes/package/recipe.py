"""Rebase saved XNU compiler records in memory after moving a checkout."""

def relocate(code,root,has_c):
    anchor="    clang_bin = rec"
    if code.count(anchor)!=1:
        raise ValueError("unexpected XNU compiler recipe")
    records="rec,c_rec" if has_c else "rec,"
    return code.replace(anchor,f"""
    for record in ({records}):
        old,sep,_=record['directory'].partition('/upstream/out/hes/')
        if not sep or not old:
            raise ValueError('unexpected XNU build directory')
        def moved(arg):
            return arg.replace(old+'/',{str(root)!r}+'/')
        for key in ('directory','file'):
            record[key]=moved(record[key])
        record['arguments']=[moved(arg) for arg in record['arguments']]
"""+anchor)

def pinned_feed(root,tree,name):
    import os
    from pathlib import Path
    ref=tree/'refer'/name
    if ref.is_symlink():
        pin=Path(os.readlink(ref)).name
        if pin.startswith(name+'-'):
            return (root/'upstream/out/feeds'/pin).resolve(strict=True)
    return ref.resolve(strict=True)
