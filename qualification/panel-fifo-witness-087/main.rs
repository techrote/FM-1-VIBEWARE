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


use fm1_soc::periph::{Action,key_id};
use fm1_soc::RAM_BASE;
fn press(m:&mut Machine,name:&str) {
    let id=key_id(name).expect("reviewed panel key");
    m.soc.periph.apply(&Action::Key{id,down:true}); advance(m,80);
    m.soc.periph.apply(&Action::Key{id,down:false}); advance(m,80);
}
fn boot(image:&[u8])->Machine {
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image.to_vec(),0x02000120,&opts);
    // This witness compares the actual ALNK/DAC samples in periph.audio,
    // not the optional USB isochronous stream. Requesting USB recording
    // leaves audio_want set and deliberately prevents the EP0 host probe.
    // Keep the original host EP0 exclusion predicates intact.
    m.soc.usb_plug(); advance(&mut m,1200);
    println!("BOOT pcm_source=ALNK_DAC usb_recording_requested=false samples={}", m.soc.periph.audio.len());
    assert!(m.soc.usb.product().is_some());
    assert_eq!(configuration(&mut m,None),[1]);
    press(&mut m,"PLAY");
    assert_eq!(discover(&mut m,91),(2,vec![8,1,0,0,8,2]));
    m
}

