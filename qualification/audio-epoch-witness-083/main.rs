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
fn run_to(m:&mut Machine,cycles:u64) {
    for _ in 0..4_000_000 {
        if m.soc.periph.cycles>=cycles{return;}
        m.run(64).expect("actual CPU to matched configuration time");
    }
    panic!("matched time not reached");
}
fn reference(image:&[u8],kind:u8,cycles:u64,start:usize)->Vec<i16>{
    let mut m=boot(image);
    run_to(&mut m,cycles);
    if kind==2 {assert!(configuration(&mut m,Some(0)).is_empty());}
    if kind!=0 {assert!(configuration(&mut m,Some(1)).is_empty());}
    capture(&mut m,start)
}
fn positive(image:&[u8],panel:u32)->bool{
    let mut m=boot(image);advance(&mut m,10);
    let start=m.soc.periph.audio.len();let cycles=m.soc.periph.cycles;
    submit(&mut m);
    let mut applied=false;
    let deadline=m.soc.periph.ms()+100;
    while m.soc.periph.ms()<deadline {
        m.run(128).expect("actual CPU for positive control");
        let s=receipt(&m,panel);
        if s==2 {applied=true;break;}
        if [3,4,5,6].contains(&s){break;}
        let _=m.soc.usb.midi_take();
    }
    let actual=capture(&mut m,start);
    let control=reference(image,0,cycles,start);
    let diff=compare(&actual,&control);
    println!("POSITIVE applied={applied} pcm_diff={diff} values={SAMPLES}");
    applied && diff>0
}
#[derive(Default, Debug)]
struct Timing {
    epoch: Option<u64>,
    foreground_retire: Option<u64>,
    audio_entry: Option<u64>,
    audio_owner: Option<u64>,
    ep0_start: Option<u64>,
    ep0_done: Option<u64>,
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
// Pinned 240 MHz emulator, 1 ms USB frame, Dinghy 256 stereo frames
// and emulator FRAME_T4=544 / T4_HZ=24 MHz. Not physical timings.
const USB_FRAME_CYCLES:u64=240_000;
const AUDIO_HALF_CYCLES:u64=1_392_640;
fn guided_frames(t:&Timing)->Vec<(u64,u64,u64)> {
    let (Some(epoch),Some(close),Some(audio),Some(start),Some(done))=
        (t.epoch,t.foreground_retire,t.audio_entry,t.ep0_start,t.ep0_done)
        else{return vec![];};
    if !(epoch<close && close<audio) {return vec![];}
    let frame=epoch/USB_FRAME_CYCLES*USB_FRAME_CYCLES;
    if !(frame>=USB_FRAME_CYCLES && start>=frame-USB_FRAME_CYCLES &&
         start<frame && done==frame+USB_FRAME_CYCLES) {
        println!("INCONCLUSIVE pilot frame lattice epoch={epoch} trigger={start} done={done}");
        return vec![];
    }
    let window=close-epoch;
    let mut candidates=vec![];
    // Forecast natural later frame coincidences, not synthetic interrupts.
    // Actual audio entry contains variable latency; forecasts are hypotheses.
    for k in 1..=80u64 {
        let edge=audio+k*AUDIO_HALF_CYCLES;
        let n=(edge-epoch)/USB_FRAME_CYCLES;
        let shift=n*USB_FRAME_CYCLES;
        let gap=edge-(epoch+shift);
        if shift>0 && gap>0 && gap<=window {
            candidates.push((shift,frame+shift,gap));
        }
    }
    candidates.sort_by_key(|&(shift,_,gap)| (gap.abs_diff(window/2),shift));
    candidates.truncate(2);
    candidates
}
// Only natural timing is varied. Guest RAM is observed, never modified.
// A pending-at-start request is NOT proof that the EP0 transition won.
// Require the epoch to change while the receipt is still pending or retired,
// reject any observed post-epoch application, and compare actual PCM.
fn attempt(image:&[u8],panel:u32,epoch:u32,audio_lo:u32,audio_hi:u32,session_offset:u32,in_audio:u32,kind:u8,phase:u64,target_frame:Option<u64>,timing:&mut Timing)->Option<bool>{
    let mut m=boot(image);advance(&mut m,10);
    assert_eq!(m.soc.periph.hz,240_000_000);
    assert_eq!(m.soc.periph.cycle_ticks,1);
    let base=m.soc.periph.cycles;
    let wanted=base.checked_add(phase).expect("bounded relative cycle offset");
    if phase!=0 && !seek_cycle(&mut m,wanted) {
        println!("NOT_REACHED submit cycle requested={wanted} actual={}",m.soc.periph.cycles);
        return None;
    }
    println!("SUBMIT kind={kind} offset_cycles={phase} cycle={} sample={}",m.soc.periph.cycles,m.soc.periph.audio.len());
    let start=m.soc.periph.audio.len();
    let prior=generation(&m,epoch);
    submit(&mut m);
    let deadline=m.soc.periph.ms()+100;
    let mut trigger=None;
    while m.soc.periph.ms()<deadline {
        let now=m.soc.periph.cycles;
        if target_frame.is_some_and(|f| now>=f) {
            println!("NOT_REACHED planned EP0 frame missed kind={kind} frame={target_frame:?} cycle={now}");
            break;
        }
        m.run(if target_frame.is_some_and(|f| f-now<=1024) {1} else {64})
            .expect("actual CPU waiting for pending receipt");
        let _=m.soc.usb.midi_take();
        let s=receipt(&m,panel);
        let now=m.soc.periph.cycles;
        let eligible=target_frame.is_none_or(|f| now>=f-USB_FRAME_CYCLES && now<f);
        if eligible && s==1 && m.soc.usb.midi_pending()==0 {
            if m.soc.usb.config_probe_start(Some(if kind==2{0}else{1})) {
                trigger=Some(now);break;
            }
        }
        if [2,3,4,5,6].contains(&s){break;}
    }
    let Some(cycles)=trigger else {
        println!("NOT_REACHED kind={kind} phase={phase} pending_ep0_start=false");
        return None;
    };
    timing.ep0_start=Some(cycles);
    println!("EP0_START kind={kind} phase={phase} cycle={cycles} target_frame={target_frame:?}");
    let mut reached=false;let mut applied_before=false;let mut applied_after=false;
    let mut retired=false;let mut audio_first=false;let mut last_state=1u8;let mut last_epoch=prior;
    let deadline=m.soc.periph.ms()+200;
    let mut finished=false;
    let mut observed_owner=false;
    let mut schedule=vec![(cycles,Some(if kind==2{0}else{1}))];
    while m.soc.periph.ms()<deadline {
        // Single-instruction observation through the next audio boundary.
        // No guest writes or synthetic interrupts.
        let pre_pc=m.cpu.pc;
        let pre_session=m.soc.ram.read32(panel-RAM_BASE+session_offset);
        let pre_audio=m.soc.ram.read8(in_audio-RAM_BASE);
        let pre_cycles=m.soc.periph.cycles;
        let budget=1;
        m.run(budget).expect("actual CPU during pending EP0");
        let s=receipt(&m,panel);let e=generation(&m,epoch);
        let now=m.soc.periph.cycles;
        let pc=m.cpu.pc;
        let post_audio=m.soc.ram.read8(in_audio-RAM_BASE);
        if e!=last_epoch {
            if timing.epoch.is_none(){timing.epoch=Some(now);}
            println!("EPOCH_EDGE kind={kind} phase={phase} pre_cycle={pre_cycles} cycle={now} pre_pc={pre_pc:08x} pc={pc:08x} pre_audio={pre_audio} audio={post_audio} receipt={s}");
        }
        if e!=prior && timing.audio_entry.is_none() && !(audio_lo..audio_hi).contains(&pre_pc) && (audio_lo..audio_hi).contains(&pc) {
            timing.audio_entry=Some(now);
            println!("AUDIO_ENTRY kind={kind} phase={phase} pre_cycle={pre_cycles} cycle={now} pre_pc={pre_pc:08x} pc={pc:08x} receipt={s}");
        }
        if e!=prior && pre_audio==0 && post_audio==1 && timing.audio_owner.is_none(){
            timing.audio_owner=Some(now);
            observed_owner=true;
            println!("AUDIO_OWNER kind={kind} phase={phase} cycle={now} pc={pc:08x} receipt={s}");
        }
        if e!=last_epoch || s!=last_state {
            println!("OBS kind={kind} phase={phase} ms={} epoch={e} receipt={s} previous_receipt={last_state}",m.soc.periph.ms());
        }
        if e!=prior && last_epoch==prior && last_state==1 && [1,6].contains(&s) {reached=true;}
        if [2,3,4].contains(&s) {
            if e==prior {applied_before=true;} else if reached {applied_after=true;}
        }
        if e!=prior && s==6 {
            retired=true;
            // Foreground close consumes under IRQ exclusion. Require the
            // exact audio ISR PC and existing volatile audio-owner flag while the
            // panel session is still live. app_audio is inlined in this ELF.
            let pc=m.cpu.pc;
            let session=m.soc.ram.read32(panel-RAM_BASE+session_offset);
            let audio_raw=m.soc.ram.read8(in_audio-RAM_BASE);
            let audio_active=audio_raw==1;
            if last_state!=6 {
                if pre_audio==0 && audio_raw==0 && timing.foreground_retire.is_none(){
                    timing.foreground_retire=Some(now);
                }
                println!("RETIRE_EDGE kind={kind} phase={phase} previous_receipt={last_state} receipt={s} previous_epoch={last_epoch} epoch={e} pre_pc={pre_pc:08x} post_pc={pc:08x} pre_session={pre_session} post_session={session} pre_audio={pre_audio} post_audio={audio_raw} pre_cycles={pre_cycles} post_cycles={} budget={budget} pre_isr={} post_isr={}",m.soc.periph.cycles,(audio_lo..audio_hi).contains(&pre_pc),(audio_lo..audio_hi).contains(&pc));
            }
            if !audio_first && last_state==1 && session!=0 && audio_active && (audio_lo..audio_hi).contains(&pc) {
                audio_first=true;
                println!("AUDIO_FIRST kind={kind} phase={phase} epoch={e} pc={pc:08x} session={session} receipt={s} in_audio={audio_active}");
            }
        }
        last_state=s;last_epoch=e;
        if !finished {
            if let Some(result)=m.soc.usb.config_probe_take() {
                assert!(result.expect("EP0 status stage failed").is_empty());
                finished=true;
                timing.ep0_done=Some(now);
                println!("EP0_DONE kind={kind} phase={phase} cycle={now} pc={pc:08x} receipt={s}");
            }
        }
        if finished && observed_owner && (s==0 || applied_before || applied_after) {break;}
    }
    assert!(finished,"EP0 incomplete");
    println!("CALIBRATION kind={kind} offset_cycles={phase} timing={timing:?} post_epoch_owner={observed_owner}");
    if let Some(frame)=target_frame {
        let actual_frame=timing.epoch.map(|e| e/USB_FRAME_CYCLES*USB_FRAME_CYCLES);
        println!("FRAME_RESULT kind={kind} intended={frame} observed={actual_frame:?} matched={}",actual_frame==Some(frame));
    }
    if applied_after {println!("FAIL actual post-epoch application kind={kind}");return Some(false);}
    if kind==2 {
        schedule.push((m.soc.periph.cycles,Some(1)));
        assert!(config_fine(&mut m,Some(1)).is_empty());
    }
    schedule.push((m.soc.periph.cycles,None));
    assert_eq!(config_fine(&mut m,None),[1]);
    let actual=capture(&mut m,start);
    if !reached || applied_before {
        println!("NOT_REACHED kind={kind} phase={phase} epoch_before_apply=false");
        return None;
    }
    let drained=receipt(&m,panel)==0;
    if !drained {println!("FAIL actual post-epoch receipt not consumed kind={kind} phase={phase}");return Some(false);}
    // PLATFORM084 already qualified functional cancellation. Only repeat the
    // expensive matched PCM reference when the additional causal gate reaches.
    if !audio_first && !applied_after {
        println!("NOT_REACHED_AUDIO_FIRST kind={kind} phase={phase} retired_observed={retired} drained={drained}");
        return None;
    }
    if !observed_owner {
        println!("INCONCLUSIVE no post-epoch audio ownership observed");
        return None;
    }
    let Some(control)=matched_reference(image,&schedule,start) else{return None;};
    let diff=compare(&actual,&control);
    let old=discover(&mut m,91); let fresh=discover(&mut m,92);
    let session_ok=old==(9,vec![3]) && fresh==(2,vec![8,1,0,0,8,2]);
    println!("AUDIO_VERDICT kind={kind} phase={phase} reached={reached} retired_observed={retired} audio_first={audio_first} drained={drained} applied_after={applied_after} pcm_diff={diff} values={SAMPLES} session_ok={session_ok}");
    // A differing waveform without observed application is ambiguous; classify
    // separately, never equate a missed boundary with successful cancellation.
    if applied_after || !session_ok {return Some(false);}
    if diff!=0 {println!("INCONCLUSIVE kind={kind} actual PCM differs without observed application");return None;}
    if audio_first {Some(true)} else {None}
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),8);
    let image=fs::read(&args[1]).expect("emulator-only XIP");
    let panel=u32::from_str_radix(&args[2],16).expect("exact ELF panel symbol");
    let epoch=u32::from_str_radix(&args[3],16).expect("exact ELF epoch symbol");
    let audio_lo=u32::from_str_radix(&args[4],16).expect("exact ELF audio ISR symbol");
    let audio_size=u32::from_str_radix(&args[5],16).expect("exact ELF audio ISR size");
    let session_offset:u32=args[6].parse().expect("compiler-checked panel session offset");
    assert!(session_offset <= 144 && session_offset % 4 == 0);
    let in_audio=u32::from_str_radix(&args[7],16).expect("exact ELF audio owner flag");
    assert!((RAM_BASE..RAM_BASE+0x100000).contains(&in_audio));
    assert!(audio_size>0);let audio_hi=audio_lo.checked_add(audio_size).expect("callback range");
    println!("AUDIO_ISR range={audio_lo:08x}..{audio_hi:08x} in_audio={in_audio:08x}");
    assert!((RAM_BASE..RAM_BASE+0x100000).contains(&panel));
    assert!((RAM_BASE..RAM_BASE+0x100000).contains(&epoch));
    assert!(positive(&image,panel),"positive mapped audio control");
    let mut all=true;
    for kind in [1,2] {
        let mut pass=false;
        let mut calibration=Timing::default();
        match attempt(&image,panel,epoch,audio_lo,audio_hi,session_offset,in_audio,kind,0,None,&mut calibration) {
            Some(true)=>pass=true,
            Some(false)=>{println!("FAIL actual post-epoch application/session kind={kind}");std::process::exit(1);}
            None=>{}
        }
        let frames=guided_frames(&calibration);
        println!("GUIDED_FRAMES kind={kind} (shift,frame,predicted_gap)={frames:?} from={calibration:?}");
        for (phase,frame,_) in frames {
            if pass {break;}
            let mut measured=Timing::default();
            match attempt(&image,panel,epoch,audio_lo,audio_hi,session_offset,in_audio,kind,phase,Some(frame),&mut measured) {
                Some(true)=>{pass=true;break;}
                Some(false)=>{println!("FAIL actual post-epoch application/session kind={kind}");std::process::exit(1);}
                None=>{}
            }
        }
        if !pass {all=false;println!("UNQUALIFIED kind={kind}");}
    }
    if all {println!("PASS actual audio-first receipt retirement and configuration cancellation");}
    else {println!("NOT_REACHED_OR_INCONCLUSIVE actual pending configuration audio cancellation");std::process::exit(2);}
}
