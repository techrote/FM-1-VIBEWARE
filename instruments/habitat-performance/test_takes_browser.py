"""Exercise the exact extracted standalone UI on real Chromium."""
import hashlib, json, pathlib, sys, tempfile, zipfile
from playwright.sync_api import sync_playwright
def main(archive):
    with tempfile.TemporaryDirectory(prefix="habitat takes browser ") as tmp:
        d=pathlib.Path(tmp)/"owner package with spaces"
        with zipfile.ZipFile(archive) as z:
            for name in z.namelist():
                p=pathlib.PurePosixPath(name)
                assert not p.is_absolute() and ".." not in p.parts
            z.extractall(d)
        for row in (d/"SHA256SUMS.txt").read_text().splitlines():
            digest,name=row.split("  ",1)
            assert hashlib.sha256((d/name).read_bytes()).hexdigest()==digest,name
        with sync_playwright() as pw:
            browser=pw.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"])
            page=browser.new_page(accept_downloads=True)
            errors=[];page.on("pageerror",lambda e:errors.append(str(e)))
            page.goto((d/"Habitat Takes.html").as_uri())
            page.locator("#start").click()
            page.wait_for_function("ready && phase==='live'",timeout=20000)
            # Exercise the actual environment-memory controls and recorded operations.
            assert page.locator('#envRecall0').is_disabled() and page.locator('#envRecall1').is_disabled()
            page.locator('#envF').fill('256')
            page.locator('#envApply').click()
            assert 'integers from 0 to 255' in page.locator('#message').inner_text()
            for id,value in [('envF','42'),('envS','56'),('envP','200')]:
                page.locator('#'+id).fill(value)
            page.locator('#envApply').click()
            page.locator('#envCapture0').click()
            page.wait_for_function("(envValid&1)!==0 && envObserved?.join(',')==='42,56,200'")
            for id,value in [('envF','224'),('envS','212'),('envP','36')]:
                page.locator('#'+id).fill(value)
            page.locator('#envApply').click()
            page.locator('#envCapture1').click()
            page.wait_for_function("(envValid&2)!==0 && envObserved?.join(',')==='224,212,36'")
            page.locator('#envRecall0').click()
            page.wait_for_function("envObserved?.[0]<224 && envObserved?.[0]>42")
            page.wait_for_function("envObserved?.join(',')==='42,56,200'",timeout=10000)
            page.locator('#envCopy').click()
            assert page.locator('#envP').input_value()=='200'
            page.locator('[data-note="48"]').click()
            page.locator('[data-note="55"]').click()
            page.locator("#pedal").click()
            # Route through the actual live engine, then explicitly cancel.
            page.locator('#routeAmount').fill('4097')
            page.locator('#routeApply').click()
            assert 'integer amount 0–4096' in page.locator('#message').inner_text()
            page.locator('#routePatch').select_option('2')
            page.locator('#routeAmount').fill('512')
            page.locator('#routeApply').click()
            page.wait_for_function("document.querySelector('#routeStatus').textContent==='Acknowledged request: Patch 3 / 512 per block'")
            page.wait_for_timeout(400)
            page.locator('#routeStop').click()
            page.wait_for_function("document.querySelector('#routeStatus').textContent==='Routing stopped'")
            page.locator("#width").evaluate("(e)=>{e.value=64;e.dispatchEvent(new Event('input'))}")
            page.wait_for_function("flight===null && queue.length===0")
            page.wait_for_timeout(250)
            page.locator('[data-note="48"]').click()
            page.locator("#release").click()
            page.locator("#pedal").click()
            # Full pitch range and velocity use actual journal events, not a transposed display.
            assert page.locator('#notes button').count()==49
            page.locator('#keyboardRegister').select_option('36')
            page.locator('#strikeVelocity').evaluate("e=>{e.value=1;e.dispatchEvent(new Event('input'))}")
            page.locator('h1').click()
            page.keyboard.press('a')
            assert page.locator('[data-note="36"]').get_attribute('aria-pressed')=='true'
            page.locator('#keyboardRegister').select_option('72')
            assert page.locator('[data-note="36"]').get_attribute('aria-pressed')=='true'
            page.locator('#strikeVelocity').evaluate("e=>{e.value=127;e.dispatchEvent(new Event('input'))}")
            page.locator('h1').click()
            page.keyboard.press('Control+a')
            page.keyboard.press('Shift+a')
            assert page.evaluate('held.size===1')
            page.keyboard.press('k')
            assert page.evaluate('held.has(36)&&held.has(84)&&held.size===2')
            page.locator('[data-note="36"]').click()
            assert page.evaluate('!held.has(36)&&held.has(84)')
            page.locator('#release').click()
            page.wait_for_function('held.size===0 && releaseNotes===null && flight===null')
            page.locator('#keyboardRegister').select_option('48')
            page.locator('#strikeVelocity').evaluate("e=>{e.value=100;e.dispatchEvent(new Event('input'))}")
            page.locator("#finish").click()
            page.wait_for_function("phase==='idle' && take!==null",timeout=20000)
            t=page.evaluate("take")
            assert t["frames"]>0 and t["events"][-1]==[t["frames"],3,0,0,0]
            assert any(e[1:]==[0,48,100,0] for e in t["events"])
            assert [e[1:] for e in t['events'] if e[1] in (0,1) and e[2] in (36,84)]==[[0,36,1,0],[0,84,127,0],[1,36,0,0],[1,84,0,0]]
            assert any(e[1:]==[12,64,0,0] for e in t["events"])
            for cmd in [[7,42,56,200],[8,0,0,0],[7,224,212,36],[8,1,0,0],[9,0,0,0]]:
                assert any(e[1:]==cmd for e in t['events']),cmd
            assert [e[1:] for e in t['events'] if e[1]==10]==[[10,2,512,0],[10,0,0,0]]
            assert page.locator('#routeApply').is_disabled() and page.locator('#routeStop').is_disabled()
            assert page.locator('#routeStatus').inner_text()=='No acknowledged route'
            assert not any(e[1]==7 and e[2]==256 for e in t['events'])
            assert page.locator('#envRecall0').is_disabled() and page.locator('#envRecall1').is_disabled()

            assert page.evaluate("""()=>{const a=renderTake(take,wasm,37),b=renderTake(take,wasm,256);return a.length===take.frames*5&&a.some(x=>x!==0)&&a.every((x,i)=>x===b[i])}""")
            page.locator("#replay").click()
            assert page.evaluate("pcm!==null && pcm.length===take.frames*5")
            with page.expect_download() as dl: page.locator("#save").click()
            saved=pathlib.Path(tmp)/"take.json";dl.value.save_as(saved)
            assert json.loads(saved.read_text())==t
            with page.expect_download() as dl: page.locator("#monitor").click()
            wav=pathlib.Path(tmp)/"monitor.wav";dl.value.save_as(wav)
            assert wav.stat().st_size==44+4*t["frames"]
            # A serializer failure must be reported without invalidating the rendered take.
            page.evaluate("""()=>{
                window.exportCustody={take,pcm,audioUrl,serial:importSerial,stringify:JSON.stringify};
                JSON.stringify=function(value,...args){
                    if(value===exportCustody.take)throw Error('injected take serialization failure');
                    return exportCustody.stringify.call(this,value,...args);
                };
            }""")
            try:
                page.locator('#save').click()
                assert page.locator('#message').inner_text()=='Download failed: injected take serialization failure'
                assert page.evaluate('take===exportCustody.take && pcm===exportCustody.pcm && audioUrl===exportCustody.audioUrl && importSerial===exportCustody.serial')
            finally:
                page.evaluate('JSON.stringify=exportCustody.stringify')
            with page.expect_download() as dl: page.locator('#save').click()
            retried=pathlib.Path(tmp)/'retry-take.json';dl.value.save_as(retried)
            assert retried.read_bytes()==saved.read_bytes()
            page.evaluate('delete window.exportCustody')
            bad=pathlib.Path(tmp)/"bad.json";bad.write_text("{}")
            page.locator("#open").set_input_files(bad)
            page.wait_for_function("document.querySelector('#message').textContent.startsWith('Import refused')")
            assert page.evaluate("take")==t
            page.locator("#open").set_input_files(saved)
            page.wait_for_function("document.querySelector('#message').textContent==='Validated imported take'")
            assert page.evaluate("take")==t
            # Force Finish before first telemetry without replacing the actual engine or port.
            # Capture all retired startup callbacks and their cancellations, then challenge
            # the next generation even if callbacks were already queued at cancellation.
            page.evaluate("""()=>{
                const Native=window.AudioWorkletNode, descriptor=Object.getOwnPropertyDescriptor(MessagePort.prototype,'onmessage');
                window.holdTelemetry=true;
                window.AudioWorkletNode=class extends Native {
                    constructor(...args){super(...args);const port=this.port;
                        Object.defineProperty(port,'onmessage',{configurable:true,
                            get(){return descriptor.get.call(port)},
                            set(fn){descriptor.set.call(port,fn&&function(e){
                                if(window.holdTelemetry&&e.data.state)return;
                                fn.call(this,e);
                            })}
                        });
                    }
                };
                const st=window.setTimeout.bind(window),ct=window.clearTimeout.bind(window);
                window.startupTimers=[];
                window.setTimeout=(fn,ms,...args)=>{const id=st(fn,ms,...args);if(ms===15000)startupTimers.push({id,fn,cleared:false});return id};
                window.clearTimeout=id=>{for(const t of startupTimers)if(t.id===id)t.cleared=true;ct(id)};
            }""")
            page.locator("#start").click()
            page.wait_for_function("phase==='live' && !ready && startupTimers.filter(t=>!t.cleared).length===1 && startupTimers.some(t=>t.id===startupDeadline && !t.cleared)")
            page.wait_for_timeout(250)
            page.evaluate("window.retiredStartupTimers=startupTimers.slice()")
            page.locator("#finish").click()
            page.wait_for_function("phase==='idle'")
            assert page.evaluate("retiredStartupTimers.every(t=>t.cleared)")
            page.evaluate("window.holdTelemetry=false")
            page.locator("#start").click()
            page.wait_for_function("phase==='live' && ready")
            page.evaluate("retiredStartupTimers.forEach(t=>t.fn())")
            assert page.evaluate("phase==='live' && ready && node!==null")
            page.locator("#finish").click()
            page.wait_for_function("phase==='idle'")
            # A file read begun before a new take must never replace that take.
            page.evaluate("""()=>{
                window.realFileText=File.prototype.text;
                File.prototype.text=function(){return new Promise(resolve=>{window.resolveOldImport=resolve})};
            }""")
            page.locator("#open").set_input_files(saved)
            page.wait_for_function("typeof window.resolveOldImport==='function'")
            page.locator("#seed").fill("992")
            page.locator("#start").click()
            page.wait_for_function("phase==='live' && ready")
            page.locator("#finish").click()
            page.wait_for_function("phase==='idle' && take.seed===992")
            newer=page.evaluate("take")
            page.evaluate("""async raw=>{window.resolveOldImport(raw);File.prototype.text=window.realFileText;
                await new Promise(resolve=>setTimeout(resolve,0))}""",saved.read_text())
            assert page.evaluate("take")==newer
            assert page.evaluate("document.querySelector('#status').textContent")=="Take sealed"
            # Release all must stay live beyond the ordinary 32-entry input queue.
            # Use real worklet acknowledgments, including a full accepted prefix and Finish.
            for count in (33,34,49):
                page.locator('#start').click()
                page.wait_for_function("phase==='live' && ready")
                for pitch in range(36,36+count):
                    page.locator(f'[data-note="{pitch}"]').click()
                    page.wait_for_function('flight===null && queue.length===0')
                page.locator('#pedal').click()
                page.wait_for_function('flight===null && sustain')
                page.evaluate("""count=>{
                    if(count===49){for(let i=0;i<33;i++)if(!offer([7,i,56,200]))throw Error('prefix refused');
                        if(!flight||queue.length!==32)throw Error('prefix not full');}
                    document.querySelector('#release').click();
                    if(phase!=='live'||releaseNotes===null||!document.querySelector('#release').disabled)throw Error('release not active');
                    if(offer([0,84,100,0]))throw Error('acquisition during release');
                    if(count===49)document.querySelector('#finish').click();
                }""",count)
                if count!=49:
                    page.wait_for_function('releaseNotes===null && flight===null && held.size===0')
                    assert page.evaluate("phase==='live' && sustain && queue.length===0")
                    page.locator('#pedal').click()
                    page.wait_for_function('flight===null && !sustain')
                    page.locator('[data-note="84"]').click()
                    page.wait_for_function('flight===null && held.has(84)')
                    page.locator('[data-note="84"]').click()
                    page.wait_for_function('flight===null && !held.has(84)')
                    page.locator('#finish').click()
                page.wait_for_function("phase==='idle' && take!==null")
                journal=page.evaluate('take')['events']
                offs=[e[2] for e in journal if e[1]==1]
                assert offs==list(range(36,36+count))+([84] if count!=49 else [])
                assert [e[1] for e in journal].count(3)==1 and journal[-1][1]==3
                if count==49:
                    prefix=[e[1:] for e in journal if e[1]==7]
                    assert prefix==[[7,i,56,200] for i in range(33)]
                    assert max(i for i,e in enumerate(journal) if e[1]==7)<next(i for i,e in enumerate(journal) if e[1]==1)
                assert page.evaluate('releaseNotes===null && releaseFlight===null && !held.size && !sustain')
            # Revision Studio: exact built-in journal, cache replacement, refusal and import fencing.
            page.locator('#revisionLibrarySelect').select_option('0')
            page.locator('#revisionLoad').click()
            original=page.evaluate('take')
            assert original['seed']==41027 and original['frames']==576000
            assert page.evaluate('pcm.length===take.frames*5 && !!audioUrl')
            assert page.evaluate('()=>[...library].every(x=>renderTake(x.take,wasm,256).length===x.take.frames*5)')
            idx=next(i for i,e in enumerate(original['events']) if e[1]==4)
            page.locator('#revisionEvents').select_option(str(idx))
            page.evaluate("""()=>{window.retiredAudio=[];const revoke=URL.revokeObjectURL.bind(URL);
                URL.revokeObjectURL=u=>{window.retiredAudio.push(u);revoke(u)};
                window.beforeRevision=audioUrl;window.beforePCM=pcm}""")
            page.locator('#revisionValue').fill('0')
            page.locator('#revisionApply').click()
            edited=page.evaluate('take')
            expected=json.loads(json.dumps(original));expected['events'][idx][2]=0
            assert edited==expected
            assert page.evaluate('audioUrl!==beforeRevision && retiredAudio.includes(beforeRevision) && pcm!==beforePCM')
            assert page.evaluate('()=>{const p=renderTake(take,wasm,37);return pcm.every((x,i)=>x===p[i])}')
            page.evaluate('window.validURL=audioUrl;window.validPCM=pcm;window.validSerial=importSerial')
            page.locator('#revisionValue').fill('128')
            page.locator('#revisionApply').click()
            assert page.evaluate('take')==edited
            assert page.evaluate('audioUrl===validURL && pcm===validPCM && importSerial===validSerial')
            assert 'refused' in page.locator('#revisionStatus').inner_text().lower()
            page.locator('#revisionUndo').click()
            assert page.evaluate('take')==original and page.locator('#revisionUndo').is_disabled()
            page.locator('#revisionTranspose').fill('5')
            page.locator('#revisionShift').click()
            shifted=page.evaluate('take')
            expected=json.loads(json.dumps(original))
            for e in expected['events']:
                if e[1] in (0,1):e[2]+=5
            assert shifted==expected
            ti=next(i for i,e in enumerate(shifted['events']) if e[1]==6 and i>0 and shifted['events'][i-1][0]<e[0]<shifted['events'][i+1][0])
            page.locator('#revisionEvents').select_option(str(ti))
            page.locator('#revisionFrame').fill(str(shifted['events'][ti][0]+1))
            page.locator('#revisionApply').click()
            expected['events'][ti][0]+=1
            assert page.evaluate('take')==expected
            with page.expect_download() as dl: page.locator('#monitor').click()
            revised=pathlib.Path(tmp)/'revised.wav';dl.value.save_as(revised)
            assert revised.stat().st_size==44+4*expected['frames']
            # Whole-take tempo: original event order and payloads, cache, refusal and undo.
            page.locator('#revisionTempo').fill('125')
            page.locator('#revisionRetime').click()
            faster=page.evaluate('take')
            scaled=json.loads(json.dumps(expected))
            scaled['frames']=(scaled['frames']*100+62)//125
            for e in scaled['events']: e[0]=(e[0]*100+62)//125
            assert faster==scaled
            assert page.evaluate('()=>{const p=renderTake(take,wasm,37);return pcm.length===p.length && pcm.every((x,i)=>x===p[i])}')
            page.evaluate('window.validURL=audioUrl;window.validPCM=pcm;window.validSerial=importSerial')
            page.locator('#revisionTempo').fill('201')
            page.locator('#revisionRetime').click()
            assert page.evaluate('take')==faster
            assert page.evaluate('audioUrl===validURL && pcm===validPCM && importSerial===validSerial')
            page.locator('#revisionUndo').click()
            assert page.evaluate('take')==expected
            # An import begun before a successful revision must not replace the new take.
            page.evaluate("""()=>{window.originalText=File.prototype.text;
                File.prototype.text=function(){return new Promise(resolve=>{window.resolveRevisionImport=resolve})}}""")
            page.locator('#open').set_input_files(saved)
            page.wait_for_function("typeof window.resolveRevisionImport==='function'")
            page.locator('#revisionLibrarySelect').select_option('1')
            page.locator('#revisionLoad').click()
            latest=page.evaluate('take')
            assert latest['seed']==991 and latest['frames']==480000
            page.evaluate("""async raw=>{window.resolveRevisionImport(raw);File.prototype.text=window.originalText;
                await new Promise(resolve=>setTimeout(resolve,0))}""",saved.read_text())
            assert page.evaluate('take')==latest
            page.locator('#start').click()
            page.wait_for_function("phase==='live' && ready")
            assert page.locator('#revisionLoad').is_disabled() and page.locator('#revisionRetime').is_disabled()
            page.locator('#finish').click()
            page.wait_for_function("phase==='idle'")
            assert page.locator('#revisionUndo').is_disabled() and page.evaluate('pcm===null && audioUrl===null')
            assert not errors,errors
            browser.close()
            print(json.dumps({"frames":t["frames"],"events":len(t["events"]),"actual_browser":"PASS","replay_partitions":[37,256]}))
if __name__=="__main__":main(pathlib.Path(sys.argv[1]).resolve())
