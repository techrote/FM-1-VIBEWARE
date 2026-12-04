"""Extend an already source-built Body Lab HTML; leave upstream files unchanged."""
import json, pathlib, sys
p=pathlib.Path(__file__).resolve().parent
src=pathlib.Path(sys.argv[1]); out=pathlib.Path(sys.argv[2]); bank=json.loads((p/'bank.json').read_text())
html=src.read_text(); marker='preset(presets[0]);\n</script>'
if html.count(marker)!=1 or 'function setLinks(v)' not in html: raise SystemExit('unexpected Body Lab source')
js=(p/'apply.js').read_text().replace('__BANK__',json.dumps(bank,separators=(',',':'),ensure_ascii=True).replace('<','\\u003c'))
out.write_text(html.replace(marker,'preset(presets[0]);\n'+js+'\n</script>'),encoding='utf-8')
