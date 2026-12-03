"""Authored deterministic factory scores for the host performance adapter."""
from pathlib import Path

def score(name,seed,chords,materials,intervals,bridges,period):
    events=[]
    def ev(t,op,s,a=0,b=0,c=0): events.append((t,op,s,a,b,c))
    for i in range(4):
        ev(0,4,i,materials[i]); ev(0,5,i,intervals[i]); ev(0,7,i,104-i*7,0 if i%2==0 else 8,64+i*9)
        ev(0,6,i,0,115-i*12); ev(0,6,i,1,80+i*8); ev(0,10,i,[24,232,88,168][i])
    for k, chord in enumerate(chords):
        t=k*period
        ev(t,9,-1,bridges[k]);ev(t,2,-1,1)
        for j,n in enumerate(chord): ev(t+120+j*150,0,-1,n,121-j*8)
        for j in range(4):
            ev(t+850+j*110,10,j,[220,36,160,96][j] if k%2 else [24,232,88,168][j])
            ev(t+1050+j*90,6,j,j%2,70+j*12)
        ev(t+1500,9,-1,min(127,bridges[k]+(30 if k else 0)))
        ev(t+1700,8,k%4,1,24576)
        for j,n in enumerate(chord): ev(t+1800+j*80,1,-1,n)
        ev(t+2600,2,-1,0)
        ev(t+2850,9,-1,bridges[k]//2)
    events.sort(key=lambda e:e[0])
    text=f'{seed} 2 {len(chords)*period} 4\n# ms op slot a b c\n'+''.join(' '.join(map(str,e))+'\n' for e in events)
    return name,text

SCORES=[score('Glass Estuary',711,[(43,50,57,62),(45,52,60,64),(41,48,55,60),(48,55,62,67),(46,53,60,65),(43,50,58,65)], [2,0,2,1],[7,-5,12,0],[0,44,100,127,70,20],4000),score('Iron Canopy',819,[(36,48,55,63),(38,50,57,65),(41,53,60,68),(40,52,59,67),(43,55,62,70),(36,48,60,72)],[0,3,2,1],[0,12,-7,7],[0,127,35,110,64,127],3800)]
if __name__=='__main__':
    import sys
    out=Path(sys.argv[1]);out.mkdir(exist_ok=True)
    for name,text in SCORES:
        with (out/(name.lower().replace(' ','-')+'.txt')).open('x',encoding='ascii',newline='\n') as f:f.write(text)
