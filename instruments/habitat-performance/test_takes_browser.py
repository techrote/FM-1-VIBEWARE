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
            page.locator('[data-note="48"]').click()
            page.locator('[data-note="55"]').click()
            page.locator("#pedal").click()
            page.locator("#width").evaluate("(e)=>{e.value=64;e.dispatchEvent(new Event('input'))}")
            page.wait_for_function("flight===null && queue.length===0")
            page.wait_for_timeout(250)
            page.locator('[data-note="48"]').click()
            page.locator("#release").click()
            page.locator("#pedal").click()
            page.locator("#finish").click()
            page.wait_for_function("phase==='idle' && take!==null",timeout=20000)
            t=page.evaluate("take")
            assert t["frames"]>0 and t["events"][-1]==[t["frames"],3,0,0,0]
            assert any(e[1:]==[0,48,100,0] for e in t["events"])
            assert any(e[1:]==[12,64,0,0] for e in t["events"])
            assert page.evaluate("""()=>{const a=renderTake(take,wasm,37),b=renderTake(take,wasm,256);return a.length===take.frames*5&&a.some(x=>x!==0)&&a.every((x,i)=>x===b[i])}""")
            page.locator("#replay").click()
            assert page.evaluate("pcm!==null && pcm.length===take.frames*5")
            with page.expect_download() as dl: page.locator("#save").click()
            saved=pathlib.Path(tmp)/"take.json";dl.value.save_as(saved)
            assert json.loads(saved.read_text())==t
            with page.expect_download() as dl: page.locator("#monitor").click()
            wav=pathlib.Path(tmp)/"monitor.wav";dl.value.save_as(wav)
            assert wav.stat().st_size==44+4*t["frames"]
            bad=pathlib.Path(tmp)/"bad.json";bad.write_text("{}")
            page.locator("#open").set_input_files(bad)
            page.wait_for_function("document.querySelector('#message').textContent.startsWith('Import refused')")
            assert page.evaluate("take")==t
            page.locator("#open").set_input_files(saved)
            page.wait_for_function("document.querySelector('#message').textContent==='Validated imported take'")
            assert page.evaluate("take")==t
            assert not errors,errors
            browser.close()
            print(json.dumps({"frames":t["frames"],"events":len(t["events"]),"actual_browser":"PASS","replay_partitions":[37,256]}))
if __name__=="__main__":main(pathlib.Path(sys.argv[1]).resolve())
