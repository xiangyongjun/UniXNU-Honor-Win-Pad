"""Test the stock three-byte status interface against synthetic TX FSM replies."""
from replay_link import trial

def main():
    count=0
    for flag in (0,1):
        for mode in (0,1,2):
            for kind in ('ok','timeout','result','not_ready'):
                for value in (1,2):
                    returned=trial(tx_fsm=True,query=(flag,mode),value=value,
                                   fail=-1 if kind=='ok' else 0,kind=kind)
                    if mode!=1:
                        assert returned==flag
                    elif kind=='ok':
                        assert returned==(value==2)
                    else:
                        assert returned==1
                    count+=1
    print(count,'stock status query cases OK')

if __name__=='__main__':
    main()
