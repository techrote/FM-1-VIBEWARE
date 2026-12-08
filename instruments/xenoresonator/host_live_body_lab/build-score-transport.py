"""Generate self-contained live score page from the unchanged official Body Lab."""
import json, pathlib, re, base64
p = pathlib.Path(__file__).resolve().parent
html = (p/'official/Body Lab.html').read_text(encoding='utf-8')
wasm = re.search(r"const wasm=Uint8Array\.from\(atob\('([^']+)'\)",html)[1]
assert base64.b64decode(wasm,validate=True).startswith(b'\x00asm')
rows = [[int(v) for v in line.split()] for line in (p/'antiphonal-lattice.txt').read_text().splitlines() if line.strip() and not line.lstrip().startswith('#')]
seed, material, duration, count = rows.pop(0)
assert count == 4
score = dict(seed=seed,material=material,duration=duration,events=rows)
page = (p/'ScoreTransport.template.html').read_text(encoding='utf-8')
assert page.count('__WASM__') == page.count('__SCORE__') == 1
(p/'PLAY-LIVE-SCORE.html').write_text(page.replace('__WASM__',wasm).replace('__SCORE__',json.dumps(score,separators=(',',':'))),encoding='utf-8')
