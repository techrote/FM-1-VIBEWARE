"""VIBEWARE private desktop launcher; immutable #107 + #111, no hardware access."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

ARCHIVES = {
    'collection': ('VIBEWARE-Lattice-Edition-Windows.zip', '06221b90cf5065c8b1b68d13e4abefdbc88a582bd3c9767c2095c20c556fdb0a'),
    'workspace': ('VIBEWARE-Score-Workspace-receipt-corrected.zip', '0236ed7d4140c38db3a5d3f3a6ce7643e453bee0633e4d75bf82390be0e9386a'),
}
MANIFEST = 'd7f2f24918f3f8724f8e682945725f371efbee08311471f2606e968dfd698c84'
SIDECAR = {
    'score_workspace.py': 'd79d317126620944ce81dcbe39bfab770a62b966a2498cc09480e025c50cba67',
    'test_score_workspace.py': '5f0d5d97e14efea60b124f76a0387f9d208884a647c70eff12c5c819d5594c8f',
    'receipt.json': 'ed3d8a32cfdfd30dc1cb7a922dcf2564c875fbb67cb75d74a373f0e243647878',
    'START-HERE.txt': '3c66146497920f6255cc9802b7c755af3b3a43d11fdb37126c0206a0f922a3ff',
}
LIVE = {'Xenoresonator': 'xenoresonator', 'Ecophon': 'ecophon', 'Chronomorph': 'chronomorph', 'Grimoire / Orbit Gate': 'grimoire'}
SPEECH = {'Voxform': 'voxform-intelligible.wav', 'Glossolalia': 'glossolalia-generated.wav', 'Chimeravox': 'chimera-2.wav', 'Semantic Herald': 'herald-0.wav'}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(root):
    root = Path(root).resolve(strict=True)
    collection = root / 'collection'
    manifest = collection / 'manifest.json'
    if sha(manifest) != MANIFEST:
        raise ValueError('Collection manifest mismatch')
    files = json.loads(manifest.read_text(encoding='utf-8'))['files']
    for folder, expected in [(collection, {**files, 'manifest.json': MANIFEST}), (root/'workspace', SIDECAR)]:
        if folder.is_symlink() or not folder.resolve().is_relative_to(root):
            raise ValueError('Package directory redirected')
        actual = {p.relative_to(folder).as_posix() for p in folder.rglob('*') if p.is_file()}
        if actual != set(expected):
            raise ValueError(f'Unexpected or missing files in {folder.name}')
        for name, digest in expected.items():
            p = folder/name
            if not p.resolve().is_relative_to(folder) or sha(p) != digest:
                raise ValueError(f'Payload mismatch: {name}')
    compositions = root/'compositions'
    if compositions.is_symlink() or not compositions.resolve().is_relative_to(root) or not compositions.is_dir():
        raise ValueError('Composition directory missing or redirected')
    return root


def install(archives, destination):
    archives = Path(archives).resolve(strict=True)
    destination = Path(destination).absolute()
    if destination.exists() or destination.is_symlink():
        raise FileExistsError('Choose a new installation directory; existing files are never replaced')
    destination.parent.mkdir(parents=True, exist_ok=True)
    for name, digest in ARCHIVES.values():
        if sha(archives/name) != digest:
            raise ValueError(f'Archive mismatch: {name}')
    destination.mkdir()  # Exclusive reservation; never overwrite an existing tree.
    try:
        for folder, (name, digest) in ARCHIVES.items():
            data = (archives/name).read_bytes()
            if hashlib.sha256(data).hexdigest() != digest:
                raise ValueError(f'Archive changed: {name}')
            import io
            target = destination/folder
            target.mkdir()
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                z.extractall(target)  # Only exact authenticated, fixed archives admitted.
        (destination/'compositions').mkdir()
        return verify(destination)
    except BaseException:
        shutil.rmtree(destination)
        raise


def command(root, action):
    root = verify(root)
    if action == 'score':
        return [sys.executable, '-B', str(root/'workspace/score_workspace.py'), str(root/'collection'), str(root/'compositions')]
    if action in LIVE.values():
        return [sys.executable, '-B', str(root/'collection/launch.py'), action]
    raise ValueError('Unknown action')


def gui(root):
    import tkinter as tk
    from tkinter import ttk, messagebox
    root = verify(root)
    app = tk.Tk()
    app.title('VIBEWARE | Private desktop collection')
    frame = ttk.Frame(app, padding=18); frame.pack(fill='both', expand=True)
    ttk.Label(frame, text='VIBEWARE / Lattice Edition', font=('TkDefaultFont', 17, 'bold')).pack(anchor='w')
    ttk.Label(frame, text='Four live instruments, four speech auditions, four score workshops').pack(anchor='w', pady=(0, 12))
    status = tk.StringVar(value='Verified #107 + #111. Windows runtime only; no hardware access.')
    active = [None]
    def launch(action):
        try:
            if os.name != 'nt':
                raise RuntimeError('Native Windows package cannot execute on this host')
            if active[0] and active[0].poll() is None:
                raise RuntimeError('Close the running instrument or score workspace first')
            args = command(root, action)
            active[0] = subprocess.Popen(args, cwd=root, creationflags=subprocess.CREATE_NEW_CONSOLE)
            status.set('Running: '+action+' — close its window or press Ctrl+C in its console.')
        except Exception as e:
            messagebox.showerror('Launch refused', str(e))
    def play(name):
        try:
            verify(root)
            if os.name != 'nt':
                raise RuntimeError('Windows file association required')
            os.startfile(str(root/'collection/speech/gallery'/name))
        except Exception as e:
            messagebox.showerror('Audition refused', str(e))
    for heading, entries, fn in [('Live instruments', LIVE, launch), ('Recorded speech specimens', SPEECH, play)]:
        ttk.Label(frame, text=heading, font=('TkDefaultFont', 11, 'bold')).pack(anchor='w', pady=(10, 3))
        row = ttk.Frame(frame); row.pack(fill='x')
        for label, action in entries.items():
            ttk.Button(row, text=label, command=lambda a=action, f=fn: f(a)).pack(side='left', padx=(0, 5))
    ttk.Button(frame, text='Open four-workshop Score Workspace', command=lambda: launch('score')).pack(anchor='w', pady=15)
    ttk.Label(frame, textvariable=status, wraplength=620).pack(anchor='w')
    def close():
        if active[0] and active[0].poll() is None:
            messagebox.showinfo('Instrument running', 'Close the child window first.'); return
        app.destroy()
    app.protocol('WM_DELETE_WINDOW', close)
    app.mainloop()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root', nargs='?', type=Path)
    p.add_argument('--install', type=Path, metavar='ARCHIVE_DIRECTORY')
    p.add_argument('--verify', action='store_true')
    a = p.parse_args()
    root = a.root or Path(__file__).resolve().parent/'VIBEWARE installed'
    if a.install is not None:
        root = install(a.install, root)
    elif a.root is None and not root.exists():
        root = install(Path(__file__).resolve().parent, root)
    else:
        root = verify(root)
    if a.verify:
        print('Verified #107 collection and #111 workspace:', root)
    else:
        gui(root)


if __name__ == '__main__':
    main()
