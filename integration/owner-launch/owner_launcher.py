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


SPEECH_ARCHIVE = 'VIBEWARE-original-speech-score.zip'
SPEECH_OUTER = '65fcd9241dd19813730d7b053efccd18df7f6c128c81290d42734f55d5925196'
SPEECH_INNER = '64ea7b53decaba757a0f291074428813998b3c1e9f930a05a4a0f1ab32e53a46'
SPEECH_MANIFEST = 'f73c40a25fc880339cbf6b52d169fce759a945ac849d8b80b5e4d17582cbf245'
SPEECH_HEAD = '51f1fe2dc02f65a6f6b94873cdc5eaaac09df28e'


def verify_speech(root):
    root = Path(root)
    if root.is_symlink() or not root.is_dir() or root.resolve().parent != root.parent.resolve():
        raise ValueError('Speech package missing or redirected')
    root = root.resolve(strict=True)
    manifest = root/'manifest.json'
    if sha(manifest) != SPEECH_MANIFEST:
        raise ValueError('Expected exact #83 speech score manifest')
    expected = json.loads(manifest.read_text(encoding='utf-8'))['files']
    actual = {p.relative_to(root).as_posix(): sha(p) for p in root.rglob('*')
              if p.is_file() and p != manifest and not p.is_symlink() and p.resolve().is_relative_to(root)}
    if actual != expected or any(p.is_symlink() for p in root.rglob('*')):
        raise ValueError('Speech score payload mismatch')
    return root


def install_speech(archive, root):
    import io
    root = verify(root)
    destination = root/'speech-score'
    data = Path(archive).read_bytes()
    if hashlib.sha256(data).hexdigest() != SPEECH_OUTER:
        raise ValueError('Wrong speech score outer archive')
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        if z.namelist() != ['VIBEWARE-private-speech-score-Windows.zip']:
            raise ValueError('Unexpected speech artifact contents')
        data = z.read(z.namelist()[0])
    if hashlib.sha256(data).hexdigest() != SPEECH_INNER:
        raise ValueError('Wrong speech score inner archive')
    destination.mkdir()  # Never replace an existing installation.
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            z.extractall(destination)
        return verify_speech(destination)
    except BaseException:
        shutil.rmtree(destination)
        raise


def render_speech_take(root, score, *, native_test_package=None):
    import tempfile
    root = verify(root)
    package = verify_speech(root/'speech-score')
    if not score.strip() or len(score.encode('utf-8')) > 32768:
        raise ValueError('Expected nonempty score of at most 32 KiB')
    if native_test_package is None and os.name != 'nt':
        raise RuntimeError('Native Windows speech score requires Windows')
    # Only the local test calls this override, using a rebuilt scratch package.
    runner = Path(native_test_package).resolve(strict=True) if native_test_package else package
    takes = root/'compositions'
    take = Path(tempfile.mkdtemp(prefix='speech-', dir=takes))
    try:
        source = take/'score.json'; source.write_text(score, encoding='utf-8', newline='\n')
        wav = take/'performance.wav'
        cp = subprocess.run([sys.executable, '-B', str(runner/'score_package.py'), 'score', str(source), str(wav)],
                            cwd=take, capture_output=True, text=True, timeout=250, check=False)
        if cp.returncode:
            raise RuntimeError(cp.stderr.strip()[:2000] or f'Renderer exit {cp.returncode}')
        receipt = json.loads(cp.stdout)
        verify_speech(package)
        verify(root)
        (take/'receipt.json').write_text(json.dumps({'source_head': SPEECH_HEAD,
            'execution': 'Linux rebuilt test package' if native_test_package else 'Windows packaged renderer',
            'score_sha256': sha(source), 'wav_sha256': sha(wav), 'renderer_receipt': receipt}, indent=2)+'\n', encoding='utf-8')
        return take, receipt
    except BaseException:
        shutil.rmtree(take)
        raise


