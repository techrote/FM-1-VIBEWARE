"""Rebuild the frozen Expression Studio from repository or extracted sources.
No prior generated HTML is required. Requires Python 3, Node 22, Clang/lld.
"""
from pathlib import Path
import base64, hashlib, json, subprocess, sys, tempfile
from habitat_rebuild import build as build_wasm

HERE = Path(__file__).resolve().parent
MODULES = ('takes_replay.js','habitat_midi.js','adaptive_arranger.cjs','rolling_arranger.cjs',
           'habitat_preparations.cjs','habitat_preparation_editor.cjs','habitat_expression.cjs')
EXPECTED_HTML = '1e6d0d8f1c8ab809d5518d351f5b5c055ef2862156412ebed8e90feb8dfc7983'


def sustain():
    events = [[0,5,1,0,0],[0,4,100,0,0],[0,13,256,0,0],[0,6,64,0,0],[0,7,220,150,35],[0,8,0,0,0]]
    for i, bass in enumerate((43,45,41,48,43,46,41,43,40,45)):
        t = i*52800
        def add(at,op,a=0,b=0,c=0):
            events.append([t+at,op,a,b,c])
        add(0,0,bass,100); add(0,11,120+12*i); add(0,12,80+16*i)
        if i == 3: add(0,7,36,45,200)
        if i == 6: add(0,7,245,180,15)
        add(1200,2,1); add(2880,0,bass+12,88); add(9120,1,bass+12)
        add(10080,0,bass+19,79); add(15600,1,bass+19)
        add(17280,0,bass+12,106); add(22800,1,bass+12)
        add(24000,0,bass+24,90); add(29520,1,bass+24)
        add(32400,2); add(34800,0,bass+16,85); add(41280,1,bass+16); add(45600,1,bass)
    events.append([576000,3,0,0,0])
    return dict(schema=1,engine='22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01',sampleRate=24000,seed=73421,preset=0,frames=576000,events=events)


def compact(obj):
    return json.dumps(obj,separators=(',',':')).encode('utf-8')


def node_json(module, expression):
    return subprocess.check_output(['node','-e','process.stdout.write(JSON.stringify('+expression+'));',str(HERE/module)])


def build(output):
    output = Path(output).resolve()
    if output.exists(): raise FileExistsError(output)
    xeno = HERE if (HERE/'habitat_takes.c').is_file() else HERE/'source/xeno'
    eco = HERE.parent/'ecophon' if xeno == HERE else HERE/'source/eco'
    with tempfile.TemporaryDirectory() as tmp:
        wasm = Path(tmp)/'habitat_takes.wasm'
        build_wasm(xeno,eco,wasm)
        encode = lambda b: base64.b64encode(b).decode('ascii')
        modules = {n:encode((HERE/n).read_bytes()) for n in MODULES}
        demos = {n:encode(data) for n,data in (
            ('Estuary.mid',(HERE/'Estuary.mid').read_bytes()),
            ('Pelagic.json',node_json('pelagic_score.cjs','require(process.argv[1]).takes()[2]')),
            ('Undertow.mid',(HERE/'Undertow.mid').read_bytes()),
            ('Legato.json',node_json('rolling_arranger.cjs','require(process.argv[1]).demo()')),
            ('Sustain.json',compact(sustain())))}
        data = compact(dict(modules=modules,demos=demos,wasm=encode(wasm.read_bytes())))
        template = (HERE/'habitat_expression_studio.template.html').read_bytes()
        if template.count(b'__DATA__') != 1: raise RuntimeError('Invalid template marker')
        html = template.replace(b'__DATA__',data)
        digest = hashlib.sha256(html).hexdigest()
        if digest != EXPECTED_HTML: raise RuntimeError('Frozen HTML identity mismatch: '+digest)
        with output.open('xb') as f: f.write(html)
    print('Exact Expression Studio:',digest)

if __name__ == '__main__':
    if len(sys.argv) != 2: raise SystemExit('Usage: python habitat_studio_build.py NEW.html')
    build(sys.argv[1])
