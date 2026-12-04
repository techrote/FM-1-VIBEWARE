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

fn request(session:u8)->[u8;16] {
    [0xf0,0x7d,b'C',b'Y',1,0,1,session,0,0,0,0,0,1,8,0xf7]
}
fn staged(m:&mut Machine,session:u8) {
    assert!(m.soc.usb.midi_take().is_empty());
    assert!(!m.soc.usb.witness_midi_in_ready());
    m.soc.usb.witness_hold_midi_in(true);
    m.soc.usb.midi_send(&request(session));
    let deadline=m.soc.periph.ms()+100;
    for _ in 0..2_000_000 {
        if m.soc.usb.midi_pending()==0 && m.soc.usb.witness_midi_in_ready() {
            println!("STAGED session={session} ms={}",m.soc.periph.ms());
            return;
        }
        if m.soc.periph.ms()>=deadline {break;}
        m.run(8192).expect("actual CPU waiting for staged MIDI IN");
    }
    panic!("staged hardware TX NOT_REACHED");
}
fn resume(m:&mut Machine)->Vec<Vec<u8>> {
    m.soc.usb.witness_hold_midi_in(false);
    let mut out=Vec::new();
    for _ in 0..25 {
        advance(m,1);
        out.extend(m.soc.usb.midi_take());
    }
    out
}
fn scenario(image:&[u8],kind:u8)->bool {
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image.to_vec(),0x02000120,&opts);
    m.soc.usb_plug();advance(&mut m,1200);
    assert!(m.soc.usb.product().is_some());
    assert_eq!(configuration(&mut m,None),[1]);
    assert_eq!(discover(&mut m,91),(2,vec![8,1,0,0,8,2]));
    staged(&mut m,91);
    let start=m.soc.periph.ms();
    if kind==2 {
        assert!(configuration(&mut m,Some(0)).is_empty());
        assert_eq!(configuration(&mut m,None),[0]);
    }
    if kind!=0 {
        assert!(configuration(&mut m,Some(1)).is_empty());
        assert_eq!(configuration(&mut m,None),[1]);
    }
    println!("AFTER_EP0 kind={kind} ready={}",m.soc.usb.witness_midi_in_ready());
    let replies=resume(&mut m);
    println!("RESUMED kind={kind} replies={replies:02x?}");
    if kind==0 {
        assert_eq!(replies.len(),1,"same-generation positive control");
        let r=&replies[0];
        assert_eq!(&r[7..13],&request(91)[7..13]);
        assert_eq!(r[6],2);
        println!("CONTROL same-generation staged response delivered");
        return true;
    }
    let old=discover(&mut m,91);
    let fresh=discover(&mut m,92);
    assert!(m.soc.periph.ms()-start<1500,"lease could have expired");
    let retired=old==(9,vec![3])&&fresh==(2,vec![8,1,0,0,8,2]);
    println!("STAGED_VERDICT kind={kind} old_replies={} retired={retired}",replies.len());
    replies.is_empty() && retired
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),2);
    let image=fs::read(&args[1]).expect("emulator-only XIP");
    assert!(scenario(&image,0));
    let same=scenario(&image,1);
    let cycle=scenario(&image,2);
    if !same||!cycle{std::process::exit(1);}
}