def save_speech_draft(root, score):
    """Save unfinished UTF-8 text outside immutable packages, without synthesis."""
    import tempfile
    root = verify(root)
    verify_speech(root/'speech-score')
    data = score.encode('utf-8')
    if not score.strip() or len(data) > 32768:
        raise ValueError('Expected nonempty draft of at most 32 KiB')
    fd, name = tempfile.mkstemp(prefix='speech-draft-', suffix='.json', dir=root/'compositions')
    path = Path(name)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
        return path
    except BaseException:
        path.unlink(missing_ok=True)
        raise



def reopen_speech_take(root, receipt_path):
    """Reopen a completed local take without rendering or modifying the editor."""
    root = verify(root)
    verify_speech(root/'speech-score')
    compositions = root/'compositions'
    receipt_path = Path(receipt_path)
    take = receipt_path.parent
    if (receipt_path.name != 'receipt.json' or not take.name.startswith('speech-')
            or take.is_symlink() or take.resolve().parent != compositions.resolve()
            or receipt_path.is_symlink() or not receipt_path.is_file()):
        raise ValueError('Choose a completed speech take receipt in compositions')
    source, wav = take/'score.json', take/'performance.wav'
    for p, limit in ((receipt_path, 262144), (source, 32768), (wav, 16777216)):
        if p.is_symlink() or not p.is_file() or p.stat().st_size > limit:
            raise ValueError(f'Missing, redirected or oversized take file: {p.name}')
    receipt = json.loads(receipt_path.read_text(encoding='utf-8'))
    if (not isinstance(receipt, dict) or receipt.get('source_head') != SPEECH_HEAD
            or receipt.get('execution') != 'Windows packaged renderer'
            or receipt.get('score_sha256') != sha(source)
            or receipt.get('wav_sha256') != sha(wav)):
        raise ValueError('Take receipt or payload mismatch')
    return take.resolve(), receipt


