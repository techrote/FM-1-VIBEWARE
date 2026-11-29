"""Independent PCM and provenance checks for frozen ordered Grimoire #24 successor receipts."""
import hashlib
import io
import json
from pathlib import Path
import sys
import wave
import zipfile

PINS = {'integration':'7ae3f3cbe8e75d48531a3ebcc61c1dd141445783',
        'integration_tree':'db218b888861fe41e2f0fcdb2766b43e7eaa7ef5',
        'cydaux':'5c3d7960ee76132cca95c92394010403f8bd638f',
        'grimoire':'a08c66afd7471f0c320d415cde730a0abf422c36',
        'dinghy':'92f17b28f2d05f2f78fd1b160b58475d518902c8',
        'emulator':'736aded65c8e2e9d652cf595fca248734483a877',
        'toolchain_archive':'cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990'}
ARCHIVE = 'd82d2196bab47821a2de5aae197594e11b2fdcc3df0b8fe40c191bcf7921a0dd'
XIP = '5dc747f5b71a4481e8c7e53fa57c7b0d92705025d3df6febce08fc9d034d7bff'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def inspect(read):
    pins = dict(line.split('=',1) for line in read('pins.txt').decode().splitlines())
    assert pins == PINS, pins
    manifest = json.loads(read('sha256.json'))
    assert manifest and all(sha(read(k))==v for k,v in manifest.items()), 'manifest mismatch'
    xip = json.loads(read('xip.json'))
    assert (xip['purpose'],xip['bytes'],xip['xip_sha256']) == ('emulator-only',58476,XIP)
    assert read('grimoire.map').strip()
    ordered = (
        'PASS: 9252 exact historical CY1 stereo frames, three presets, release, coalesced panic and restart\n'
        'PASS: 77100 exact standalone stereo frames; 154186 sounding samples; ordered CY1 axes, panel ownership, reserved safety, readback and remote lease')
    for cc in ('gcc','clang'):
        assert read(f'grimoire-ordered-{cc}.txt').decode().strip() == ordered
    result = {'pins':pins,'xip':XIP,'modes':{},'ordered':ordered}
    for mode in ('instruction','strict'):
        info = json.loads(read(f'{mode}/qualification.json'))
        assert info['mode']==mode and info['status']=='PASS' and info['usb_audio_underruns']==0
        assert info['source']=='actual pi32v2 firmware in fm1-emu USB model'
        assert {'panel ownership across stale release and expiry',
                'actual autonomous XY over USB',
                'remote axis takeover and panel resume',
                'modeled callback deadline','emulated stack reserve',
                'new session recovery','panic tail','profile mismatch'}.issubset(info['checks'])
        assert info['emulated_main_stack_used'] <= 332
        assert info['emulated_supervisor_stack_used'] <= 340
        metrics=dict(line.split('=',1) for line in read(f'{mode}/target-metrics.txt').decode().splitlines())
        assert int(metrics['target_reply_deferrals']) == 0
        assert 0 < int(metrics['target_audio_max_ticks']) <= {'instruction':3351,'strict':6263}[mode]
        assert int(metrics['target_audio_blocks']) > 0
        waves = {}
        for name in ('y0','repeat','y127','standalone','full-session'):
            raw = read(f'{mode}/grimoire-{name}.wav')
            with wave.open(io.BytesIO(raw),'rb') as w:
                assert (w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getcomptype()) == (2,2,44100,'NONE')
                n=w.getnframes(); pcm=w.readframes(n)
            assert len(pcm)==n*4 and any(pcm)
            waves[name]=pcm
        def onset(pcm):
            first=next(i for i in range(0,len(pcm),4) if any(pcm[i:i+4]))
            out=pcm[first:first+8192]
            assert len(out)==8192
            return out
        assert onset(waves['y0'])==onset(waves['repeat'])
        assert onset(waves['y0'])!=onset(waves['y127'])
        for name in ('standalone','full-session'):
            assert not any(waves[name][-2205*4:]), name
        full=waves['full-session']
        assert len(full)==info['i2s_frames']*4 and len(full)>44100*4*6
        # The late panel-owned interval precedes HOME by 0.5–1.0 s.
        late=full[-44100*4:-22050*4]
        assert sum(any(late[i:i+4]) for i in range(0,len(late),4))>1000, 'late panel audio absent'
        result['modes'][mode]={name:sha(pcm) for name,pcm in waves.items()}
    return result


def main():
    original, rebuilt = map(Path,sys.argv[1:])
    assert sha(original.read_bytes())==ARCHIVE, 'original archive mismatch'
    with zipfile.ZipFile(original) as z:
        names=z.namelist()
        assert len(names)==len(set(names)) and z.testzip() is None
        assert set(z.namelist()) == set(json.loads(z.read('sha256.json'))) | {'sha256.json'}
        a=inspect(z.read)
    assert {p.relative_to(rebuilt).as_posix() for p in rebuilt.rglob('*') if p.is_file()} == set(json.loads((rebuilt/'sha256.json').read_bytes())) | {'sha256.json'}
    b=inspect(lambda name:(rebuilt/name).read_bytes())
    assert a==b, 'original and rebuilt PCM or provenance differ'
    print(json.dumps(b,sort_keys=True))


if __name__=='__main__':
    main()
