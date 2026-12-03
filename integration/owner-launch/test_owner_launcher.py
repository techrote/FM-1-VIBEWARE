"""Focused sidecar admission tests. No Windows child execution claimed."""
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import owner_launcher as app

ARCHIVES = pathlib.Path(sys.argv.pop(1)).resolve()

class LauncherTest(unittest.TestCase):
    def test_install_and_routing(self):
        with tempfile.TemporaryDirectory(prefix='VIBEWARE owner test ') as td:
            base = pathlib.Path(td)
            root = app.install(ARCHIVES, base/'new installation')
            self.assertEqual(app.verify(root), root)
            for action in app.LIVE.values():
                self.assertEqual(app.command(root, action), [sys.executable, '-B', str(root/'collection/launch.py'), action])
            self.assertEqual(app.command(root, 'score'), [sys.executable, '-B', str(root/'workspace/score_workspace.py'), str(root/'collection'), str(root/'compositions')])
            for name in app.SPEECH.values():
                self.assertTrue((root/'collection/speech/gallery'/name).is_file())
            subprocess.run([sys.executable, '-B', str(root/'collection/launch.py'), 'verify'], check=True)
            with self.assertRaises(FileExistsError): app.install(ARCHIVES, root)
            with self.assertRaises(ValueError): app.command(root, 'unknown')
            take = root/'compositions'/'my score.txt'; take.write_text('owner data')
            self.assertEqual(app.verify(root), root)
            script = root/'workspace/score_workspace.py'; original = script.read_bytes(); script.write_bytes(original+b'\n')
            with self.assertRaises(ValueError): app.command(root, 'score')
            script.write_bytes(original)
            self.assertEqual(app.verify(root), root)
            self.assertEqual(take.read_text(), 'owner data')
            bad = base/'bad archives'; bad.mkdir()
            for name, _ in app.ARCHIVES.values(): shutil.copyfile(ARCHIVES/name, bad/name)
            with (bad/app.ARCHIVES['workspace'][0]).open('ab') as f: f.write(b'x')
            with self.assertRaises(ValueError): app.install(bad, base/'rejected')
            self.assertFalse((base/'rejected').exists())

    def test_gui_layout(self):
        import tkinter as tk
        from tkinter import ttk
        with tempfile.TemporaryDirectory(prefix='VIBEWARE GUI test ') as td:
            root = app.install(ARCHIVES, pathlib.Path(td)/'gui install')
            seen = []
            def smoke(window):
                window.update_idletasks()
                def visit(widget):
                    if isinstance(widget, ttk.Button): seen.append(widget.cget('text'))
                    for child in widget.winfo_children(): visit(child)
                visit(window)
                window.destroy()
            with patch.object(tk.Tk, 'mainloop', smoke): app.gui(root)
            self.assertEqual(seen, [*app.LIVE, *app.SPEECH, 'Open four-workshop Score Workspace'])

if __name__ == '__main__': unittest.main(verbosity=2)
