"""Private VIBEWARE #107 score workspace. Does not modify the collection."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import wave

HEAD = 'a9574510a7d121951f95d3f77bb767ffe3b469a1'
MANIFEST_SHA = 'd7f2f24918f3f8724f8e682945725f371efbee08311471f2606e968dfd698c84'
WORKSHOPS = {
    'habitat': ('Habitat Score', 'habitat-score', 'habitat_score_example.txt', 'migratory-seasons.wav'),
    'ensemble': ('Resonant Ensemble', 'ensemble-score', 'ensemble_score_example.txt', 'obsidian-choir.wav'),
    'keys': ('Resonant Keys', 'keys-score', 'keys_score_example.txt', 'pedal.wav'),
    'lattice': ('Sympathetic Lattice', 'bridge-score', 'bridge_score_example.txt', 'lattice.wav'),
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_collection(root):
    root = Path(root).resolve(strict=True)
    manifest = root / 'manifest.json'
    if sha(manifest) != MANIFEST_SHA:
        raise ValueError('Expected exact Lattice Edition #107 manifest; no other edition is admitted.')
    expected = json.loads(manifest.read_text(encoding='utf-8'))['files']
    for name, digest in expected.items():
        p = root / name
        if not p.resolve().is_relative_to(root) or not p.is_file() or sha(p) != digest:
            raise ValueError(f'Collection payload mismatch: {name}')
    actual = {p.relative_to(root).as_posix() for p in root.rglob('*')
              if p.is_file() and p != manifest and '__pycache__' not in p.parts}
    if actual != set(expected):
        raise ValueError('Unexpected collection files. Use a fresh extraction, not a composition folder.')
    return root, expected


def external_workspace(root, workspace):
    workspace = Path(workspace).resolve()
    if workspace.is_relative_to(root) or root.is_relative_to(workspace):
        raise ValueError('Choose a separate workspace, not the collection or its parent.')
    workspace.mkdir(parents=True, exist_ok=True)
    return workspace


def variants(kind, compare, smooth, coupling):
    if kind == 'lattice':
        if not 0 <= coupling <= 127 or smooth not in (0, 1):
            raise ValueError('Coupling must be 0..127 and smoothing 0 or 1.')
        if compare:
            return [('hard', ['256', '0', '0']), ('smooth', ['256', '1', '0']),
                    ('coupled', ['256', '1', str(coupling)])]
        return [('performance', ['256', str(smooth), str(coupling)])]
    if compare:
        raise ValueError('Matched three-mode comparison is available for Lattice only.')
    return [('performance', [] if kind == 'habitat' else ['256'])]


def render_score(root, manifest, workspace, kind, score, *, compare=False, smooth=1,
                 coupling=127, native_test_exe=None):
    """The override is used only by the native integration test, never by the owner UI/CLI."""
    if kind not in WORKSHOPS:
        raise ValueError('Unknown workshop')
    spec = variants(kind, compare, smooth, coupling)
    if not score.strip() or len(score.encode('utf-8')) > 262144:
        raise ValueError('Score is empty or exceeds 256 KiB.')
    exe = root / kind / (WORKSHOPS[kind][1] + '.exe')
    if sha(exe) != manifest[exe.relative_to(root).as_posix()]:
        raise ValueError('Renderer changed after package verification.')
    if native_test_exe is None and os.name != 'nt':
        raise RuntimeError('This collection contains Windows executables; Windows is required for rendering.')
    command = Path(native_test_exe).resolve(strict=True) if native_test_exe else exe
    workspace = external_workspace(root, workspace)
    run = Path(tempfile.mkdtemp(prefix=kind + '-', dir=workspace))
    try:
        score_path = run / 'score.txt'
        score_path.write_text(score, encoding='utf-8', newline='\n')
        outputs = []
        for stem, args in spec:
            out = run / (stem + '.wav')
            cp = subprocess.run([str(command), str(score_path), str(out), *args],
                                cwd=run, capture_output=True, timeout=120, check=False)
            if cp.returncode:
                raise RuntimeError(f'{stem}: renderer exit {cp.returncode}: ' +
                                   cp.stderr.decode('utf-8', errors='replace').strip()[:2000])
            with wave.open(str(out), 'rb') as w:
                frames, rate, channels, width = w.getnframes(), w.getframerate(), w.getnchannels(), w.getsampwidth()
                if not frames or width != 2 or channels != 1 or len(w.readframes(frames)) != frames * channels * width:
                    raise RuntimeError('Incomplete or unexpected PCM output')
            (run / (stem + ('.csv' if kind == 'habitat' else '.log'))).write_bytes(cp.stdout)
            outputs.append({'file': out.name, 'frames': frames, 'rate': rate,
                            'sha256': sha(out), 'duration_seconds': frames / rate,
                            'renderer_args': args,
                            'applied_lattice': {'smoothing': int(args[1]), 'coupling': int(args[2])}
                            if kind == 'lattice' else None})
        receipt = {'collection_head': HEAD, 'workshop': kind, 'score_sha256': sha(score_path),
                   'renderer_sha256': sha(command), 'execution': 'Linux native test' if native_test_exe else 'Windows packaged renderer',
                   'receipt_schema': 2, 'compare': compare,
                   'requested_lattice': {'smoothing': smooth, 'coupling': coupling}
                   if kind == 'lattice' else None, 'outputs': outputs}
        (run / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n', encoding='utf-8')
        return run, outputs
    except BaseException:
        shutil.rmtree(run)
        raise


def gui(root, manifest, workspace):
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    if os.name != 'nt':
        raise RuntimeError('The owner GUI targets Windows #107.')
    app = tk.Tk(); app.title('VIBEWARE — Score Workspace'); app.geometry('920x730')
    app.minsize(740, 560)
    main = ttk.Frame(app, padding=12); main.pack(fill='both', expand=True)
    ttk.Label(main, text='VIBEWARE / Score Workspace', font=('Segoe UI', 19, 'bold')).pack(anchor='w')
    ttk.Label(main, text=f'Frozen Lattice Edition #107 · output: {workspace}', wraplength=850).pack(anchor='w', pady=(0, 8))
    top = ttk.Frame(main); top.pack(fill='x')
    kind = tk.StringVar(value='habitat'); chooser = ttk.Combobox(top, textvariable=kind, values=list(WORKSHOPS), state='readonly', width=15); chooser.pack(side='left')
    smooth = tk.IntVar(value=1); coupling = tk.IntVar(value=127); compare = tk.BooleanVar(value=True)
    settings = ttk.Frame(main); settings.pack(fill='x', pady=5)
    ttk.Checkbutton(settings, text='Smooth (single Lattice take only)', variable=smooth).pack(side='left')
    ttk.Label(settings, text='Coupling').pack(side='left', padx=(12, 2))
    ttk.Spinbox(settings, from_=0, to=127, textvariable=coupling, width=5).pack(side='left')
    ttk.Checkbutton(settings, text='Render matched hard / smooth / coupled', variable=compare).pack(side='left', padx=12)
    editor = tk.Text(main, font=('Consolas', 11), undo=True, wrap='none', height=18); editor.pack(fill='both', expand=True, pady=6)
    status = tk.StringVar(value='Ready'); ttk.Label(main, textvariable=status, wraplength=850).pack(anchor='w')
    resultbox = tk.Listbox(main, height=4); resultbox.pack(fill='x', pady=5)
    latest = []; pool = concurrent.futures.ThreadPoolExecutor(max_workers=1); busy = False
    def load_example():
        if editor.edit_modified() and not messagebox.askyesno('Replace score?', 'Discard unsaved editor changes?'):
            return False
        editor.delete('1.0','end'); editor.insert('1.0',(root/kind.get()/WORKSHOPS[kind.get()][2]).read_text(encoding='utf-8')); editor.edit_modified(False)
        return True
    current = ['habitat']
    def select(_event):
        if load_example(): current[0] = kind.get()
        else: kind.set(current[0])
    chooser.bind('<<ComboboxSelected>>', select)
    def open_score():
        p = filedialog.askopenfilename(initialdir=workspace, filetypes=[('Text scores','*.txt'),('All files','*')])
        if not p: return
        if editor.edit_modified() and not messagebox.askyesno('Replace score?', 'Discard unsaved editor changes?'): return
        try:
            p = Path(p)
            if p.stat().st_size > 262144: raise ValueError('Score exceeds 256 KiB.')
            data = p.read_text(encoding='utf-8')
            editor.delete('1.0','end'); editor.insert('1.0', data); editor.edit_modified(False)
        except Exception as e: messagebox.showerror('Open failed', str(e))
    def save_score():
        p = filedialog.asksaveasfilename(initialdir=workspace, defaultextension='.txt', filetypes=[('Text scores','*.txt')])
        if not p: return
        try:
            path = Path(p).resolve()
            if not path.is_relative_to(workspace): raise ValueError('Save only within the external workspace.')
            with path.open('x', encoding='utf-8', newline='\n') as f: f.write(editor.get('1.0','end-1c'))
            editor.edit_modified(False); status.set(f'Saved {path}')
        except Exception as e: messagebox.showerror('Save failed', str(e))
    ttk.Button(top, text='Example', command=load_example).pack(side='left', padx=4)
    ttk.Button(top, text='Open score', command=open_score).pack(side='left')
    ttk.Button(top, text='Save new score', command=save_score).pack(side='left', padx=4)
    ttk.Button(top, text='Syntax guide', command=lambda: os.startfile(str(root/kind.get()/'START-HERE.txt'))).pack(side='left', padx=4)
    ttk.Button(top, text='Reference WAV', command=lambda: os.startfile(str(root/kind.get()/WORKSHOPS[kind.get()][3]))).pack(side='left')
    def finish(future):
        nonlocal busy
        if not future.done(): app.after(100, lambda: finish(future)); return
        busy = False; button.config(state='normal'); chooser.config(state='readonly')
        try:
            run, outputs = future.result(); latest[:] = [run / o['file'] for o in outputs]; resultbox.delete(0,'end')
            for o in outputs: resultbox.insert('end', f"{o['file']} — {o['duration_seconds']:.2f} seconds")
            status.set(f'Rendered {len(outputs)} file(s): {run}')
        except Exception as e: status.set('Render failed; editor retained.'); messagebox.showerror('Render failed', str(e))
    def render():
        nonlocal busy
        try:
            k = kind.get(); data = editor.get('1.0','end-1c'); c = coupling.get() if k == 'lattice' else 127
            sm = smooth.get() if k == 'lattice' else 1; cmp = compare.get() if k == 'lattice' else False
            future = pool.submit(render_score, root, manifest, workspace, k, data, compare=cmp, smooth=sm, coupling=c)
            busy = True; button.config(state='disabled'); chooser.config(state='disabled'); status.set('Rendering actual native engine…'); finish(future)
        except Exception as e: messagebox.showerror('Render failed', str(e))
    bottom = ttk.Frame(main); bottom.pack(fill='x')
    button = ttk.Button(bottom, text='Render new take', command=render); button.pack(side='left')
    def play():
        sel = resultbox.curselection()
        if sel: os.startfile(str(latest[sel[0]]))
    ttk.Button(bottom, text='Play selected WAV', command=play).pack(side='left', padx=6)
    ttk.Button(bottom, text='Open workspace', command=lambda: os.startfile(str(workspace))).pack(side='left')
    def close():
        if busy: messagebox.showinfo('Rendering', 'Wait for this render to finish before closing.'); return
        if editor.edit_modified() and not messagebox.askyesno('Close?', 'Close the editor? Only rendered takes are saved.'): return
        pool.shutdown(wait=False); app.destroy()
    app.protocol('WM_DELETE_WINDOW', close); load_example(); app.mainloop()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('collection', type=Path); p.add_argument('workspace', type=Path)
    p.add_argument('--workshop', choices=WORKSHOPS); p.add_argument('--score', type=Path)
    p.add_argument('--compare', action='store_true', help='Lattice: fixed hard, smooth and coupled modes'); p.add_argument('--smooth', type=int, choices=[0,1], default=1, help='Single Lattice take only; comparison uses fixed smoothing per output')
    p.add_argument('--coupling', type=int, default=127)
    a = p.parse_args(); root, manifest = verify_collection(a.collection); workspace = external_workspace(root, a.workspace)
    if a.workshop:
        score = a.score or root/a.workshop/WORKSHOPS[a.workshop][2]
        run, outputs = render_score(root, manifest, workspace, a.workshop, score.read_text(encoding='utf-8'),
                                    compare=a.compare, smooth=a.smooth, coupling=a.coupling)
        print(run); print(json.dumps(outputs, indent=2))
    else: gui(root, manifest, workspace)

if __name__ == '__main__':
    main()
