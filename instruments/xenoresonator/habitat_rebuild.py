"""Build exact Habitat Takes WASM from the closed host source tree."""
from pathlib import Path
import hashlib, subprocess, sys, tempfile

EXPECTED = '22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01'
EXPORTS = 'ht_init ht_command ht_finish ht_render ht_state ht_event ht_info'.split()

def build(xeno, eco, output):
    output = Path(output).resolve()
    if output.exists():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        (root/'string.h').write_text('#include <stddef.h>\nvoid *memset(void *,int,size_t);\n')
        # lld embeds the output basename in the name section. Keep it stable.
        wasm = root/'habitat_takes.wasm'
        subprocess.run(['clang','--target=wasm32','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(eco),'-ffreestanding','-fno-builtin','-nostdlib','-I'+d,str(xeno/'habitat_takes.c'),str(xeno/'xeno.c'),str(eco/'ecophon.c'),'-Wl,--no-entry','-Wl,--export-memory',*['-Wl,--export='+n for n in EXPORTS],'-o',str(wasm)],check=True)
        data = wasm.read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        if digest != EXPECTED:
            raise RuntimeError('Frozen engine identity mismatch: '+digest)
        with output.open('xb') as f:
            f.write(data)
    print('Exact Habitat Takes WASM:', digest)

if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: python habitat_rebuild.py NEW.wasm')
    here = Path(__file__).resolve().parent
    xeno = here if (here/'habitat_takes.c').is_file() else here/'source/xeno'
    eco = here.parent/'ecophon' if xeno == here else here/'source/eco'
    build(xeno, eco, sys.argv[1])
