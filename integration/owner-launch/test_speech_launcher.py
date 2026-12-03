"""Focused #83 integration test; Linux executes a separate rebuilt package."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import owner_launcher as app

ARCHIVES = Path(sys.argv.pop(1)).resolve()


class SpeechLauncherTest(unittest.TestCase):
    def test_speech_integration(self):
        with tempfile.TemporaryDirectory(prefix='VIBEWARE speech integration ') as td:
            base = Path(td)
            root = app.install(ARCHIVES, base/'owner install')
            original = ARCHIVES/app.SPEECH_ARCHIVE
            pkg = app.install_speech(original, root)
            self.assertEqual(app.verify_speech(pkg), pkg)
            self.assertEqual(len(json.loads((pkg/'manifest.json').read_text())['files']), 43)
            self.assertEqual(app.command(root, 'speech')[-2:], [str(root), '--speech-editor'])
            with self.assertRaises(FileExistsError): app.install_speech(original, root)
            # Native Linux scratch rebuild only, preserving the authenticated Windows package.
            native = None
            if os.name != 'nt':
                native = base/'native scratch'; shutil.copytree(pkg, native)
                (native/'speech_audition.exe').unlink()
                src = native/'source'
                subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-fsanitize=undefined', '-fno-sanitize-recover=all',
                    str(src/'tts_population/speech_audition.c'), str(src/'tts_population/population.c'),
                    str(src/'voxform/voxform.c'), '-o', str(native/'speech_audition')], check=True)
                m = json.loads((native/'manifest.json').read_text()); del m['files']['speech_audition.exe']
                m['files']['speech_audition'] = app.sha(native/'speech_audition')
                (native/'manifest.json').write_text(json.dumps(m))
                with self.assertRaises(RuntimeError): app.render_speech_take(root, '[]')
            text = (pkg/'scores/example.json').read_text()
            take, receipt = app.render_speech_take(root, text, native_test_package=native)
            self.assertEqual(app.sha(take/'performance.wav'), app.sha(pkg/'scores/example.wav'))
            self.assertEqual(receipt, json.loads((pkg/'scores/example.receipt.json').read_text()))
            edited = json.loads(text); edited[0]['payload'] = 'the machine remembers sound'; edited[0]['gap_ms'] = 333
            other, edited_receipt = app.render_speech_take(root, json.dumps(edited), native_test_package=native)
            self.assertNotEqual(receipt['pcm_sha256'], edited_receipt['pcm_sha256'])
            self.assertEqual(edited_receipt['cues'][0]['gap_frames'], 7992)
            self.assertNotEqual(other, take)
            self.assertEqual(set(p.name for p in other.iterdir()), {'score.json','performance.wav','receipt.json'})
            self.assertEqual(json.loads((other/'receipt.json').read_text())['wav_sha256'], app.sha(other/'performance.wav'))
            if os.name == 'nt':
                # Actual packaged-renderer receipt, not a synthetic Windows claim.
                reopened, saved = app.reopen_speech_take(root, other/'receipt.json')
                self.assertEqual(reopened, other.resolve())
                self.assertEqual(saved['renderer_receipt'], edited_receipt)
                self.assertEqual(saved['score_sha256'], app.sha(other/'score.json'))
                self.assertEqual(saved['wav_sha256'], app.sha(other/'performance.wav'))
            before = set((root/'compositions').iterdir())
            with self.assertRaises(RuntimeError): app.render_speech_take(root, '[{"mode":"herald","style":99,"gap_ms":0}]', native_test_package=native)
            self.assertEqual(before, set((root/'compositions').iterdir()))
            script = pkg/'score_package.py'; original_bytes = script.read_bytes(); script.write_bytes(original_bytes+b'\n')
            try:
                with self.assertRaises(ValueError): app.render_speech_take(root, text, native_test_package=native)
            finally: script.write_bytes(original_bytes)
            app.verify_speech(pkg); app.verify(root)
            import tkinter as tk
            from tkinter import ttk
            seen = []
            def smoke(window):
                window.update_idletasks()
                def visit(widget):
                    if isinstance(widget, ttk.Button): seen.append(widget.cget('text'))
                    for child in widget.winfo_children(): visit(child)
                visit(window); window.destroy()
            with patch.object(tk.Tk, 'mainloop', smoke): app.gui(root)
            self.assertIn('Open Speech Composition', seen)
            seen.clear()
            with patch.object(tk.Tk, 'mainloop', smoke): app.speech_gui(root)
            self.assertEqual(seen, ['Example','Timed rests','Open score','Save draft','Guide','Render new take','Open previous take','Play selected take','Edit selected score'])
            print(json.dumps({'speech_head':app.SPEECH_HEAD, 'reference_frames':receipt['frames'],
                'reference_pcm_sha256':receipt['pcm_sha256'], 'edited_frames':edited_receipt['frames'],
                'edited_pcm_sha256':edited_receipt['pcm_sha256'], 'edited_gap_frames':7992,
                'execution':'Linux rebuilt GCC strict UBSan' if native else 'Windows original packaged renderer',
                'gui':'Tk widget construction only', 'archive_sha256':app.sha(original)}, indent=2))


if __name__ == '__main__': unittest.main(verbosity=2)
