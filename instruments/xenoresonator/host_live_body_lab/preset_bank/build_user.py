"""Extend an existing built preset bank with portable user preparations."""
import pathlib, sys
src,out=map(pathlib.Path,sys.argv[1:])
html=src.read_text(encoding='utf-8')
marker='\n</script></html>'
if html.count(marker)!=1 or 'function applyNetworkPreset(p)' not in html or 'const userPreparationFormat=' in html:
    raise SystemExit('expected a pristine built network preset bank')
js=pathlib.Path(__file__).with_name('user_preparation.js').read_text(encoding='utf-8')
with out.open('x',encoding='utf-8',newline='\n') as f:
    f.write(html.replace(marker,'\n'+js+marker))
