use fm1_soc::machine::{Machine, Options};
use std::fs;
fn advance(m: &mut Machine, ms: u64) {
    let deadline = m.soc.periph.ms() + ms;
    for _ in 0..2_000_000 {
        if m.soc.periph.ms() >= deadline { return; }
        m.run(8192).expect("actual CPU/SoC execution");
    }
    panic!("clock stopped");
}
fn configuration(m: &mut Machine, value: Option<u8>) -> Vec<u8> {
    assert!(m.soc.usb.config_probe_start(value), "EP0 probe refused");
    let deadline = m.soc.periph.ms() + 200;
    for _ in 0..2_000_000 {
        if m.soc.periph.ms() >= deadline { break; }
        m.run(8192).expect("actual CPU during EP0");
        if let Some(r) = m.soc.usb.config_probe_take() {
            let r = r.expect("EP0 status stage failed");
            println!("EP0 ms={} value={value:?} result={r:?}", m.soc.periph.ms());
            return r;
        }
    }
    panic!("EP0 did not complete");
}
fn discover(m: &mut Machine, session: u8) -> (u8, Vec<u8>) {
    assert!(m.soc.usb.midi_take().is_empty(), "unexpected old response");
    let b = [0xf0,0x7d,b'C',b'Y',1,0,1,session,0,0,0,0,0,1,8,0xf7];
    for attempt in 0..2 {
        assert_eq!(m.soc.usb.midi_pending(),0);
        m.soc.usb.midi_send(&b);
        let deadline=m.soc.periph.ms()+100;
        for _ in 0..2_000_000 {
            if m.soc.periph.ms()>=deadline {break;}
            m.run(8192).expect("actual CPU during discovery");
            let mut replies=m.soc.usb.midi_take();
            if replies.is_empty(){continue;}
            assert_eq!(replies.len(),1);
            let r=replies.remove(0);
            assert!(r.len()>=15 && r.len()==15+r[13] as usize && r.last()==Some(&0xf7));
            assert_eq!(&r[..6],&b[..6]); assert_eq!(&r[7..13],&b[7..13]);
            println!("CY1 ms={} session={session} attempt={attempt} response={r:02x?}",m.soc.periph.ms());
            return(r[6],r[14..r.len()-1].to_vec());
        }
        println!("CY1 no response session={session} attempt={attempt}");
    }
    panic!("no correlated response");
}