// Only host-facing inputs, normal CPU execution and read-only ELF observations.
// A full queue before sending is not sufficient: observe the first reservation
// still unadmitted at depth eight, without panic, and correlate the actual BUSY.
fn read(m:&Machine,addr:u32,off:u32)->u8 {m.soc.ram.read8(addr-RAM_BASE+off)}
fn depth(m:&Machine,p:u32)->u8 {read(m,p,128)}
fn request(op:u8,seq:u16,changed:bool)->Vec<u8>{
    let mut b=vec![0xf0,0x7d,b'C',b'Y',1,0,op,91,0,0,0,(seq&127) as u8,(seq>>7) as u8,0];
    let payload=if op==5 {vec![1,0,0,0,0,1,if changed{126}else{127},1,92,1,0,0]} else {vec![1,0,0,0,0]};
    b[13]=payload.len() as u8;b.extend(payload);b.push(0xf7);b
}
fn response(m:&mut Machine,b:&[u8],p:u32,c:u32)->(Vec<u8>,bool,bool){
    assert!(m.soc.usb.midi_take().is_empty());
    assert_eq!(m.soc.usb.midi_pending(),0);
    m.soc.usb.midi_send(b);
    let deadline=m.soc.periph.ms()+100;
    let mut full=false;let mut panic_seen=false;
    while m.soc.periph.ms()<deadline{
        m.run(32).expect("actual CPU/USB execution");
        let n=depth(m,p);let panic=read(m,p,129);
        assert!(n<=8);
        panic_seen|=panic!=0;
        if n==8 && panic==0 && read(m,p,130)==0 &&
            read(m,c,16)==1 && read(m,c,17)==0 {full=true;}
        let mut replies=m.soc.usb.midi_take();
        if replies.is_empty(){continue;}
        assert_eq!(replies.len(),1);
        let a=replies.remove(0);
        assert!(a.len()>=15 && a.len()==15+a[13] as usize && a.last()==Some(&0xf7));
        assert_eq!(&a[..6],&b[..6]);assert_eq!(&a[7..13],&b[7..13]);
        println!("REPLY seq={} op={} status={:?} full_reserved={full} panic_seen={panic_seen}",
            b[11],a[6],a.get(19));
        return(a,full,panic_seen);
    }
    panic!("no correlated actual reply")
}
fn status(a:&[u8],op:u8)->u8{
    assert_eq!(a[6],op);assert_eq!(a[13],6);
    assert_eq!(&a[14..19],&[1,0,0,0,0]);a[19]
}
fn terminal(m:&mut Machine,p:u32,c:u32,mut seq:u16)->u8{
    for _ in 0..8 {
        advance(m,10);let (a,_,_)=response(m,&request(14,seq,false),p,c);
        seq+=1;let s=status(&a,15);
        if s==2{continue;}
        assert!([3,4,5,6].contains(&s),"unexpected terminal state {s}");
        let (a,_,_)=response(m,&request(16,seq,false),p,c);
        assert_eq!(status(&a,17),1);
        assert_eq!(read(m,p,130),0);
        let (a,_,_)=response(m,&request(5,seq+1,false),p,c);
        assert_eq!((a[6],a[13],a[14]),(9,1,4),"acked ticket replay");
        return s
    }
    panic!("no terminal receipt")
}
fn positive(image:&[u8],p:u32,c:u32){
    let mut m=boot(image);
    let(a,_,_)=response(&mut m,&request(5,1,false),p,c);
    assert_eq!(status(&a,13),2);
    assert_eq!(terminal(&mut m,p,c,2),3);
    let start=m.soc.periph.audio.len();advance(&mut m,100);
    assert!(m.soc.periph.audio[start..].iter().any(|s|*s!=0));
    println!("POSITIVE actual mapped gesture applied, acknowledged, replay rejected, audio present");
}
// Unlike 087, no long encoder detent train can continue feeding the
// producer after the host stops. Limit the number of physical presses and
// send before/at capacity so USB service can coincide with the final scan.
// Panic remains disqualifying throughout pressure, dispatch and drainage.
fn attempt(image:&[u8],p:u32,c:u32,phase:u64,spacing_us:u64,limit:u8,trigger:u8,detent:bool)->(u8,bool){
    let mut m=boot(image);advance(&mut m,10+phase);
    if detent {m.soc.periph.apply(&Action::Enc{enc:2,clicks:1});}
    let start=m.soc.periph.cycles;
    let spacing=(m.soc.periph.hz*spacing_us/1_000_000).max(1);
    let deadline=m.soc.periph.ms()+35;
    let mut key=0u8;let mut max=0u8;let mut ready=false;
    while m.soc.periph.ms()<deadline {
        let cycles=m.soc.periph.cycles;
        while key<limit && cycles>=start+spacing*(key as u64){
            m.soc.periph.apply(&Action::Key{id:14+key,down:true});key+=1;
        }
        m.run(32).expect("actual panel scan and audio boundary");
        let n=depth(&m,p);assert!(n<=8);max=max.max(n);
        if read(&m,p,129)!=0 {
            println!("PRESSURE_PANIC phase={phase} spacing_us={spacing_us} limit={limit} trigger={trigger} detent={detent} depth={max} keys={key}");
            return(max,false);
        }
        if n>=trigger && read(&m,p,130)==0{ready=true;break;}
    }
    if !ready{
        println!("NOT_REACHED dispatch phase={phase} spacing_us={spacing_us} limit={limit} trigger={trigger} detent={detent} max_panel_depth={max}");
        return(max,false);
    }
    println!("DISPATCH phase={phase} spacing_us={spacing_us} limit={limit} trigger={trigger} detent={detent} depth={} keys={key}",depth(&m,p));
    // No more key presses or encoder turns after dispatch, including while
    // waiting for USB. Already pressed keys remain held until after drainage.
    let(a,full,panic_seen)=response(&mut m,&request(5,1,false),p,c);
    if full{max=8;}
    let s=status(&a,13);
    if s==2{
        let terminal=terminal(&mut m,p,c,2);
        println!("NOT_REACHED queue drained before mapped dispatch terminal={terminal}");
        return(max,false);
    }
    assert_eq!(s,1,"unexpected initial submit status");
    if !full || panic_seen{
        println!("INCONCLUSIVE BUSY without unambiguous full nonpanic reservation");
        return(max,false);
    }
    // Observe actual natural drainage at the same granularity as dispatch,
    // not a single large advance which could miss a local overflow panic.
    let until=m.soc.periph.ms()+120;
    while m.soc.periph.ms()<until {
        m.run(32).expect("actual audio drainage");
        if read(&m,p,129)!=0{
            println!("INCONCLUSIVE panic after BUSY during drainage");
            return(max,false);
        }
    }
    assert_eq!(depth(&m,p),0);
    for id in 14..14+key{m.soc.periph.apply(&Action::Key{id,down:false});}
    advance(&mut m,30);
    assert_eq!(depth(&m,p),0);assert_eq!(read(&m,p,129),0);
    let(a,_,panic_seen)=response(&mut m,&request(5,2,true),p,c);
    assert!(!panic_seen);
    assert_eq!((a[6],a[13],a[14]),(9,1,4));
    let(a,_,panic_seen)=response(&mut m,&request(5,3,false),p,c);
    assert!(!panic_seen);assert_eq!(status(&a,13),2);
    let terminal=terminal(&mut m,p,c,4);
    if ![3,4].contains(&terminal){
        println!("INCONCLUSIVE panel panic/refusal during stress terminal={terminal}");
        return(max,false);
    }
    println!("PASS actual full panel FIFO BUSY immutable retry terminal={terminal} phase={phase} spacing_us={spacing_us} limit={limit} trigger={trigger} detent={detent}");
    (max,true)
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),4);
    let image=fs::read(&args[1]).expect("emulator-only XIP");
    let p=u32::from_str_radix(&args[2],16).expect("panel symbol");
    let c=u32::from_str_radix(&args[3],16).expect("companion symbol");
    assert!((RAM_BASE..RAM_BASE+0x100000).contains(&p));
    assert!((RAM_BASE..RAM_BASE+0x100000).contains(&c));
    positive(&image,p,c);
    let mut max=0;
    // Bounded distinct pressure shapes, not a replay of the 087 train.
    for (limit,spacing,detent) in [(9,250,false),(12,250,false),(12,750,false),(12,500,true),(16,500,false),(16,750,true)] {
        for trigger in [7,8,6] {
            for phase in 0..8 {
                let (n,pass)=attempt(&image,p,c,phase,spacing,limit,trigger,detent);max=max.max(n);
                if pass{return;}
            }
        }
    }
    println!("NOT_REACHED_OR_INCONCLUSIVE actual full panel FIFO BUSY max_panel_depth={max}");
    std::process::exit(2)
}
