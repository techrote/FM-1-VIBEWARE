"""Build from pinned admitted source. Requires clang with wasm32/wasm-ld."""
import base64,pathlib,subprocess,sys
p=pathlib.Path(__file__).resolve().parent
core=pathlib.Path(sys.argv[1]).resolve() if len(sys.argv)>1 else (p.parent/'core' if (p.parent/'core').is_dir() else p.parent.parent/'xenoresonator-performance')
out=p/'live.wasm'
exports=['live_reset','live_event','live_render','live_pcm','live_level','live_note','live_state']
subprocess.run(['clang','--target=wasm32','-Oz','-ffreestanding','-fno-builtin','-nostdlib','-I'+str(core),'-I'+str(p/'freestanding'),'-I'+str(p.parent/'host_resonance_graph'),str(core/'xeno.c'),str(p/'live.c'),str(p/'freestanding.c'),'-Wl,--no-entry','-Wl,--export-memory',*['-Wl,--export='+s for s in exports],'-o',str(out)],check=True)
html=(p/'Live.template.html').read_text().replace('__WASM__',base64.b64encode(out.read_bytes()).decode()).replace('__WORKLET__',base64.b64encode((p/'worklet.js').read_bytes()).decode())
(p/'Body Lab.html').write_text(html,encoding='utf-8')
