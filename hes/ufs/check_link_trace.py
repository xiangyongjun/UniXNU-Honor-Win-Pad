"""Feed simulated register observations from replay_link into the C++ decoder."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from replay_link import trial, tx_trials

def check():
    events=[]
    for first in (True,False):
        for value in (0,1,0x1234): trial(first,value=value,trace=events)
        for i in range(1 if first else 7): trial(first,i,trace=events)
        for fault in ('timeout','not_ready'): trial(first,0,fault,trace=events)
    tx_trials(events)
    lines=[]
    for event,attr,hcs,status,result,data in events:
        sample=f't.observe({{{hcs},{status},{result},{data},true}})'
        if event=='begin':
            lines.append('t={}; '+sample+';')
        elif event=='submit':
            current=attr
            lines.append(f'assert({sample}==T::armed); assert(t.submitted({attr},true)==T::pending);')
        elif event=='success':
            evidence=('hibern8' if data==1 else 'other') if current==0x41 else 'unknown'
            lines.append(f'assert({sample}==T::complete && t.report().value=={data}); '
                         f'assert(t.txEvidence()==T::TxEvidence::{evidence}); t={{}};')
        elif event=='error':
            state={0x13:'notReady',0x10:'timedOut',0x11:'resultError'}[attr]
            lines.append(f'{sample}; assert(t.expire()==T::{state}); assert(t.txEvidence()==T::TxEvidence::unknown);')
    src='#include "link_trace.h"\n#include <cassert>\nusing T=hesufs::LinkTrace;\nint main(){T t;\n'+'\n'.join(lines)+'\n}'
    with TemporaryDirectory() as out:
        exe=out+'/check'
        run(['clang++','-std=c++17','-fsanitize=address,undefined','-I',str(Path(__file__).parent),
             '-x','c++','-','-o',exe],input=src.encode(),check=True)
        run([exe],check=True)
    print(len(events),'synthetic events from 26 stock scenarios agree with LinkTrace')

if __name__=='__main__':
    check()