// Private disposable-emulator-only witness. Start a genuine OTA session,
// never supply package bytes, loader data or success; no hardware or guest writes.
// The firmware may perform its own normal timeout cleanup in emulated flash.
use fm1_soc::RAM_BASE;
#[derive(Clone, Copy)]
struct Symbols { busy:u32, rd:u32, wr:u32, epoch:u32 }
fn addr(s:&str)->u32 {
    let a=u32::from_str_radix(s,16).expect("exact ELF symbol");
    assert!((RAM_BASE..RAM_BASE+0x100000).contains(&a)); a-RAM_BASE
}
fn state(m:&Machine,s:Symbols)->(u8,u32,u32) {
    let rd=m.soc.ram.read32(s.rd); let wr=m.soc.ram.read32(s.wr);
    let depth=wr.wrapping_sub(rd); assert!(depth<=64,"invalid sender ring depth");
    (m.soc.ram.read8(s.busy),depth,m.soc.ram.read32(s.epoch))
}
// Dinghy's normal-mode identity command is the only legacy command used.
fn identity_request()->Vec<u8> {
    let raw=[0u8,0x59,0x11,0,0,0,0xff];
    let mut out=vec![0xf0]; let mut acc=0u32; let mut bits=0;
    for b in raw {
        acc|=(b as u32)<<bits; bits+=8;
        while bits>=7 {out.push((acc&127) as u8);acc>>=7;bits-=7;}
    }
    if bits!=0 {out.push(acc as u8);}
    out.push(0xf7);out
}
fn valid_identity(w:&[u8])->bool {
    if w.first()!=Some(&0xf0)||w.last()!=Some(&0xf7)||w.len()<2{return false;}
    let mut raw=Vec::new();let mut acc=0u32;let mut bits=0;
    for &b in &w[1..w.len()-1] {
        if b>127{return false;}
        acc|=(b as u32)<<bits;bits+=7;
        if bits>=8 {raw.push((acc&255) as u8);acc>>=8;bits-=8;}
    }
    if raw.len()!=34||raw[..6]!=[0,0x59,0x11,27,0,0]{return false;}
    let body=&raw[6..33];
    let sum=body.iter().fold(0u8,|a,b|a.wrapping_add(*b));
    raw[33]==!sum && body.starts_with(b"FM-1_990")
}
// Strictly decode the initial OTA package-read request; a normal identity
// reply or incidental SysEx is not evidence of actual session entry.
fn valid_initial_read(w:&[u8])->bool {
    if w.len()<2 || w.first()!=Some(&0xf0) || w.last()!=Some(&0xf7) {return false;}
    let mut raw=Vec::new(); let mut acc=0u32; let mut bits=0;
    for &b in &w[1..w.len()-1] {
        if b>127 {return false;}
        acc|=(b as u32)<<bits; bits+=7;
        if bits>=8 {raw.push((acc&255) as u8);acc>>=8;bits-=8;}
    }
    if raw.len()!=15 || raw[..6]!=[0,0x59,0x30,8,0,0] {return false;}
    let body=&raw[6..14];
    body==[0,0,0,0,0,0,2,0] && raw[14]==!body.iter().fold(0u8,|a,b|a.wrapping_add(*b))
}
fn collect(m:&mut Machine,ms:u64)->Vec<Vec<u8>> {
    let mut out=Vec::new();
    for _ in 0..ms {advance(m,1);out.extend(m.soc.usb.midi_take());}
    out
}
fn fresh_identity(m:&mut Machine)->bool {
    assert!(m.soc.usb.midi_take().is_empty());
    assert_eq!(m.soc.usb.midi_pending(),0);
    m.soc.usb.midi_send(&identity_request());
    let replies=collect(m,60);
    println!("FRESH_IDENTITY replies={} valid={}",replies.len(),replies.iter().all(|r|valid_identity(r)));
    replies.len()==1&&valid_identity(&replies[0])
}
fn scenario(image:&[u8],s:Symbols,kind:u8)->Option<bool> {
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image.to_vec(),0x02000120,&opts);
    m.soc.usb_plug();advance(&mut m,1200);
    assert!(m.soc.usb.product().is_some());
    assert_eq!(configuration(&mut m,None),[1]);
    assert_eq!(discover(&mut m,91),(2,vec![8,1,0,0,8,2]));
    assert!(fresh_identity(&mut m),"uncongested identity positive control");
    assert_eq!(state(&m,s).0,0);
    assert_eq!(state(&m,s).1,0);
    assert!(!m.soc.usb.witness_midi_in_ready());
    // Only the emulated host is addressed. Do not forge flash_ok, upload data,
    // send a package response, or request commit. Require a real read request
    // from ota_read before classifying subsequent sender traffic as OTA-mode.
    m.soc.usb.midi_send(&[0xf0,0x22,0x24,0x35,0x7f,0xf7]);
    let mut initial=Vec::new();
    let deadline=m.soc.periph.ms()+500;
    while m.soc.periph.ms()<deadline {
        advance(&mut m,1);
        initial.extend(m.soc.usb.midi_take());
        if !initial.is_empty() {break;}
    }
    let entry=initial.len()==1 && valid_initial_read(&initial[0]);
    println!("OTA_ENTRY kind={kind} read_request={entry} replies={} ms={} raw={initial:02x?}",initial.len(),m.soc.periph.ms());
    if !entry {println!("NOT_REACHED genuine OTA session (no package read request)");return None;}
    if state(&m,s).0!=0 || state(&m,s).1!=0 || m.soc.usb.witness_midi_in_ready() {
        println!("NOT_REACHED initial read not completely drained");return None;
    }
    let epoch=state(&m,s).2;
    let entry_ms=m.soc.periph.ms();
    m.soc.usb.witness_hold_midi_in(true);
    let mut reached=false;
    let mut issued=0usize;
    // ota_read services identity requests while it awaits package data.
    // No package response is supplied; this is the actual OTA-session sender.
    for request in 1..=16 {
        issued=request;
        assert_eq!(m.soc.usb.midi_pending(),0);
        m.soc.usb.midi_send(&identity_request());
        let deadline=m.soc.periph.ms()+20;
        while m.soc.periph.ms()<deadline {
            m.run(512).expect("actual CPU during sender reachability");
            let (busy,depth,e)=state(&m,s);
            if busy!=0&&depth==64&&m.soc.usb.midi_pending()==0&&m.soc.usb.witness_midi_in_ready() {
                assert_eq!(e,epoch);
                println!("IN_FLIGHT kind={kind} request={request} ms={} depth={depth} busy={busy} epoch={e}",m.soc.periph.ms());
                reached=true;break;
            }
        }
        if reached {break;}
        if m.soc.usb.midi_pending()!=0 {println!("NOT_REACHED kind={kind} host OUT not drained");return None;}
    }
    if !reached {println!("NOT_REACHED kind={kind} full busy sender");return None;}
    // A second read after natural execution distinguishes a stable blocked
    // sender from a transient final packet publication.
    advance(&mut m,1);
    if state(&m,s)!=(1,64,epoch) {println!("NOT_REACHED kind={kind} sender not blocked at EP0 start");return None;}
    let start=m.soc.periph.ms();
    assert!(start-entry_ms<1000,"OTA first read timeout could mask active session");
    if kind==0 {
        m.soc.usb.witness_hold_midi_in(false);
        let replies=collect(&mut m,100);
        let valid=replies.len()==issued&&replies.iter().all(|r|valid_identity(r));
        let drained=state(&m,s)==(0,0,epoch);
        let fresh=fresh_identity(&mut m);
        println!("CONTROL kind=0 replies={} valid={valid} drained={drained} fresh={fresh}",replies.len());
        return Some(valid&&drained&&fresh);
    }
    // The existing exact host probe intentionally refuses unsafe overlapping
    // control transfers or partial host framing; never bypass those guards.
    assert!(configuration(&mut m,Some(if kind==2{0}else{1})).is_empty());
    let observed=state(&m,s);
    if observed.2==epoch {println!("NOT_REACHED kind={kind} no configuration epoch change");return None;}
    if kind==2 {assert!(configuration(&mut m,Some(1)).is_empty());}
    assert_eq!(configuration(&mut m,None),[1]);
    advance(&mut m,5);
    let after=state(&m,s);
    let cleared=after.0==0&&after.1==0;
    let staged=m.soc.usb.witness_midi_in_ready();
    m.soc.usb.witness_hold_midi_in(false);
    let stale=collect(&mut m,25);
    let fresh=fresh_identity(&mut m);
    // CY1 foreground service is not assumed available while OTA waits.
    // The normal-mode witness already proves pre-lease generation rejection.
    // Here require a new OTA identity response before the old sender's timeout.
    // Session exit and later package-read retries are separately recorded, not
    // silently treated as generation-fenced OTA-session semantics.
    assert!(m.soc.periph.ms()-start<500,"sender timeout could mask result");
    let transport_ok=cleared&&!staged&&stale.is_empty()&&fresh;
    println!("OTA_SENDER_VERDICT kind={kind} before={epoch} after={after:?} cleared={cleared} staged={staged} stale={} fresh={fresh} transport_ok={transport_ok}",stale.len());
    if !transport_ok {return Some(false);}
    // No package bytes are ever provided. Observe the ordinary bounded read
    // timeout path and subsequent actual CY1 service. Emulated flash is private
    // and discarded with Machine; no flash image or firmware is published.
    let mut late=Vec::new();
    for _ in 0..16 {advance(&mut m,1000);late.extend(m.soc.usb.midi_take());}
    let retries=late.iter().filter(|r|valid_initial_read(r)).count();
    println!("OTA_TIMEOUT kind={kind} later_read_retries={retries} total_late_frames={} ms={}",late.len(),m.soc.periph.ms());
    // After the normal OTA timeout, lease expiry can independently retire a
    // companion session; do not require an old-session rejection here or
    // report it as an epoch witness. Require actual fresh CY1 negotiation.
    let fresh_session=discover(&mut m,92)==(2,vec![8,1,0,0,8,2]);
    println!("OTA_RETURN kind={kind} cy1_service_recovered={fresh_session} (post-timeout; not pre-lease causality)");
    Some(fresh_session)
}
fn main() {
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),6);
    let image=fs::read(&args[1]).expect("emulator-only XIP");
    let s=Symbols{busy:addr(&args[2]),rd:addr(&args[3]),wr:addr(&args[4]),epoch:addr(&args[5])};
    let mut unqualified=false;
    for kind in [0,1,2] {
        match scenario(&image,s,kind) {
            Some(true)=>{},
            Some(false)=>{println!("FAIL actual OTA-mode in-flight sender kind={kind}");std::process::exit(1);}
            None=>{unqualified=true; if kind==0 {break;}}
        }
    }
    if unqualified {println!("NOT_REACHED actual OTA-mode in-flight sender");std::process::exit(2);}
    println!("PASS actual OTA-mode in-flight sender configuration recovery");
}
