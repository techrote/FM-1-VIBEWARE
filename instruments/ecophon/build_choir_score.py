"""Build standalone Score Workshop directly from pinned instrument source."""
import argparse, base64, json, pathlib, subprocess, tempfile
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('output',type=pathlib.Path,help='new output directory (must not exist)')
p.add_argument('--scores',type=pathlib.Path,help='directory containing four example scores')
p.add_argument('--compiler',default='clang')
a=p.parse_args()
r=pathlib.Path(__file__).resolve().parent
s=a.scores or r/'scores'
if not s.is_dir():s=r.parent/'scores'
examples={n:(s/f'{f}.txt').read_text(encoding='utf-8') for n,f in [('Tidal Gardens','tidal-gardens'),('Archipelago','archipelago'),('Reference wide','reference-wide'),('Reference narrow','reference-narrow')]}
with tempfile.TemporaryDirectory(prefix='Ecophon source build ') as d:
    t=pathlib.Path(d); inc=t/'include';inc.mkdir()
    (inc/'string.h').write_text('#include <stddef.h>\nvoid *memset(void *, int, size_t);\n',encoding='utf-8',newline='\n')
    subprocess.run([a.compiler,'--target=wasm32','-nostdlib','-ffreestanding','-fno-builtin','-O2','-DECO_BALANCED_PULSE=1','-DECO_SINGLE_PASS_CHOIR','-I'+str(inc),str(r/'choir_wasm.c'),str(r/'ecophon.c'),'-Wl,--no-entry','-Wl,--export=reset','-Wl,--export=offer','-Wl,--export=mute','-Wl,--export=render','-Wl,--export=metric','-Wl,--export=width','-Wl,--export-memory','-o','choir.wasm'],cwd=t,check=True)
    wasm=(t/'choir.wasm').read_bytes()
html=(r/'choir_score.template.html').read_text(encoding='utf-8').replace('__WASM__',base64.b64encode(wasm).decode()).replace('__WORKER__',json.dumps((r/'choir_score_worker.js').read_text(encoding='utf-8'))).replace('__SCORES__',json.dumps(examples))
a.output.mkdir(parents=False,exist_ok=False)
(a.output/'choir.wasm').write_bytes(wasm)
(a.output/'Score Workshop.html').write_text(html,encoding='utf-8',newline='\n')
