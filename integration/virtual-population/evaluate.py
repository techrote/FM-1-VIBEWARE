#!/usr/bin/env python3
"""Offline Linux x86-64 evaluator for the pinned population companion pair."""
import argparse, hashlib, html, importlib.util, json, platform, subprocess, tempfile, zipfile
from pathlib import Path
PINS = {
    'ui': 'f31ad14eb4c29bf5a07c2666aebddf1a1b2ae2351a63e90f56156d09df64d782',
    'host': '1f06428a6834d4cf23ad2e844eececaa7a3b900be98a722f95ff39cc746c8fd8',
    'target': '0d14a439567d3a843f932f763acb190a63a086d3d2dfa9e38b50eca7229986f2',
}
def check(ok, message):
    if not ok:
        raise RuntimeError(message)
def sha(data):
    return hashlib.sha256(data).hexdigest()
def unpack(archive, dest, kind):
    check(sha(archive.read_bytes()) == PINS[kind], 'wrong '+kind+' archive SHA256')
    with zipfile.ZipFile(archive) as z:
        check(z.testzip() is None, 'bad '+kind+' CRC')
        z.extractall(dest)  # only after exact trusted archive identity
    if kind != 'target':
        for line in (dest/'SHA256SUMS').read_text().splitlines():
            digest, path = line.split(None, 1)
            check(sha((dest/path).read_bytes()) == digest, 'wrong payload '+path)
def main():
    p = argparse.ArgumentParser(description=__doc__)
    for kind in PINS:
        p.add_argument('--'+kind, required=True, type=Path)
    p.add_argument('--out', required=True, type=Path)
    args = p.parse_args()
    check(platform.system() == 'Linux' and platform.machine() == 'x86_64', 'Linux x86-64 required; Windows use WSL2 (not qualified here)')
    out = args.out.resolve()
    check(not out.exists(), 'output must not exist')
    with tempfile.TemporaryDirectory(prefix='vibeware pair ') as tmp:
        root = Path(tmp)
        for kind in PINS:
            unpack(getattr(args, kind).resolve(), root/kind, kind)
        src = root/'ui/source'
        manifest = json.loads((root/'ui/source-manifest.json').read_text())
        check(manifest['source_commit'] == '2f8c39785d20c2e33597dfe98d84bb9e7012f864', 'wrong UI commit')
        for item in manifest['files']:
            data = (src/item['path']).read_bytes()
            blob = hashlib.sha1(('blob '+str(len(data))+'\0').encode()+data).hexdigest()
            check(len(data) == item['bytes'] and sha(data) == item['sha256'] and blob == item['git_blob'], 'wrong source '+item['path'])
        usb = root/'host/cydaux-population-usb'
        usb.chmod(0o700)
        check((src/'tools/population_virtual_usb.rs').read_bytes() == (root/'host/adapter.rs').read_bytes(), 'host source mismatch')
        spec = importlib.util.spec_from_file_location('pinned_witness', src/'tools/population_virtual_usb.py')
        witness = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(witness)
        images = witness.extract(args.target.resolve(), root)
        controller = root/'controller'
        subprocess.run(['g++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fsanitize-undefined-trap-on-error','-I'+str(src/'include'),*[str(src/name) for name in ('src/companion.cpp','src/ui.cpp','src/profiles.cpp','tools/population_virtual_controller.cpp')],'-o',str(controller)], check=True)
        out.mkdir(parents=True, exist_ok=False)
        for name,image in images.items():
            witness.exercise(controller, usb, image, name, out)
        sections = []
        labels = ['Initial speech','Panic','Expired session','Fresh speech','Final panic']
        for name in images:
            trace = json.loads((out/(name+'-exchanges.json')).read_text())
            captures = [x['capture'] for x in trace if 'capture' in x]
            check(len(captures) == len(labels), 'unexpected capture count')
            check(captures[0]['nonzero_samples'] > 256 and captures[3]['nonzero_samples'] > 256, 'missing speech')
            check(captures[2]['nonzero_samples'] == 0 and captures[1]['tail_nonzero_samples'] == 0 and captures[4]['tail_nonzero_samples'] == 0, 'unexpected silence failure')
            rows = ''.join(f'<p>{label} — {cap["nonzero_samples"]} nonzero samples<br><audio controls preload="none" src="{name}/{html.escape(cap["file"], quote=True)}"></audio></p>' for label,cap in zip(labels,captures))
            sections.append(f'<section><h2>{name}</h2>{rows}</section>')
        (out/'listen.html').write_text('<!doctype html><meta charset="utf-8"><title>Virtual companion audition</title><style>body{max-width:800px;margin:2em auto;font:16px system-ui;padding:1em}section{border-top:1px solid #888}audio{max-width:100%}</style><h1>Virtual companion audition</h1><p>Actual emulator PCM. Scripted touch/control witness; not physical hardware or a live UI. Author replay, not independent qualification.</p>'+''.join(sections),encoding='utf-8')
        (out/'receipt.json').write_text(json.dumps({'archive_sha256':PINS,'source_commit':manifest['source_commit'],'source_files':len(manifest['files']),'compiler':subprocess.check_output(['g++','--version'],text=True).splitlines()[0],'scope':'author replay using immutable independently qualified inputs; no physical or release claim'},indent=2)+'\n')
    print('PASS:',out/'listen.html')
if __name__ == '__main__':
    main()
