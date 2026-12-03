"""Changed-behaviour witness for draft persistence and actual Tk callbacks."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import owner_launcher as app

ARCHIVES = Path(sys.argv.pop(1)).resolve()


class SpeechDraftTest(unittest.TestCase):
    def test_save_reopen_without_render(self):
        with tempfile.TemporaryDirectory(prefix='VIBEWARE draft test ') as td:
            root = app.install(ARCHIVES, Path(td)/'owner install')
            pkg = app.install_speech(ARCHIVES/app.SPEECH_ARCHIVE, root)
            takes = root/'compositions'
            previous = takes/'existing-take'; previous.mkdir()
            (previous/'score.json').write_bytes(b'previous take')
            unfinished = '[{"payload": "unfinished café 🌱"'
            with patch.object(app.subprocess, 'run', side_effect=AssertionError('unexpected synthesis')):
                first = app.save_speech_draft(root, unfinished)
                second = app.save_speech_draft(root, unfinished+'!')
                self.assertNotEqual(first, second)
                self.assertEqual(first.read_bytes(), unfinished.encode('utf-8'))
                self.assertEqual(second.read_bytes(), (unfinished+'!').encode('utf-8'))
                limit = app.save_speech_draft(root, 'é'*16384)
                self.assertEqual(limit.stat().st_size, 32768)
                before = set(takes.iterdir())
                for invalid in ('   ', 'é'*16385):
                    with self.assertRaises(ValueError): app.save_speech_draft(root, invalid)
                self.assertEqual(before, set(takes.iterdir()))
                # Verify live Tk callback routes, not just widget construction.
                import tkinter as tk
                from tkinter import ttk, filedialog, messagebox
                def interact(window):
                    window.update_idletasks()
                    buttons = {}; editors = []
                    def visit(w):
                        if isinstance(w, ttk.Button): buttons[w.cget('text')] = w
                        if isinstance(w, tk.Text): editors.append(w)
                        for child in w.winfo_children(): visit(child)
                    visit(window)
                    editor, = editors
                    editor.delete('1.0','end'); editor.insert('1.0',unfinished)
                    editor.edit_modified(True)
                    buttons['Save draft'].invoke()
                    self.assertFalse(editor.edit_modified())
                    fresh, = set(takes.iterdir())-before
                    self.assertEqual(fresh.read_bytes(), unfinished.encode('utf-8'))
                    editor.delete('1.0','end'); editor.insert('1.0','replacement')
                    editor.edit_modified(True)
                    with patch.object(filedialog,'askopenfilename',return_value=str(fresh)), patch.object(messagebox,'askyesno',return_value=True):
                        buttons['Open score'].invoke()
                    self.assertEqual(editor.get('1.0','end-1c'),unfinished)
                    self.assertFalse(editor.edit_modified())
                    window.destroy()
                with patch.object(tk.Tk,'mainloop',interact), patch.object(messagebox,'showerror',side_effect=AssertionError('GUI callback failed')):
                    app.speech_gui(root)
            self.assertEqual((previous/'score.json').read_bytes(), b'previous take')
            app.verify(root); app.verify_speech(pkg)
            self.assertFalse(any(takes.glob('speech-*/performance.wav')))
            # Corrupt immutable package; no new draft should appear.
            before = set(takes.iterdir())
            p = pkg/'scores/example.json'; data=p.read_bytes(); p.write_bytes(data+b' ')
            try:
                with self.assertRaises(ValueError): app.save_speech_draft(root, unfinished)
                self.assertEqual(before,set(takes.iterdir()))
            finally: p.write_bytes(data)
            app.verify(root); app.verify_speech(pkg)


if __name__ == '__main__': unittest.main(verbosity=2)
