import hashlib, json, sys, zipfile, pathlib, io, wave

def sha(data): return hashlib.sha256(data).hexdigest()
def strict(data):
    def unique(pairs):
        d = {}
        for k,v in pairs:
            if k in d: raise ValueError('duplicate JSON key: '+k)
            d[k]=v
        return d
    return json.loads(data, object_pairs_hook=unique)

def recover(raw):
    lines=raw.splitlines()
    if len(lines)!=2: raise ValueError('expected exactly two legacy records')
    a,b=map(strict,lines)
    if set(a)!={'modes','ordered','pins','xip'} or set(b)!={'bridge','disposition'}: raise ValueError('unexpected legacy schema')
    return {'schema':1,'original_artifact':15295185604,'ordered':a,'bridge':b['bridge'],'disposition':b['disposition']}

def archive(path,digest,prefix):
    assert sha(pathlib.Path(path).read_bytes())==digest
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))
        hashes=strict(z.read(prefix+'sha256.json'))
        assert len(hashes)==35
        files={k:z.read(prefix+k) for k in hashes}
        assert all(sha(v)==hashes[k] for k,v in files.items())
        receipt=z.read('receipts/cumulative-grimoire.json') if prefix else None
        return files,receipt

def main(author,qa,out):
    a,_=archive(author,'c7c9b7ad6bd50a6628d0d36e7373ae5530790ab8c4455177f32232097a0662e0','')
    b,raw=archive(qa,'2a6dd580b21eb3b673768b4ce646b8f4ccfccfa2335d5c69bea5b4c6c232abe9','cumulative/companion-results/')
    try: strict(raw)
    except json.JSONDecodeError: pass
    else: raise AssertionError('legacy framing defect not reproduced')
    r=recover(raw)
    assert r['bridge']==strict(a['bridge-usb.json'])==strict(b['bridge-usb.json'])
    assert r['bridge']['status']=='PASS' and r['bridge']['physical']=='NOT RUN'
    assert r['disposition']=='virtual-only; physical HOLD'
    assert r['ordered']['pins']==dict(line.split('=',1) for line in b['pins.txt'].decode().splitlines())
    assert a['pins.txt']==b['pins.txt'] and a['xip.json']==b['xip.json']
    assert r['ordered']['xip']==strict(b['xip.json'])['xip_sha256']
    wavs=[k for k in b if k.endswith('.wav')]
    assert len(wavs)==10 and all(a[k]==b[k] for k in wavs)
    assert r['ordered']['ordered']==b['grimoire-ordered-gcc.txt'].decode().strip()==b['grimoire-ordered-clang.txt'].decode().strip()
    for mode,hashes in r['ordered']['modes'].items():
        assert mode in ('instruction','strict') and len(hashes)==5
        for name,digest in hashes.items():
            with wave.open(io.BytesIO(b[f'{mode}/grimoire-{name}.wav'])) as w:
                assert sha(w.readframes(w.getnframes()))==digest
    for mutation in (raw+b'{}\n',raw.splitlines()[0],raw.replace(b'"bridge":',b'"unexpected":',1),raw.replace(b'"modes":',b'"modes":{}, "modes":',1)):
        try: recover(mutation)
        except (ValueError,TypeError): pass
        else: raise AssertionError('malformed legacy receipt accepted')
    r['source_archives']={'author':{'id':15294660687,'sha256':sha(pathlib.Path(author).read_bytes())},'independent':{'id':15295185604,'sha256':sha(pathlib.Path(qa).read_bytes())}}
    data=json.dumps(r,sort_keys=True,indent=2)+'\n'
    assert strict(data)==r
    pathlib.Path(out).write_text(data,encoding='utf-8')
    print('PASS: original framing defect, 70 internal hashes, 10 exact WAVs and PCM hashes, bridge equality, four malformed records rejected, strict single JSON round trip')

if __name__=='__main__': main(*sys.argv[1:])
