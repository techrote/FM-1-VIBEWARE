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
fn submit(m:&mut Machine) {
    assert!(m.soc.usb.midi_take().is_empty());
    // Same actual mapped dry gesture as the paired USB smoke.
    let b=[0xf0,0x7d,b'C',b'Y',1,0,5,91,0,0,0,1,0,12,
           1,0,0,0,0,1,0,0,0,0,127,1,0xf7];
    m.soc.usb.midi_send(&b);
}
fn receipt(m:&Machine,panel:u32)->u8 { m.soc.ram.read8(panel-RAM_BASE+130) }
fn generation(m:&Machine,epoch:u32)->u32 { m.soc.ram.read32(epoch-RAM_BASE) }
const SAMPLES:usize=8192;
fn capture(m:&mut Machine,start:usize)->Vec<i16> {
    advance(m,160);
    let p=&m.soc.periph.audio[start..];
    assert!(p.len()>=SAMPLES,"insufficient actual PCM");
    p[..SAMPLES].to_vec()
}
fn compare(a:&[i16],b:&[i16])->usize {
    assert_eq!(a.len(),b.len());
    a.iter().zip(b).filter(|(x,y)|x!=y).count()
}
fn seek_cycle(m:&mut Machine,target:u64)->bool {
    for _ in 0..4_000_000 {
        let now=m.soc.periph.cycles;
        if now>=target {return now==target;}
        m.run(if target-now>1024 {64} else {1}).expect("natural cycle-relative execution");
    }
    false
}
fn config_fine(m:&mut Machine,value:Option<u8>)->Vec<u8> {
    assert!(m.soc.usb.config_probe_start(value),"matched EP0 probe refused");
    let deadline=m.soc.periph.ms()+200;
    for _ in 0..8_000_000 {
        if m.soc.periph.ms()>=deadline {break;}
        m.run(1).expect("natural matched EP0 execution");
        if let Some(r)=m.soc.usb.config_probe_take(){return r.expect("matched EP0 failed");}
    }
    panic!("matched EP0 incomplete");
}
fn matched_reference(image:&[u8],schedule:&[(u64,Option<u8>)],start:usize)->Option<Vec<i16>>{
    let mut m=boot(image);
    for &(cycle,value) in schedule {
        if !seek_cycle(&mut m,cycle) {
            println!("INCONCLUSIVE reference external timing requested={cycle} actual={}",m.soc.periph.cycles);
            return None;
        }
        let r=config_fine(&mut m,value);
        if value.is_none(){assert_eq!(r,[1]);} else {assert!(r.is_empty());}
    }
    Some(capture(&mut m,start))
}

