"""Offline owner audition from the independently qualified #108/#110 virtual pair.
Linux x86-64 execution only; gallery works offline on any desktop. No device I/O.
"""
import argparse
import array
import hashlib
import html
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import wave
import zipfile

HOST_SHA = '4e31f1d1563a5128a8913d3fa774d2ab4032376518e57cd64f3eca7fe4f7fbc4'
TARGET_SHA = '56fddf701071578c2bd937d245a482a578a7a9a83480649a015877294093ab13'
HOST_HEAD = 'beaf79740e2f3aafb43e9ffbfc826385e5ff4f39'
TARGET_HEAD = 'fede0668ee010c80f671e5e4637a9f4cfe8dde23'
XIP = {'chimeravox': '61c7b69a4cb4385e72947466b6711fca7db12c50aebe7aa1a5307464ba82e6af',
       'semantic_herald': '443091a24b2a04143eea4e3437124068da887a8a96d3da86355dd4e66492a377'}
# Existing #104 actual USB requests, not a new wire contract. Fresh process per route.
REQUESTS = {
 'chimeravox': ['f07d43590100012a00000000000106f7', 'f07d43590100052a000000010002067ff7',
 'f07d435901000a2a00000002001f0100001b4141312049593220555731204f5732204141312049593220555731f7',
 'f07d435901000b2a000000030003011b00f7'],
 'semantic_herald': ['f07d43590100012a00000000000107f7',
 'f07d435901000c2a00000001001001030203037f7f030000000454480124f7',
 'f07d435901000e2a00000002000103f7']}
# Require assertions even when invoked with an optimized Python environment.
if not __debug__:
    raise RuntimeError('Run without Python -O; validation is mandatory')

PANIC = {'chimeravox': 'f07d43590100082a000000040000f7',
         'semantic_herald': 'f07d43590100082a000000030000f7'}


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def run_route(exe, image, out, commands, audio_labels, lcd_labels):
    out.mkdir()
    cp = subprocess.run([str(exe), str(image), str(out)], input='\n'.join(commands + ['QUIT'])+'\n',
                        text=True, capture_output=True, timeout=120, check=True)
    (out/'commands.txt').write_text('\n'.join(commands+['QUIT'])+'\n', encoding='utf-8')
    (out/'stdout.txt').write_text(cp.stdout, encoding='utf-8')
    (out/'stderr.txt').write_text(cp.stderr, encoding='utf-8')
    rows = [line.split() for line in cp.stdout.splitlines() if line.startswith('CYDAUX_USB ')]
    assert rows[0][1]=='READY' and len(rows)==len(commands)+1
    audio, lcd = [], []
    for cmd,row in zip(commands,rows[1:]):
        if cmd.startswith('MIDI '):
            req, rep=bytes.fromhex(cmd.split()[1]), bytes.fromhex(row[3])
            assert row[1]=='MIDI' and rep[:6]==req[:6] and rep[7:13]==req[7:13] and rep[-1]==0xf7
            assert rep[6] in (2,13,15) # observed handshake, ACK, and typed state
            if req[6] in (5,10,8): assert rep[6]==13 and rep[14:-1]==bytes([3])
            if req[6] in (11,12): assert rep[6]==13 and rep[14:-1]==bytes([1])
            if req[6]==1: assert rep[6]==2 and rep[14]==req[14]
            if req[6]==14: assert rep[6]==15
        elif cmd.startswith('ADVANCE '):
            assert row[1]=='PCM'
            path=out/f'advance-{len(audio)+1:02}.wav'
            with wave.open(str(path),'rb') as w:
                assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(2,2,44100)
                frames=w.getnframes(); values=array.array('h',w.readframes(frames))
                if sys.byteorder!='little': values.byteswap()
            assert len(values)==2*frames==int(row[3])
            nonzero=sum(v!=0 for v in values); tail=sum(v!=0 for v in values[-4410:])
            assert (nonzero,tail)==(int(row[4]),int(row[5]))
            label, sounding=audio_labels[len(audio)]
            assert (nonzero>0) if sounding else tail==0
            audio.append({'label':label,'file':path.name,'frames':frames,'nonzero':nonzero,'tail_nonzero':tail,'sha256':sha(path),'ms':int(row[2])})
        elif cmd=='LCD SNAP':
            assert row[1]=='LCD'
            path=out/f'lcd-{len(lcd)+1:02}.bmp'
            data=path.read_bytes(); assert data[:2]==b'BM' and int.from_bytes(data[18:22],'little')==240 and abs(int.from_bytes(data[22:26],'little',signed=True))==240
            lcd.append({'label':lcd_labels[len(lcd)],'file':path.name,'sha256':sha(path),'ms':int(row[2]),'revision':int(row[4]),'frames':int(row[5])})
        else: assert row[1]=='KEY' and row[3]==cmd.split()[1]
    assert len(audio)==len(audio_labels) and len(lcd)==len(lcd_labels)
    assert lcd[0]['sha256']==lcd[1]['sha256'] and lcd[0]['ms']==lcd[1]['ms'] and lcd[0]['revision']==lcd[1]['revision']
    assert lcd[2]['sha256']!=lcd[0]['sha256'] and lcd[3]['sha256']!=lcd[2]['sha256']
    return {'audio':audio,'lcd':lcd}


