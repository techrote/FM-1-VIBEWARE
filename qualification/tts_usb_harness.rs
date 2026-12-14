// SPDX-License-Identifier: MIT
// TTS-INSTRUMENTS-002: drives the actual pi32v2 target through fm1-soc USB.
// No host VOXFORM/GLOSSOLALIA DSP executes in this process.
use fm1_core::Bus;
use fm1_soc::machine::{Machine, Options};
use fm1_soc::periph::{Action,key_id};
use std::fs;
use std::path::Path;
use std::time::Instant;

const STACK_CANARY:u32=0xa55ac33c;
const STACKS:[(u32,u32);2]=[(0x01c74100,0x01c7a000),(0x01c7a100,0x01c7c000)];
const SESSION:u32=42;

fn frame(op:u8,session:u32,sequence:u16,payload:&[u8])->Vec<u8>{
    let mut v=vec![0xf0,0x7d,b'C',b'Y',1,0,op];
    for i in 0..4{v.push(((session>>(i*7))&127) as u8);}
    v.push((sequence&127) as u8);v.push((sequence>>7) as u8);v.push(payload.len() as u8);
    v.extend_from_slice(payload);v.push(0xf7);v
}
fn run_to(m:&mut Machine,ms:u64){
    while m.soc.periph.ms()<ms {m.run(8192).expect("actual target CPU/SoC execution");}
}
fn request(m:&mut Machine,op:u8,session:u32,sequence:u16,payload:&[u8],expected:u8)->Vec<u8>{
    assert!(m.soc.usb.midi_take().is_empty(),"unsolicited stale USB reply");
    let sent=m.soc.periph.ms();
    m.soc.usb.midi_send(&frame(op,session,sequence,payload));
    let deadline=m.soc.periph.ms()+500;
    while m.soc.periph.ms()<deadline{
        m.run(8192).expect("target while processing USB request");
        for reply in m.soc.usb.midi_take(){
            assert!(reply.len()>=15&&reply[0..4]==[0xf0,0x7d,b'C',b'Y']&&reply[reply.len()-1]==0xf7);
            assert_eq!(reply.len(),15+reply[13] as usize);
            assert_eq!(reply[6],expected,"USB operation response: {reply:02x?}");
            let id=(0..4).fold(0u32,|v,i|v|((reply[7+i] as u32)<<(7*i)));
            assert_eq!(id,session);
            assert_eq!(reply[11] as u16|((reply[12] as u16)<<7),sequence);
            println!("usb_reply ms={} rtt_ms={} op={} seq={} bytes={:02x?}",
                     m.soc.periph.ms(),m.soc.periph.ms()-sent,expected,sequence,reply);
            return reply;
        }
    }
    panic!("no actual USB reply for op={op} sequence={sequence}; product={:?} pending={}",
           m.soc.usb.product(),m.soc.usb.midi_pending());
}
fn wav(path:&Path,pcm:&[i16]){
    let bytes=(pcm.len()*2) as u32;let mut v=Vec::with_capacity(bytes as usize+44);
    v.extend(b"RIFF");v.extend((bytes+36).to_le_bytes());v.extend(b"WAVEfmt ");v.extend(16u32.to_le_bytes());
    v.extend(1u16.to_le_bytes());v.extend(2u16.to_le_bytes());v.extend(44100u32.to_le_bytes());
    v.extend(176400u32.to_le_bytes());v.extend(4u16.to_le_bytes());v.extend(16u16.to_le_bytes());
    v.extend(b"data");v.extend(bytes.to_le_bytes());for s in pcm{v.extend(s.to_le_bytes());}
    fs::write(path,v).expect("write actual target PCM");
}
fn audible(pcm:&[i16])->usize{pcm.iter().filter(|s|**s!=0).count()}
fn audible_prefix(pcm:&[i16])->Vec<i16>{
    let first=pcm.iter().position(|s|*s!=0).expect("audible onset")&!1usize;
    let n=std::cmp::min(4096,pcm.len()-first);
    assert!(n>=1024,"audible capture too short");
    pcm[first..first+n].to_vec()
}
fn stack_used(m:&mut Machine,lo:u32,hi:u32)->u32{
    for addr in (lo..hi).step_by(4){if m.soc.read32(addr)!=STACK_CANARY{return hi-addr;}}
    0
}
fn panel_press(m:&mut Machine,name:&str){
    let id=key_id(name).expect("pinned panel mapping");
    m.soc.periph.apply(&Action::Key{id,down:true});let until=m.soc.periph.ms()+80;run_to(m,until);
    m.soc.periph.apply(&Action::Key{id,down:false});let until=m.soc.periph.ms()+80;run_to(m,until);
}
fn pressure(m:&mut Machine){
    run_to(m,1100);
    let names=["N1","N2","N3","N4","N5","N6","N7","N8","N9","N10","N11","N12"];
    for name in names {let id=key_id(name).expect("note key");m.soc.periph.apply(&Action::Key{id,down:true});}
    let until=m.soc.periph.ms()+35;run_to(m,until);
    for name in names {let id=key_id(name).expect("note key");m.soc.periph.apply(&Action::Key{id,down:false});}
    let until=m.soc.periph.ms()+200;run_to(m,until);
}
fn panic_silence(m:&mut Machine,seq:&mut u16,session:u32){
    *seq+=1;request(m,8,session,*seq,&[],4);
    let until=m.soc.periph.ms()+150;run_to(m,until);
    let audio=&m.soc.periph.audio;
    assert!(audio.len()>4410&&audio[audio.len()-4410..].iter().all(|v|*v==0),"panic did not reach silence");
}
fn panic_restart(m:&mut Machine,seq:&mut u16,session:u32,text:&str){
    assert!(!text.is_empty()&&text.len()<=384);
    let begin=m.soc.periph.audio.len();
    // The pinned FM-1 platform exposes one assembled SysEx frame to app code.
    // Pace replacement exactly like CYDaux: Panic ACK, each TextChunk ACK, then
    // TextCommit ACK. The separate raw-MIDI regression below still exercises
    // same-audio-boundary panic->restart event ownership.
    *seq+=1;let panic=request(m,8,session,*seq,&[],4);
    assert_eq!(panic[26]&1,0,"acknowledged panic did not clear gate");
    let applied=text_submit(m,seq,session,0,text);
    assert_eq!(applied[26]&1,1,"post-panic plan was not audio-applied");
    let until=m.soc.periph.ms()+300;run_to(m,until);
    assert!(audible(&m.soc.periph.audio[begin..])>256,"ack-paced post-panic restart produced no speech");
}
fn text_stage(m:&mut Machine,seq:&mut u16,session:u32,mode:u8,text:&str){
    assert!(!text.is_empty()&&text.len()<=384);
    let bytes=text.as_bytes();let mut offset=0usize;
    while offset<bytes.len(){
        let count=std::cmp::min(43,bytes.len()-offset);
        let mut payload=Vec::with_capacity(4+count);
        payload.push(mode);payload.push((offset&127) as u8);payload.push(((offset>>7)&127) as u8);
        payload.push(count as u8);payload.extend_from_slice(&bytes[offset..offset+count]);
        *seq+=1;request(m,10,session,*seq,&payload,4);
        offset+=count;
    }
}
fn text_submit(m:&mut Machine,seq:&mut u16,session:u32,mode:u8,text:&str)->Vec<u8>{
    text_stage(m,seq,session,mode,text);
    *seq+=1;
    request(m,11,session,*seq,&[mode,(text.len()&127) as u8,((text.len()>>7)&127) as u8],4)
}
fn trs_send(m:&mut Machine,bytes:&[u8]){
    for &b in bytes {m.soc.periph.apply(&Action::Midi{b});}
}
fn trs_preset(m:&mut Machine,preset:u8)->Vec<i16>{
    let dropped=m.soc.periph.midi_dropped();
    let capture=capture_after(m,450,|m|trs_send(m,&[0xc0,preset]));
    assert_eq!(m.soc.periph.midi_dropped(),dropped,"TRS UART dropped bytes");
    assert!(audible(&capture)>256,"TRS Program Change produced no target speech");
    capture
}
fn trs_panic(m:&mut Machine){
    trs_send(m,&[0xb0,120,0]);
    let until=m.soc.periph.ms()+150;run_to(m,until);
    let a=&m.soc.periph.audio;
    assert!(a.len()>4410&&a[a.len()-4410..].iter().all(|v|*v==0),"TRS panic did not reach silence");
}
// Both vectors consume the full 384-byte input and exactly 192 segments,
// independently exercised through the actual native planners before dispatch.
fn maximum_phrase(m:&mut Machine,seq:&mut u16,session:u32,mode:u8)->Vec<i16>{
    let mut text=if mode==0 {"x ".repeat(96)}else{"AY ".repeat(96)};
    text.push_str(&" ".repeat(384-text.len()));
    assert_eq!(text.len(),384);
    text_stage(m,seq,session,mode,&text);
    let begin=m.soc.periph.audio.len();
    let start_ms=m.soc.periph.ms();
    let halves=m.soc.periph.audio_halves;
    let clock=m.soc.periph.audio_frames_so_far();
    *seq+=1;let state=request(m,11,session,*seq,&[mode,0,3],4);
    assert_eq!(state[26]&1,1,"maximum phrase commit not audio-applied");
    println!("max_phrase_commit mode={} bytes=384 elapsed_ms={} audio_samples={} dma_halves={} dac_clock_frames={}",
        mode,m.soc.periph.ms()-start_ms,m.soc.periph.audio.len()-begin,
        m.soc.periph.audio_halves-halves,m.soc.periph.audio_frames_so_far()-clock);
    let until=m.soc.periph.ms()+450;run_to(m,until);
    let capture=m.soc.periph.audio[begin..].to_vec();
    assert!(audible(&capture)>512,"maximum phrase produced no target speech");
    capture
}
// Public pinned USB cable model: require a genuine frame-driven detach and
// bus reset/re-enumeration BEFORE the existing 1500 ms CY1 lease can expire.
// This does not inject an arbitrary bus reset inside the speech planner.
fn cable_reconnect(m:&mut Machine,old_session:u32,seq:&mut u16,instrument_id:u8){
    let lease_start=m.soc.periph.ms();
    text_stage(m,seq,old_session,0,"STALE");
    let event_start=m.soc.usb.events.len();
    m.soc.usb.cable=false;
    let until=m.soc.periph.ms()+3;run_to(m,until);
    assert!(m.soc.usb.product().is_none(),"USB host did not detach");
    assert!(m.soc.usb.events[event_start..].iter().any(|e|matches!(e,fm1_soc::usb::UsbEvent::Detached)),
            "missing actual modeled USB detach event");
    m.soc.usb_plug();
    let deadline=lease_start+900;
    while m.soc.usb.product().is_none()&&m.soc.periph.ms()<deadline{
        m.run(8192).expect("target during USB re-enumeration");
    }
    assert!(m.soc.usb.product().is_some()&&m.soc.periph.ms()<deadline,
            "USB did not re-enumerate in the directed pre-lease window");
    assert!(m.soc.usb.events[event_start..].iter().any(|e|matches!(e,fm1_soc::usb::UsbEvent::Configured{..})),
            "missing actual modeled USB configuration event");
    *seq+=1;
    let stale=request(m,11,old_session,*seq,&[0,5,0],9);
    assert_eq!(stale[14],3,"old transport session survived USB re-enumeration");
    assert!(m.soc.periph.ms()-lease_start<1500,"lease expiry could mask a transport retirement defect");
    println!("prelease_usb_reconnect elapsed_ms={}",m.soc.periph.ms()-lease_start);
    let new_session=old_session+1;
    let id=request(m,1,new_session,0,&[instrument_id],2);
    assert_eq!(id[14],instrument_id);
    let stale=request(m,11,new_session,1,&[0,5,0],9);
    assert_eq!(stale[14],4,"fresh transport inherited old staged speech");
    let until=m.soc.periph.ms()+150;run_to(m,until);
    let a=&m.soc.periph.audio;
    assert!(a.len()>4410&&a[a.len()-4410..].iter().all(|v|*v==0),"retired speech reached target audio");
    let mut fresh_seq=1;
    let capture=capture_after(m,450,|m|{
        let applied=text_submit(m,&mut fresh_seq,new_session,0,"The word becomes music.");
        assert_eq!(applied[26]&1,1,"fresh session failed to apply speech");
    });
    assert!(audible(&capture)>256,"fresh session did not restore target speech");
    panic_silence(m,&mut fresh_seq,new_session);
}

