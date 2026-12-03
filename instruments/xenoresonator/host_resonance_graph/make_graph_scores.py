"""Generate authored four-body network compositions and matched uniform controls."""
import pathlib, sys
PAIRS=[(0,1),(0,2),(0,3),(1,2),(1,3),(2,3)]

def make(seed,chords,materials,intervals,networks,period,uniform):
    rows=[]
    def ev(t,op,s,a=0,b=0,c=0): rows.append((t,op,s,a,b,c))
    def graph(t,weights):
        if uniform: ev(t,9,-1,(sum(weights)+3)//6)
        else:
            for (i,j),w in zip(PAIRS,weights): ev(t,11,i,j,w)
    for i in range(4):
        ev(0,4,i,materials[i]);ev(0,5,i,intervals[i]);ev(0,7,i,115-i*9,0,75+i*7)
        ev(0,6,i,0,96-i*9);ev(0,6,i,1,54+i*10);ev(0,10,i,[16,240,88,168][i])
    for k,chord in enumerate(chords):
        t=k*period;ev(t,3,-1);ev(t,2,-1,1);graph(t,[0]*6)
        for j,n in enumerate(chord): ev(t+100+j*145,0,-1,n,125-j*7)
        graph(t+760,networks[k]);graph(t+1550,list(reversed(networks[k])))
        for j,n in enumerate(chord): ev(t+1900+j*90,1,-1,n)
        ev(t+2350,8,k%4,1,24576);graph(t+2600,[w//2 for w in networks[k]])
        ev(t+3000,2,-1,0);graph(t+3200,[0]*6)
    rows.sort(key=lambda e:e[0])
    return f'{seed} 2 {len(chords)*period} 4\n# ms op slot a b c\n'+''.join(' '.join(map(str,e))+'\n' for e in rows)

SCORES=[('Tethered Bells',901,[(43,50,57,66),(45,52,60,69),(41,48,55,64),(48,55,62,71),(43,50,58,67)], [0,2,0,2],[7,-5,12,0],[[127,0,0,0,0,127],[0,127,0,0,127,0],[0,0,127,127,0,0],[127,0,0,127,0,127],[0,90,127,0,50,0]],3600),('Lattice Drift',902,[(36,48,55,63),(38,50,57,65),(41,53,60,68),(40,52,59,67),(36,48,60,72)], [2,0,3,1],[0,12,-7,7],[[127,127,127,0,0,0],[0,0,127,0,127,127],[0,127,0,127,0,127],[64,0,127,0,127,64],[127,127,0,0,0,127]],3900)]
if __name__=='__main__':
    out=pathlib.Path(sys.argv[1]);out.mkdir(exist_ok=True)
    for name,*args in SCORES:
        for uniform in (False,True):
            (out/(name.lower().replace(' ','-')+('-uniform' if uniform else '-graph')+'.txt')).write_text(make(*args,uniform),encoding='ascii',newline='\n')