def speech_gui(root):
    import concurrent.futures
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    root = verify(root); package = verify_speech(root/'speech-score')
    app = tk.Tk(); app.title('VIBEWARE / Speech Composition'); app.geometry('880x690')
    frame = ttk.Frame(app, padding=12); frame.pack(fill='both', expand=True)
    ttk.Label(frame, text='Chimeravox / Semantic Herald — offline speech score', font=('TkDefaultFont', 14, 'bold')).pack(anchor='w')
    ttk.Label(frame, text='Edit JSON cues: text, phonemes or Herald style; 1–32 cues, up to 120 seconds.').pack(anchor='w')
    bar = ttk.Frame(frame); bar.pack(fill='x', pady=8)
    editor = tk.Text(frame, font=('Consolas', 11), undo=True, wrap='word'); editor.pack(fill='both', expand=True)
    status = tk.StringVar(value='Ready — each render creates a new external take.'); ttk.Label(frame, textvariable=status, wraplength=820).pack(anchor='w')
    latest = [None]; pending = [None]; pool = concurrent.futures.ThreadPoolExecutor(max_workers=1)
    def replace(text):
        if editor.edit_modified() and not messagebox.askyesno('Replace score?', 'Discard unsaved changes?'): return
        editor.delete('1.0', 'end'); editor.insert('1.0', text); editor.edit_modified(False)
    def example(name): replace((package/'scores'/name).read_text(encoding='utf-8'))
    def open_score():
        name = filedialog.askopenfilename(initialdir=root/'compositions', filetypes=[('JSON score','*.json')])
        if not name: return
        try:
            p = Path(name)
            if p.stat().st_size > 32768: raise ValueError('Score exceeds 32 KiB')
            replace(p.read_bytes().decode('utf-8'))
        except Exception as e: messagebox.showerror('Open failed', str(e))
    def save_draft():
        try:
            path = save_speech_draft(root, editor.get('1.0','end-1c'))
            editor.edit_modified(False)
            status.set(f'Draft saved (not rendered): {path}')
        except Exception as e:
            messagebox.showerror('Save draft failed', str(e))
    def done():
        if not pending[0].done(): app.after(100, done); return
        try:
            take, receipt = pending[0].result(); latest[0] = take
            status.set(f"Rendered {receipt['frames']/24000:.2f}s: {take}")
        except Exception as e: status.set('Render refused; editor retained.'); messagebox.showerror('Render failed', str(e))
        finally: pending[0] = None; button.config(state='normal')
    def render():
        if pending[0] is not None: return
        pending[0] = pool.submit(render_speech_take, root, editor.get('1.0','end-1c'))
        button.config(state='disabled'); status.set('Rendering actual native speech engine…'); done()
    def previous_take():
        name = filedialog.askopenfilename(initialdir=root/'compositions', filetypes=[('Take receipt','receipt.json')])
        if not name: return
        try:
            take, _ = reopen_speech_take(root, name)
            latest[0] = take
            status.set(f'Selected previous take: {take.name} — editor unchanged.')
        except Exception as e:
            messagebox.showerror('Open take failed', str(e))
    def edit_take():
        if latest[0] is None:
            messagebox.showinfo('No take selected', 'Render or open a completed take first.')
            return
        try:
            take, _ = reopen_speech_take(root, latest[0]/'receipt.json')
            replace((take/'score.json').read_bytes().decode('utf-8'))
        except Exception as e:
            messagebox.showerror('Edit take failed', str(e))
    def play():
        if latest[0] is not None and os.name == 'nt':
            try:
                take, _ = reopen_speech_take(root, latest[0]/'receipt.json')
                os.startfile(str(take/'performance.wav'))
            except Exception as e:
                messagebox.showerror('Playback refused', str(e))
    def guide():
        if os.name == 'nt': os.startfile(str(package/'START-HERE.md'))
    ttk.Button(bar, text='Example', command=lambda: example('example.json')).pack(side='left')
    ttk.Button(bar, text='Timed rests', command=lambda: example('alternating-rests.json')).pack(side='left')
    ttk.Button(bar, text='Open score', command=open_score).pack(side='left')
    ttk.Button(bar, text='Save draft', command=save_draft).pack(side='left')
    ttk.Button(bar, text='Guide', command=guide).pack(side='left')
    button = ttk.Button(bar, text='Render new take', command=render); button.pack(side='left')
    take_bar = ttk.Frame(frame); take_bar.pack(fill='x', pady=4)
    ttk.Button(take_bar, text='Open previous take', command=previous_take).pack(side='left')
    ttk.Button(take_bar, text='Play selected take', command=play).pack(side='left')
    ttk.Button(take_bar, text='Edit selected score', command=edit_take).pack(side='left')
    def close():
        if pending[0] is not None: messagebox.showinfo('Rendering', 'Wait for the current render to finish.'); return
        if editor.edit_modified() and not messagebox.askyesno('Close?', 'Close with unsaved changes?'): return
        pool.shutdown(wait=False); app.destroy()
    app.protocol('WM_DELETE_WINDOW', close); example('example.json'); app.mainloop()


def command(root, action):
    root = verify(root)
    if action == 'speech':
        verify_speech(root/'speech-score')
        return [sys.executable, '-B', str(Path(__file__).resolve()), str(root), '--speech-editor']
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
    if (root/'speech-score').exists():
        ttk.Button(frame, text='Open Speech Composition', command=lambda: launch('speech')).pack(anchor='w', pady=(0, 10))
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
    p.add_argument('--speech-archive', type=Path, help='Optional original #83 outer artifact ZIP')
    p.add_argument('--speech-editor', action='store_true', help=argparse.SUPPRESS)
    a = p.parse_args()
    root = a.root or Path(__file__).resolve().parent/'VIBEWARE installed'
    if a.install is not None:
        root = install(a.install, root)
    elif a.root is None and not root.exists():
        root = install(Path(__file__).resolve().parent, root)
    else:
        root = verify(root)
    speech_archive = a.speech_archive or Path(__file__).resolve().parent/SPEECH_ARCHIVE
    if (root/'speech-score').exists():
        verify_speech(root/'speech-score')
    elif a.speech_archive is not None or (a.root is None and speech_archive.is_file()):
        install_speech(speech_archive, root)
    if a.verify:
        print('Verified #107 collection and #111 workspace:', root)
        if (root/'speech-score').exists(): print('Verified optional #83 speech score:', root/'speech-score')
    elif a.speech_editor:
        speech_gui(root)
    else:
        gui(root)


if __name__ == '__main__':
    main()