def build(host_zip,target_zip,out):
    host_zip,target_zip,out=(p.resolve() for p in (host_zip,target_zip,out))
    if sha(host_zip)!=HOST_SHA or sha(target_zip)!=TARGET_SHA: raise ValueError('Pinned archive mismatch')
    out.mkdir(exist_ok=False)
    try:
        receipts={}
        with tempfile.TemporaryDirectory(prefix='VIBEWARE panel ') as tmp:
            tmp=Path(tmp); host=tmp/'host'; host.mkdir()
            with zipfile.ZipFile(host_zip) as z:
                assert z.testzip() is None
                # The original archive is exact-hash authenticated above.
                z.extractall(host)
            for line in (host/'SHA256SUMS').read_text().splitlines():
                digest,name=line.split(None,1); assert sha(host/name.strip())==digest
            exe=host/'cydaux-population-usb'; exe.chmod(0o700)
            with zipfile.ZipFile(target_zip) as z:
                assert z.testzip() is None
                for kind,digest in XIP.items():
                    name=kind+'-companion-emulator.xip.bin'; image=tmp/name
                    image.write_bytes(z.read(name)); assert sha(image)==digest
                    info=json.loads(z.read(kind+'-companion-xip.json'))
                    assert info['xip_sha256']==digest and info['purpose']=='emulator-only' and info['bytes']==image.stat().st_size
                    local=['LCD SNAP','LCD SNAP','KEY PLAY','ADVANCE 200','LCD SNAP','KEY HOME','ADVANCE 200','LCD SNAP','KEY SCL','KEY PLAY','ADVANCE 200','LCD SNAP','KEY HOME','ADVANCE 200','LCD SNAP']
                    rec=run_route(exe,image,out/(kind+'-local'),local,[('Local PLAY',True),('HOME silence',False),('SCL then PLAY',True),('Final HOME silence',False)],['Boot','Repeated boot','Local PLAY','HOME','SCL then PLAY','Final HOME'])
                    assert rec['audio'][1]['nonzero']==rec['audio'][3]['nonzero']==0
                    remote=['LCD SNAP','LCD SNAP']+['MIDI '+r for r in REQUESTS[kind]]+['ADVANCE 160','LCD SNAP','MIDI '+PANIC[kind],'ADVANCE 200','LCD SNAP']
                    rr=run_route(exe,image,out/(kind+'-remote'),remote,[('Virtual USB speech',True),('Remote panic tail',False)],['Boot','Repeated boot','Remote speech','Remote panic'])
                    receipts[kind]={'local':rec,'remote':rr}
        receipt={'host_head':HOST_HEAD,'target_head':TARGET_HEAD,'host_archive_sha256':HOST_SHA,'target_archive_sha256':TARGET_SHA,'execution':'Linux x86-64 actual emulator; no physical device','results':receipts}
        (out/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8')
        parts=['<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>VIBEWARE virtual speech panel</title><style>body{font:16px system-ui;background:#161a20;color:#e6edf5;margin:24px auto;max-width:1100px;padding:0 16px}h1,h2{font-weight:600}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:16px}article{background:#242b34;padding:12px;border-radius:8px}img{width:100%;max-width:240px;image-rendering:pixelated;display:block}audio{width:100%}small{color:#a8b5c3}a{color:#b3d5f4}</style><h1>VIBEWARE / Virtual speech panel</h1><p>Actual FM-1 emulator LCD and PCM from pinned #108/#110. No normalization, simulated GUI substitute or physical qualification. Local and remote routes start in separate fresh emulators. Audio begins after each key or USB command, not at key-down.</p>']
        for kind,routes in receipts.items():
            parts.append('<h2>'+html.escape(kind.replace('_',' ').title())+'</h2>')
            for route,r in routes.items():
                folder=kind+'-'+route
                parts.append('<h3>'+route.title()+' route</h3><section>')
                for a,l in zip(r['audio'],r['lcd'][2:]):
                    parts.append(f'<article><h4>{html.escape(a["label"])}</h4><img src="{folder}/{l["file"]}" alt="Actual target LCD"><audio controls preload="none" src="{folder}/{a["file"]}"></audio><small>{a["frames"]} stereo frames · {a["nonzero"]} nonzero sample values · tail {a["tail_nonzero"]}</small></article>')
                parts.append('</section>')
        parts.append('<p><a href="receipt.json">Exact execution receipt</a></p></html>')
        (out/'listen.html').write_text('\n'.join(parts),encoding='utf-8')
        return receipt
    except BaseException:
        shutil.rmtree(out)
        raise


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('host_zip',type=Path);p.add_argument('target_zip',type=Path);p.add_argument('new_output_directory',type=Path);a=p.parse_args();build(a.host_zip,a.target_zip,a.new_output_directory)
