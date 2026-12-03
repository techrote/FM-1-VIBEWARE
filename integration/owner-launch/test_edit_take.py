"""Author GUI regression; run with Python/Tk and three authenticated archives."""
import json
import os
from pathlib import Path
import tempfile
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import unittest
from unittest.mock import patch
import wave
import owner_launcher as m


class EditTakeTests(unittest.TestCase):
    def test_edit_selected_score(self):
        archives = Path(os.environ['VIBEWARE_ARCHIVES'])
        with tempfile.TemporaryDirectory(prefix='VIBEWARE edit ') as tmp:
            root = m.install(archives, Path(tmp)/'installed with spaces')
            m.install_speech(archives/m.SPEECH_ARCHIVE, root)
            take = root/'compositions'/'speech-fixture'
            take.mkdir()
            score = '[\r\n{"mode":"text","payload":"echo"}\r]'
            source = take/'score.json'
            source.write_bytes(score.encode('utf-8'))
            wav = take/'performance.wav'
            with wave.open(str(wav), 'wb') as f:
                f.setnchannels(1); f.setsampwidth(2); f.setframerate(24000)
                f.writeframes(b'\0\0'*24)
            receipt = take/'receipt.json'
            receipt.write_text(json.dumps(dict(source_head=m.SPEECH_HEAD,
                execution='Windows packaged renderer', score_sha256=m.sha(source),
                wav_sha256=m.sha(wav))), encoding='utf-8')
            original = {p.name: m.sha(p) for p in take.iterdir()}

            def widgets(w):
                for child in w.winfo_children():
                    yield child
                    yield from widgets(child)

            def mainloop(app):
                try:
                    children = list(widgets(app))
                    editor = next(w for w in children if isinstance(w, tk.Text))
                    buttons = {w.cget('text'): w for w in children if isinstance(w, ttk.Button)}
                    edit = buttons['Edit selected score']
                    with patch.object(messagebox, 'showinfo') as info:
                        edit.invoke(); info.assert_called_once()
                    literal = 'unfinished\r\nsecond\rthird\nlast — 音'
                    editor.delete('1.0', 'end'); editor.insert('1.0', literal)
                    self.assertEqual(editor.get('1.0', 'end-1c'), literal)
                    with patch.object(messagebox, 'showerror') as err:
                        buttons['Save draft'].invoke(); err.assert_not_called()
                    drafts = list((root/'compositions').glob('speech-draft-*.json'))
                    self.assertEqual(len(drafts), 1)
                    self.assertEqual(drafts[0].read_bytes(), literal.encode('utf-8'))
                    with patch.object(filedialog, 'askopenfilename', return_value=str(drafts[0])), patch.object(messagebox, 'showerror') as err:
                        buttons['Open score'].invoke(); err.assert_not_called()
                    self.assertEqual(editor.get('1.0', 'end-1c'), literal)
                    self.assertFalse(editor.edit_modified())
                    editor.insert('end', 'unfinished')
                    before = editor.get('1.0', 'end-1c')
                    with patch.object(filedialog, 'askopenfilename', return_value=str(receipt)), patch.object(messagebox, 'showerror') as err:
                        buttons['Open previous take'].invoke(); err.assert_not_called()
                    with patch.object(messagebox, 'askyesno', return_value=False) as ask:
                        edit.invoke(); ask.assert_called_once()
                    self.assertEqual(editor.get('1.0', 'end-1c'), before)
                    self.assertTrue(editor.edit_modified())
                    with patch.object(messagebox, 'askyesno', return_value=True) as ask:
                        edit.invoke(); ask.assert_called_once()
                    self.assertEqual(editor.get('1.0', 'end-1c'), score)
                    self.assertFalse(editor.edit_modified())
                    self.assertEqual({p.name: m.sha(p) for p in take.iterdir()}, original)
                    source.write_text('[]', encoding='utf-8')
                    with patch.object(messagebox, 'showerror') as err:
                        edit.invoke(); err.assert_called_once()
                    self.assertEqual(editor.get('1.0', 'end-1c'), score)
                finally:
                    app.destroy()

            with patch.object(tk.Tk, 'mainloop', mainloop), patch.object(m, 'render_speech_take', side_effect=AssertionError('unexpected synthesis')):
                m.speech_gui(root)


if __name__ == '__main__':
    unittest.main(verbosity=2)
