"""Reproduce the standalone Habitat Workshop HTML from the pinned host sources."""
from pathlib import Path
import shutil, subprocess, sys, tempfile
from habitat_rebuild import build

if len(sys.argv) != 2:
    raise SystemExit('Usage: python habitat_workshop_build.py NEW.html')
here = Path(__file__).resolve().parent
output = Path(sys.argv[1]).resolve()
if output.exists():
    raise FileExistsError(output)
xeno = here if (here/'habitat_takes.c').is_file() else here/'source/xeno'
eco = here.parent/'ecophon' if xeno == here else here/'source/eco'
with tempfile.TemporaryDirectory() as d:
    stage = Path(d)
    build(xeno, eco, stage/'habitat_takes.wasm')
    for n in ('takes_replay.js','habitat_midi.js','adaptive_arranger.cjs','Estuary.mid','Undertow.mid'):
        shutil.copyfile(here/n, stage/n)
    subprocess.run(['node','-e','const fs=require("node:fs");fs.writeFileSync(process.argv[2],JSON.stringify(require(process.argv[1]).takes()[2]),{flag:"wx"});',str(here/'pelagic_score.cjs'),str(stage/'Pelagic.json')],check=True)
    subprocess.run(['node','-e','const fs=require("node:fs");fs.writeFileSync(process.argv[3],require(process.argv[1]).build(process.argv[2]),{flag:"wx"});',str(here/'habitat_workshop.cjs'),d,str(output)],check=True)
print('Standalone workshop built:', output)
