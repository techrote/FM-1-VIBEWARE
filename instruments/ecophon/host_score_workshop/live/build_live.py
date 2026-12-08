"""Add optional live controls to the existing Ecophon Score Workshop build."""
import argparse, base64, pathlib, subprocess, sys
p=argparse.ArgumentParser(description=__doc__);p.add_argument('output',type=pathlib.Path);p.add_argument('--compiler',default='clang');a=p.parse_args()
r=pathlib.Path(__file__).resolve().parent
subprocess.run([sys.executable,str(r.parent/'build_choir_score.py'),str(a.output),'--compiler',a.compiler],check=True)
path=a.output/'Score Workshop.html';html=path.read_text(encoding='utf-8');marker='</script></html>'
if html.count(marker)!=1:raise RuntimeError('Unexpected admitted workshop template')
script=(r/'live_panel.js').read_text(encoding='utf-8').replace('__LIVE_WORKLET64__','"'+base64.b64encode((r/'eco_live_worklet.js').read_bytes()).decode()+'"')
# Share the offline renderer's validator, without executing worker code on the UI thread.
worker=(r.parent/'choir_score_worker.js').read_text(encoding='utf-8')
start='function parseScore(text) {'; end='function renderScore('
if worker.count(start)!=1 or worker.count(end)!=1 or script.count('__SCORE_PARSER__')!=1:raise RuntimeError('Unexpected score parser contract')
parser=worker[worker.index(start):worker.index(end)].strip()
script=script.replace('__SCORE_PARSER__',parser)
path.write_text(html.replace(marker,'\n'+script+'\n'+marker),encoding='utf-8',newline='\n')

# Publish the explicitly selected audition assets alongside the existing live evaluator.
subprocess.run([sys.executable,str(r.parent/'package_estuary.py'),str(a.output/'Estuary Canon')],check=True)
