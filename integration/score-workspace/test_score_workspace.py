"""Actual native integration test: Windows package or Linux source rebuild; no GUI claim."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile
from score_workspace import (verify_collection, external_workspace, render_score,
                             WORKSHOPS, sha)

ARCHIVE_SHA = '06221b90cf5065c8b1b68d13e4abefdbc88a582bd3c9767c2095c20c556fdb0a'


def test(archive):
    assert sha(archive) == ARCHIVE_SHA
    with tempfile.TemporaryDirectory(prefix='VIBEWARE test ') as tmp:
        tmp = Path(tmp); root = tmp/'Frozen package'; root.mkdir()
        with zipfile.ZipFile(archive) as z: z.extractall(root)
        root, manifest = verify_collection(root)
        workspace = tmp/'My compositions'; build = tmp/'Native build'; build.mkdir()
        receipts = []
        for kind, (_, exe, example, reference) in WORKSHOPS.items():
            folder = root/kind
            files = ['ecophon.c','habitat_score.c'] if kind == 'habitat' else ['xeno.c', {'ensemble':'ensemble_score.c','keys':'keys_score.c','lattice':'bridge_score.c'}[kind]]
            native = None
            if os.name != 'nt':
                native = build/exe
                subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-fsanitize=undefined','-fno-sanitize-recover=undefined', *[str(folder/f) for f in files],'-o',str(native)],check=True)
            text = (folder/example).read_text(encoding='utf-8')
            run, outputs = render_score(root, manifest, workspace, kind, text, compare=kind=='lattice', native_test_exe=native)
            expected = {'hard':'hard.wav','smooth':'smooth.wav','coupled':'lattice.wav'} if kind=='lattice' else {'performance': reference}
            for o in outputs:
                assert o['sha256'] == sha(folder/expected[Path(o['file']).stem]), (kind,o)
            if kind=='habitat':
                assert (run/'performance.csv').read_text().splitlines() == (folder/'migratory-seasons.csv').read_text().splitlines()
            receipts.append({'kind':kind,'outputs':outputs})
            # Change the initial seed, keeping the original event score and syntax.
            lines = text.splitlines()
            for i,line in enumerate(lines):
                if line.strip() and not line.lstrip().startswith('#'):
                    cols = line.split(); cols[0] = str(int(cols[0])+1); lines[i] = ' '.join(cols); break
            changed = '\n'.join(lines)+'\n'
            modified, oo = render_score(root,manifest,workspace,kind,changed,native_test_exe=native)
            assert modified != run
            assert sha(modified/'score.txt') != sha(run/'score.txt')
            assert oo[0]['sha256'] != outputs[-1]['sha256'], (kind,'seed did not affect PCM')
            before = set(workspace.iterdir())
            try: render_score(root,manifest,workspace,kind,'invalid score',native_test_exe=native)
            except RuntimeError: pass
            else: raise AssertionError('invalid input accepted')
            assert set(workspace.iterdir()) == before
        for bad in [root, root/'scores', tmp]:
            try: external_workspace(root,bad)
            except ValueError: pass
            else: raise AssertionError('unsafe workspace accepted')
        # Confirm native invocation refuses modified packaged executable, even in test mode.
        p = root/'lattice/bridge-score.exe'; data = p.read_bytes(); p.write_bytes(data+b'x')
        try:
            try: render_score(root,manifest,workspace,'lattice',text,native_test_exe=native)
            except ValueError: pass
            else: raise AssertionError('modified executable accepted')
        finally: p.write_bytes(data)
        verify_collection(root)
        assert sha(archive)==ARCHIVE_SHA
        print(json.dumps({'archive':ARCHIVE_SHA,'results':receipts,'edited_scores':4,'malformed_refusals':4,'unsafe_workspace_refusals':3,'modified_executable_refusal':True,'frozen_manifest_preserved':True,'execution':'Windows packaged renderer' if os.name=='nt' else 'Linux GCC strict UBSan','windows_gui':'NOT RUN'},indent=2))

if __name__=='__main__': test(Path(sys.argv[1]))