// PLATFORM099: close only the 30 original nonzero phase rows.
// Phase zero retains the separately matched PLATFORM085 functional evidence
// and AQ052 observed ordering, subject to independent applicability review.
// No production changes, no guest writes, no causal existence sweep.
#[derive(Default, Debug)]
struct Trace {
    first_epoch: Option<u64>,
    applied: Option<u64>,
    retired: Option<u64>,
    audio_first: bool,
    pending_at_epoch: bool,
    invalid: bool,
}
fn config_observed(m:&mut Machine,panel:u32,epoch:u32,prior:u32,
                   audio_lo:u32,audio_hi:u32,in_audio:u32,session_offset:u32,
                   trace:&mut Trace,kind:u8,phase:u64)->Vec<u8>{
    let deadline=m.soc.periph.ms()+200;
    let mut previous=receipt(m,panel);
    let mut previous_epoch=generation(m,epoch);
    for _ in 0..8_000_000 {
        if m.soc.periph.ms()>=deadline {break;}
        let pre_pc=m.cpu.pc;
        let pre_audio=m.soc.ram.read8(in_audio-RAM_BASE);
        m.run(if previous==0 {32} else {1}).expect("actual CPU during EP0");
        let s=receipt(m,panel);
        let e=generation(m,epoch);
        let now=m.soc.periph.cycles;
        if e!=previous_epoch || s!=previous {
            println!("PHASE_EDGE kind={kind} phase={phase} cycle={now} previous_epoch={previous_epoch} epoch={e} previous_receipt={previous} receipt={s} pre_pc={pre_pc:08x} pc={:08x} pre_audio={pre_audio} audio={}",m.cpu.pc,m.soc.ram.read8(in_audio-RAM_BASE));
        }
        if e!=prior && trace.first_epoch.is_none(){
            trace.first_epoch=Some(now);
            trace.pending_at_epoch=previous==1 && [1,6].contains(&s);
        }
        if s!=previous {
            match s {
                0 => {},
                1 => {trace.invalid=true;},
                2 => {
                    if previous!=1 || e!=prior || trace.applied.is_some(){trace.invalid=true;}
                    trace.applied=Some(now);
                },
                6 => {
                    if previous!=1 || e==prior || trace.retired.is_some(){trace.invalid=true;}
                    trace.retired=Some(now);
                    trace.audio_first=m.soc.ram.read8(in_audio-RAM_BASE)==1 &&
                        m.soc.ram.read32(panel-RAM_BASE+session_offset)!=0 &&
                        (audio_lo..audio_hi).contains(&m.cpu.pc);
                },
                _ => {trace.invalid=true;}
            }
        }
        previous=s;previous_epoch=e;
        if let Some(r)=m.soc.usb.config_probe_take(){return r.expect("actual EP0 failed");}
    }
    panic!("observed EP0 incomplete");
}
// Independent already-applied control: same original submission schedule and
// absolute capture index, with no configuration transition. Require genuine
// APPLIED receipt; compare it against the separately matched no-edit control.
fn applied_reference(image:&[u8],panel:u32,phase:u64,submit_cycle:u64,start:usize)->Option<Vec<i16>>{
    let mut m=boot(image);advance(&mut m,10+phase);
    if m.soc.periph.cycles!=submit_cycle || m.soc.periph.audio.len()!=start {return None;}
    submit(&mut m);
    let deadline=m.soc.periph.ms()+100;
    while m.soc.periph.ms()<deadline {
        m.run(64).expect("actual CPU for gesture-only reference");
        let s=receipt(&m,panel);
        let _=m.soc.usb.midi_take();
        if s==2 {return Some(capture(&mut m,start));}
        if [3,4,5,6].contains(&s){return None;}
    }
    None
}
fn phase_case(image:&[u8],panel:u32,epoch:u32,audio_lo:u32,audio_hi:u32,
              session_offset:u32,in_audio:u32,kind:u8,phase:u64)->bool{
    let mut m=boot(image);advance(&mut m,10+phase);
    let start=m.soc.periph.audio.len();
    let submit_cycle=m.soc.periph.cycles;
    let prior=generation(&m,epoch);
    submit(&mut m);
    let deadline=m.soc.periph.ms()+100;
    let value=Some(if kind==2{0}else{1});
    let mut trigger=None;
    while m.soc.periph.ms()<deadline {
        m.run(64).expect("actual CPU waiting for original phase pending receipt");
        let _=m.soc.usb.midi_take();
        let s=receipt(&m,panel);
        if s==1 && m.soc.usb.midi_pending()==0 && m.soc.usb.config_probe_start(value){
            trigger=Some(m.soc.periph.cycles);break;
        }
        if [2,3,4,5,6].contains(&s){break;}
    }
    let Some(cycles)=trigger else{
        println!("PHASE_UNQUALIFIED kind={kind} phase={phase} no_pending_trigger");
        return false;
    };
    let mut schedule=vec![(cycles,value)];
    let mut trace=Trace::default();
    assert!(config_observed(&mut m,panel,epoch,prior,audio_lo,audio_hi,in_audio,session_offset,&mut trace,kind,phase).is_empty());
    // Use natural immediate follow-on EP0 transactions, as in the original
    // witness. Record exact initiation cycles for the independent no-edit run.
    if kind==2 {
        schedule.push((m.soc.periph.cycles,Some(1)));
        assert!(m.soc.usb.config_probe_start(Some(1)));
        assert!(config_observed(&mut m,panel,epoch,prior,audio_lo,audio_hi,in_audio,session_offset,&mut trace,kind,phase).is_empty());
    }
    schedule.push((m.soc.periph.cycles,None));
    assert!(m.soc.usb.config_probe_start(None));
    assert_eq!(config_observed(&mut m,panel,epoch,prior,audio_lo,audio_hi,in_audio,session_offset,&mut trace,kind,phase),[1]);
    // Never accept a pending or ambiguous state merely because the EP0
    // status completed; require drain before capture and after capture.
    let settled=receipt(&m,panel)==0;
    let actual=capture(&mut m,start);
    let drained=receipt(&m,panel)==0;
    let old=discover(&mut m,91);let fresh=discover(&mut m,92);
    let session_ok=old==(9,vec![3]) && fresh==(2,vec![8,1,0,0,8,2]);
    let Some(no_edit)=matched_reference(image,&schedule,start) else {
        println!("PHASE_UNQUALIFIED kind={kind} phase={phase} unmatched_reference_timing trace={trace:?}");
        return false;
    };
    let no_edit_diff=compare(&actual,&no_edit);
    let mut applied_diff=None;
    let mut sensitivity=None;
    let order=match (trace.first_epoch,trace.applied,trace.retired){
        (Some(e),Some(a),None) if a<e && !trace.pending_at_epoch => {
            if let Some(control)=applied_reference(image,panel,phase,submit_cycle,start){
                applied_diff=Some(compare(&actual,&control));
                sensitivity=Some(compare(&control,&no_edit));
            }
            "applied-before"
        },
        (Some(e),None,Some(r)) if e<=r && trace.pending_at_epoch => {
            if trace.audio_first {"audio-retired"} else {"foreground-retired"}
        },
        _ => "ambiguous"
    };
    let pcm_ok=match order{
        "applied-before"=>applied_diff==Some(0) && sensitivity.is_some_and(|d|d>0) && no_edit_diff>0,
        "audio-retired"|"foreground-retired"=>no_edit_diff==0,
        _=>false
    };
    let pass=!trace.invalid && settled && drained && session_ok && pcm_ok;
    println!("PHASE_VERDICT kind={kind} phase={phase} order={order} trace={trace:?} settled={settled} drained={drained} no_edit_diff={no_edit_diff} applied_diff={applied_diff:?} sensitivity={sensitivity:?} values={SAMPLES} session_ok={session_ok} pass={pass}");
    pass
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),8);
    let image=fs::read(&args[1]).expect("emulator-only XIP");
    let panel=u32::from_str_radix(&args[2],16).expect("exact ELF panel symbol");
    let epoch=u32::from_str_radix(&args[3],16).expect("exact ELF epoch symbol");
    let audio_lo=u32::from_str_radix(&args[4],16).expect("exact ELF audio ISR symbol");
    let audio_size=u32::from_str_radix(&args[5],16).expect("exact ELF audio ISR size");
    let session_offset:u32=args[6].parse().expect("compiler-checked session offset");
    let in_audio=u32::from_str_radix(&args[7],16).expect("exact ELF audio owner flag");
    assert!(session_offset<=144 && session_offset%4==0);
    assert!(audio_size>0);
    let audio_hi=audio_lo.checked_add(audio_size).expect("audio ISR range");
    for addr in [panel,epoch,in_audio]{assert!((RAM_BASE..RAM_BASE+0x100000).contains(&addr));}
    let mut passed=0;
    for kind in [1,2]{
        for phase in 1..16{
            if phase_case(&image,panel,epoch,audio_lo,audio_hi,session_offset,in_audio,kind,phase){passed+=1;}
        }
    }
    println!("PHASE_TOTAL passed={passed} required=30 phase_zero=retained_scope_pending_QA");
    if passed==30 {println!("PASS missing original phase rows");}
    else {std::process::exit(2);}
}