fn capture_after<F:FnOnce(&mut Machine)>(m:&mut Machine,ms:u64,action:F)->Vec<i16>{
    let begin=m.soc.periph.audio.len();action(m);let until=m.soc.periph.ms()+ms;run_to(m,until);
    m.soc.periph.audio[begin..].to_vec()
}

fn run(instrument:&str,image:&[u8],strict:bool,out:&Path,symbols:&Path)->(Vec<i16>,Vec<i16>,Vec<i16>){
    let gloss=instrument=="glossolalia";assert!(gloss||instrument=="voxform");
    let instrument_id=if gloss{5}else{4};
    let start=Instant::now();
    let opts=Options{strict,jit:!strict,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image.to_vec(),0x02000120,&opts);
    for (lo,hi) in STACKS {for addr in (lo..hi).step_by(4){m.soc.write32(addr,STACK_CANARY);}}

    // Force more simultaneous input edges than the four-event target FIFO can admit.
    pressure(&mut m);
    panel_press(&mut m,"HOME");
    let until=m.soc.periph.ms()+150;run_to(&mut m,until);
    let a=&m.soc.periph.audio;assert!(a[a.len()-4410..].iter().all(|v|*v==0),"standalone panic tail");
    let standalone=capture_after(&mut m,450,|m|panel_press(m,"PLAY"));
    assert!(audible(&standalone)>256,"standalone PLAY produced no target speech");
    panel_press(&mut m,"HOME");let until=m.soc.periph.ms()+150;run_to(&mut m,until);

    let repeated=if !gloss {
        panel_press(&mut m,"GLO");
        let capture=capture_after(&mut m,2600,|m|panel_press(m,"PLAY"));
        let tail_at=capture.len().saturating_sub(17640);
        assert!(audible(&capture[tail_at..])>256,"VOXFORM repeat did not remain active beyond one phrase pass");
        panel_press(&mut m,"GLO");
        panel_press(&mut m,"HOME");let until=m.soc.periph.ms()+150;run_to(&mut m,until);
        Some(capture)
    } else {None};

    // Actual emulated UART1/TRS route, without a USB connection.
    let trs_unplugged=trs_preset(&mut m,1);
    trs_panic(&mut m);
    let _=trs_preset(&mut m,0);
    trs_panic(&mut m);

    m.soc.usb_plug();m.soc.usb.audio_record(44100);
    let until=m.soc.periph.ms()+1200;run_to(&mut m,until);
    assert!(m.soc.usb.product().is_some(),"actual USB enumeration failed");

    // Fill the FIFO, then queue Panic and restart before target execution resumes.
    // Panic must make the pre-panic slots reusable immediately; the later Note-On
    // must survive even though the audio callback has not yet advanced event_read.
    let begin=m.soc.periph.audio.len();
    let pressure_names=["N1","N2","N3","N4","N5","N6","N7","N8","N9","N10","N11","N12"];
    for name in pressure_names {let id=key_id(name).expect("note key");m.soc.periph.apply(&Action::Key{id,down:true});}
    m.soc.usb.midi_send(&[0xb0,120,0]);
    m.soc.usb.midi_send(&[0x90,60,100]);
    let until=m.soc.periph.ms()+35;run_to(&mut m,until);
    for name in pressure_names {let id=key_id(name).expect("note key");m.soc.periph.apply(&Action::Key{id,down:false});}
    let until=m.soc.periph.ms()+415;run_to(&mut m,until);
    let immediate_restart=m.soc.periph.audio[begin..].to_vec();
    assert!(audible(&immediate_restart)>256,"full-queue same-boundary MIDI panic/restart was lost");
    panel_press(&mut m,"HOME");let until=m.soc.periph.ms()+150;run_to(&mut m,until);

    let wrong=request(&mut m,1,SESSION,0,&[if gloss{4}else{5}],9);assert_eq!(wrong[14],4);
    let identity=request(&mut m,1,SESSION,0,&[instrument_id],2);
    assert_eq!(&identity[14..20],&[instrument_id,1,0,31,1,2]);
    let mut seq=1u16;
    seq+=1;let malformed=request(&mut m,10,SESSION,seq,&[0,0,0,2,b'A',b'\n'],9);assert_eq!(malformed[14],1);
    seq+=1;let initial=request(&mut m,3,SESSION,seq,&[],4);
    assert!(initial[29]>0,"simultaneous standalone edges did not exercise FIFO overflow telemetry");
    panic_restart(&mut m,&mut seq,SESSION,"The word becomes music.");
    panic_silence(&mut m,&mut seq,SESSION);

    let mut evolution:Option<Vec<i16>>=None;
    let (first,second,third)=if gloss{
        // The physical GLO button must reach all four semantic inventory values.
        for expected in [42u8,85u8,127u8,0u8] {
            panel_press(&mut m,"GLO");
            seq+=1;let state=request(&mut m,3,SESSION,seq,&[],4);assert_eq!(state[23],expected);
        }
        panic_silence(&mut m,&mut seq,SESSION);
        // Actual on-target grammar generation with the requested seed/inventory/scale controls.
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[6,37],4);assert_eq!(s[22],37);
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[7,127],4);assert_eq!(s[23],127);
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[5,127],4);assert_eq!(s[21],127);
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[1,127],4);assert_eq!(s[17],127);
        let generated=capture_after(&mut m,550,|m|{
            seq+=1;let state=request(m,6,SESSION,seq,&[0],4);assert_eq!(state[24],0);assert_eq!(state[26],1);
        });
        assert!(audible(&generated)>512,"actual target grammar output silent");
        let evolved=capture_after(&mut m,450,|m|{
            seq+=1;let state=request(m,5,SESSION,seq,&[6,38],4);
            assert_eq!(state[22],38);assert_eq!(state[26],1);
        });
        assert!(audible(&evolved)>512,"live seed evolution produced no target speech");
        assert_ne!(audible_prefix(&generated),audible_prefix(&evolved),"seed evolution did not change generated target PCM");
        evolution=Some(evolved);
        panic_silence(&mut m,&mut seq,SESSION);
        let text=capture_after(&mut m,550,|m|{
            let state=text_submit(m,&mut seq,SESSION,0,"The machine has found its voice.");
            assert_eq!(state[24],1);assert_eq!(state[26],1);
        });
        assert!(audible(&text)>512,"actual target text-derived mode silent");
        panic_silence(&mut m,&mut seq,SESSION);
        let phonetic=capture_after(&mut m,550,|m|{
            let state=text_submit(m,&mut seq,SESSION,1,"EY1 AY1 OW1 OY1 AW1 PAU EY2 AY2 OW2 OY2 AW2");
            assert_eq!(state[24],2);assert_eq!(state[26],1);
        });
        assert!(audible(&phonetic)>512,"actual target phonetic mode silent");
        assert_ne!(audible_prefix(&generated),audible_prefix(&text),"grammar and text modes collapsed to identical PCM");
        assert_ne!(audible_prefix(&text),audible_prefix(&phonetic),"text and phonetic modes collapsed to identical PCM");
        (generated,text,phonetic)
    }else{
        // Same target text at two vowel-space settings must audibly differ.
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[0,0],4);assert_eq!(s[16],0);
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[2,64],4);assert_eq!(s[18],64);
        let low=capture_after(&mut m,550,|m|{
            let state=text_submit(m,&mut seq,SESSION,0,"The machine has found its voice.");
            assert_eq!(state[26],1);
        });
        assert!(audible(&low)>512,"actual target VOXFORM text silent");
        panic_silence(&mut m,&mut seq,SESSION);
        seq+=1;let s=request(&mut m,5,SESSION,seq,&[0,127],4);assert_eq!(s[16],127);
        let high=capture_after(&mut m,550,|m|{
            let state=text_submit(m,&mut seq,SESSION,0,"The machine has found its voice.");
            assert_eq!(state[26],1);
        });
        assert!(audible(&high)>512,"actual target VOXFORM morphed text silent");
        assert_ne!(audible_prefix(&low),audible_prefix(&high),"vowel-space control did not alter actual target PCM");
        panic_silence(&mut m,&mut seq,SESSION);
        let phonetic=capture_after(&mut m,500,|m|{
            let state=text_submit(m,&mut seq,SESSION,1,"EY1 AY1 OW1 OY1 AW1 PAU EY2 AY2 OW2 OY2 AW2");
            assert_eq!(state[26],1);
        });
        assert!(audible(&phonetic)>512,"actual target explicit phonetic plan silent");
        (low,high,phonetic)
    };

    panic_silence(&mut m,&mut seq,SESSION);
    seq+=1;
    let stale=b"STALE";
    let stale_chunk=[0,0,0,5,stale[0],stale[1],stale[2],stale[3],stale[4]];
    request(&mut m,10,SESSION,seq,&stale_chunk,4);
    let lease_start=m.soc.periph.ms();let until=lease_start+1650;run_to(&mut m,until);
    seq+=1;let expired=request(&mut m,3,SESSION,seq,&[],9);assert_eq!(expired[14],3);
    let recovered=capture_after(&mut m,450,|m|panel_press(m,"PLAY"));
    assert!(audible(&recovered)>256,"standalone control did not recover after companion lease loss");
    let identity=request(&mut m,1,43,0,&[instrument_id],2);assert_eq!(identity[14],instrument_id);
    let stale_commit=request(&mut m,11,43,1,&[0,5,0],9);assert_eq!(stale_commit[14],4,"new session committed stale staged speech");
    let state=request(&mut m,3,43,2,&[],4);
    let mask=state[14] as u16|((state[15] as u16)<<7);
    assert_eq!(mask,if gloss{255}else{31});

    // Keep the original witness intact, then exercise the maintenance paths.
    // Session 43 is already authenticated and has consumed sequence 2.
    let mut extra_seq=2u16;
    panic_silence(&mut m,&mut extra_seq,43);
    let max_text=maximum_phrase(&mut m,&mut extra_seq,43,0);
    // Stage the second maximum plan while the preceding long phrase is active.
    let max_phonetic=maximum_phrase(&mut m,&mut extra_seq,43,1);
    panic_silence(&mut m,&mut extra_seq,43);
    let trs_connected=trs_preset(&mut m,1);
    extra_seq+=1;let local_state=request(&mut m,3,43,extra_seq,&[],4);
    assert_eq!(local_state[24],1,"connected TRS preset not audio-applied");
    if gloss {
        let _=trs_preset(&mut m,0);
        extra_seq+=1;let grammar=request(&mut m,3,43,extra_seq,&[],4);
        assert_eq!(grammar[24],0);
        let dropped=m.soc.periph.midi_dropped();
        let seed_pcm=capture_after(&mut m,300,|m|trs_send(m,&[0xb0,22,39]));
        assert!(audible(&seed_pcm)>256);
        assert_eq!(m.soc.periph.midi_dropped(),dropped);
        extra_seq+=1;let seed=request(&mut m,3,43,extra_seq,&[],4);
        assert_eq!(seed[22],39,"TRS seed not audio-applied");
        fs::create_dir_all(out).unwrap();
        wav(&out.join("glossolalia-trs-seed.wav"),&seed_pcm);
    }
    trs_panic(&mut m);
    cable_reconnect(&mut m,43,&mut extra_seq,instrument_id);

    fs::create_dir_all(out).unwrap();
    wav(&out.join(format!("{instrument}-trs-unplugged.wav")),&trs_unplugged);
    wav(&out.join(format!("{instrument}-trs-connected.wav")),&trs_connected);
    wav(&out.join(format!("{instrument}-maximum-text.wav")),&max_text);
    wav(&out.join(format!("{instrument}-maximum-phonetic.wav")),&max_phonetic);
    wav(&out.join(format!("{instrument}-standalone.wav")),&standalone);
    if let Some(ref looped)=repeated {wav(&out.join("voxform-repeat-loop.wav"),looped);}
    if let Some(ref evolved)=evolution {wav(&out.join("glossolalia-live-evolution.wav"),evolved);}
    wav(&out.join(format!("{instrument}-midi-panic-restart.wav")),&immediate_restart);
    wav(&out.join(format!("{instrument}-mode-a.wav")),&first);
    wav(&out.join(format!("{instrument}-mode-b.wav")),&second);
    wav(&out.join(format!("{instrument}-mode-c.wav")),&third);
    wav(&out.join(format!("{instrument}-post-lease-standalone.wav")),&recovered);
    fm1_soc::write_bmp(out.join(format!("{instrument}-lcd.bmp")).to_str().unwrap(),&m.soc.lcd.fb,m.soc.lcd.inverted).unwrap();

    let mut metrics=String::new();
    for line in fs::read_to_string(symbols).unwrap().lines(){
        let mut fields=line.split_whitespace();let name=fields.next().unwrap();let addr=u32::from_str_radix(fields.next().unwrap(),16).unwrap();
        let value=m.soc.read32(addr);metrics.push_str(&format!("{name}={value}\n"));
        match name{
            "target_audio_blocks"=>assert!(value>100),
            "target_audio_max_ticks"=>assert!((value as u64)<256u64*24_000_000/44_100,"modeled audio callback deadline"),
            "event_overflow"=>assert!(value>0,"bounded event pressure was not observed"),
            _=>{}
        }
    }
    let main_stack=stack_used(&mut m,STACKS[0].0,STACKS[0].1);
    let supervisor_stack=stack_used(&mut m,STACKS[1].0,STACKS[1].1);
    assert!(main_stack+1024<STACKS[0].1-STACKS[0].0&&supervisor_stack+1024<STACKS[1].1-STACKS[1].0,"emulated stack reserve");
    metrics.push_str(&format!("emulated_main_stack_used={main_stack}\nemulated_supervisor_stack_used={supervisor_stack}\n"));
    fs::write(out.join("target-metrics.txt"),&metrics).unwrap();
    let report=format!(
        "{{\"status\":\"PASS\",\"instrument\":\"{}\",\"mode\":\"{}\",\"source\":\"actual pi32v2 target in pinned fm1-soc USB model\",\"elapsed_host_seconds\":{},\"emulated_ms\":{},\"i2s_samples\":{},\"usb_audio_samples\":{},\"checks\":[\"standalone queue pressure\",\"standalone panic/restart\",\"same-boundary MIDI panic/restart\",\"CY1 identity\",\"bounded text chunks\",\"actual applied-state readback\",\"three speech modes or vowel-space contrast\",\"target PCM\",\"panic silence\",\"lease loss\",\"standalone recovery\",\"new-session reconnect\",\"staging retired on lease loss\",\"callback deadline\",\"stack reserve\",\"TRS standalone and connected preset\",\"maximum 384-byte text and phonetic commit\",\"GLOSSOLALIA TRS seed (where applicable)\",\"pre-lease modeled USB cable re-enumeration and fresh speech\"]}}\n",
        instrument,if strict{"strict"}else{"instruction"},start.elapsed().as_secs_f64(),m.soc.periph.ms(),
        m.soc.periph.audio.len(),m.soc.usb.audio.len());
    fs::write(out.join("qualification.json"),&report).unwrap();
    println!("{metrics}{report}");
    (first,second,third)
}

fn main(){
    let args:Vec<String>=std::env::args().collect();
    assert_eq!(args.len(),6,"tts_usb_harness INSTRUMENT XIP OUT-DIR SYMBOLS strict|instruction");
    let instrument=&args[1];let image=fs::read(&args[2]).expect("pinned raw-XIP image");
    let strict=args[5]=="strict";assert!(strict||args[5]=="instruction");
    let out=Path::new(&args[3]);let _=run(instrument,&image,strict,out,Path::new(&args[4]));
}
