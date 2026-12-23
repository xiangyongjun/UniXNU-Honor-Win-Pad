"""Offline stock wake wrapper + actual UIC routine, synthetic HCI events."""
from replay_wake import (Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE, data,
                         pack, ctx, regs, SP, LR, PC, X0, X1)
from replay_stock import UC_HOOK_MEM_WRITE, va, off, raw

def run(case, stale=False, caller=False):
    u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
    u.mem_map(va,0x60000)
    u.mem_write(va,data[off:off+raw])
    u.mem_write(0x31000,pack('<QBBBBI',ctx,0xf0,0,0,0,0x105189ab))
    u.mem_write(ctx+8,pack('<Q',regs))
    u.mem_write(ctx+0x4a9,bytes([0,3]))
    u.mem_write(0x1bddc,bytes.fromhex('c0035fd6'))
    base=regs+0x4000
    def put(offset,v):
        u.mem_write(base+offset,pack('<I',v))
    retained=0x20 if stale else 0
    writes=[]
    errors=[]
    reached=[]
    def store(cpu,access,addr,size,v,arg):
        writes.append((addr-base,v))
    def event(cpu,pc,size,arg):
        if pc==0xf36c:
            assert cpu.reg_read(X0)==0x31000 and cpu.reg_read(X1)==1
            reached.append('mode')
        if pc==0x12190:
            assert cpu.mem_read(cpu.reg_read(X0),8)==pack('<Q',ctx)
            assert cpu.mem_read(cpu.reg_read(X1),6)==bytes.fromhex('1b0000001000')
            reached.append('request')
        if pc in (0x12428,0x1b0d8,0x1c9dc,0x12190):
            if pc==0x12428: errors.append(cpu.reg_read(X1))
            cpu.reg_write(X0,0)
            cpu.reg_write(PC,cpu.reg_read(LR))
        elif pc==0x13230:
            put(0x20,retained)
        elif pc==0x1326c and case!='command_timeout':
            put(0x98,int(case=='result'))
            put(0x20,0x400|retained)
        elif pc==0x14118 and case in ('success','status'):
            put(0x20,0x420)
    u.hook_add(UC_HOOK_MEM_WRITE,store,begin=base,end=base+4095)
    for pc in (0x1c9dc,0xf36c,0x12190,0x12428,0x1b0d8,0x13230,0x1326c,0x14118):
        u.hook_add(UC_HOOK_CODE,event,begin=pc,end=pc)
    def invoke():
        writes.clear()
        errors.clear()
        reached.clear()
        put(0x30,0x30f if case=='status' else 0x10f)
        put(0x20,0x400|retained)
        for r,v in [(SP,0x48000),(LR,0x30000),(X0,0x31000)]:
            u.reg_write(r,v)
        u.emu_start(0xe094 if caller else 0x11d94,0x30000,count=3000000)
        assert u.reg_read(PC)==0x30000
        if caller: assert reached==([] if u.reg_read(X0) else ['mode','request'])
        return bool(u.reg_read(X0)),u.mem_read(ctx+0x4a9,1)[0],writes.copy(),errors.copy()
    a=invoke()
    retained=0
    case='exit_timeout'
    return a,invoke()

if __name__=='__main__':
    command=[(0x20,0x400),(0x94,0),(0x98,0),(0x9c,0),(0x90,0x18)]
    ack=command+[(0x20,0x20)]
    skip=(False,1,[],[])
    timeout=(True,1,command,[0x98,0x2b4])
    cases={
        'success':(False,1,ack,[]),
        'command_timeout':(True,0,command,[0x10,0x96,0x2b4]),
        'result':(True,0,command,[0x11,0x96,0x2b4]),
        'exit_timeout':timeout,
        'status':(True,1,ack,[0x99,0x2b4]),
    }
    for caller in (False,True):
        for name,first in cases.items():
            assert run(name,caller=caller)==(first,skip if first[1] else timeout),name
        # W1C clears only 0x400. A pre-existing 0x20 survives in this model.
        assert run('exit_timeout',stale=True,caller=caller)==(cases['success'],skip)
    print('12 paired stock UIC wake cases OK including stale exit completion')
