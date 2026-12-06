// SPDX-License-Identifier: MIT
// Opt-in population candidate: actual pi32v2 USB, no host speech DSP.
use fm1_soc::machine::{Machine, Options};
use fm1_soc::periph::{Action,key_id};
use std::fs;
use std::path::Path;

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
fn panel_press(m:&mut Machine,name:&str){
    let id=key_id(name).unwrap_or_else(||panic!("pinned panel mapping missing {name}"));
    m.soc.periph.apply(&Action::Key{id,down:true});let until=m.soc.periph.ms()+80;run_to(m,until);
    m.soc.periph.apply(&Action::Key{id,down:false});let until=m.soc.periph.ms()+80;run_to(m,until);
}

// Read the actual emulated LCD, not a re-rendering of the panel formatter.
// Capture only at existing execution checkpoints; do not step the machine here.
// Pixel diversity/delta are visibility guards, not recognition of exact glyphs.
fn lcd_capture(m:&Machine,out:&Path,name:&str,herald:bool)->Vec<u16>{
    let lcd=&m.soc.lcd;
    assert!(lcd.display_on,"LCD not enabled at {name}");
    assert_eq!(lcd.fb.len(),240*240);
    let row=|y:usize| &lcd.fb[y*240..(y+20)*240];
    let status=row(140);
    let metrics=row(185);
    assert!(status.iter().any(|p|*p!=status[0]),"blank status row at {name}");
    assert!(metrics.iter().any(|p|*p!=metrics[0]),"blank metrics row at {name}");
    if herald {
        // A centered knob legend must retain blank margins on both sides.
        // The original legend was clipped at the physical display edges.
        let legend=row(165);
        let bg=legend[0];
        assert!(legend.iter().any(|p|*p!=bg),"blank Herald legend at {name}");
        assert!(legend.chunks_exact(240).all(|line|
            line[..8].iter().chain(line[232..].iter()).all(|p|*p==bg)),
            "Herald legend touches reserved LCD margins at {name}");
        println!("LCD_HERALD_LEGEND_MARGIN_PASS checkpoint={name}");
    }
    let path=out.join(format!("lcd-{name}.bmp"));
    fm1_soc::write_bmp(path.to_str().expect("UTF-8 output path"),&lcd.fb,lcd.inverted)
        .expect("write actual target LCD");
    println!("LCD_CAPTURE checkpoint={name} ms={} revision={} frames={}",
             m.soc.periph.ms(),lcd.revision,lcd.frames);
    status.to_vec()
}

fn chimera_bank_rows(m:&Machine,split:bool){
    let fb=&m.soc.lcd.fb;
    for (y,visible) in [(45usize,true),(65usize,split)]{
        let row=&fb[y*240..(y+18)*240];
        let bg=row[0];
        assert_eq!(row.iter().any(|p|*p!=bg),visible,"Chimeravox bank row y={y}");
        assert!(row.chunks_exact(240).all(|line|
            line[..8].iter().chain(line[232..].iter()).all(|p|*p==bg)),
            "Chimeravox bank text touches reserved margins y={y}");
    }
}

fn expect_payload(reply:Vec<u8>,payload:&[u8]){
    assert_eq!(&reply[14..reply.len()-1],payload);
}
// Changed-scope actual cable lifetime: independent machine, no RAM injection.
fn speech_cable_cycle(m:&mut Machine)->u64{
    let start=m.soc.periph.ms();
    m.soc.usb.cable=false;run_to(m,start+10);
    assert!(m.soc.usb.product().is_none(),"virtual cable detach not observed");
    m.soc.usb_plug();
    for _ in 0..80 {
        if m.soc.usb.product().is_some(){break;}
        let until=m.soc.periph.ms()+10;run_to(m,until);
    }
    assert!(m.soc.usb.product().is_some(),"virtual USB re-enumeration failed");
    start
}
fn speech_cable_play(m:&mut Machine,herald:bool,session:u32,source:u8)->u16{
    if herald {
        // Fresh source, SIGNAL revision 1, normal speech, note/pitch 57.
        expect_payload(request(m,12,session,1,&[1,source,0,2,3,1,0,0,0,0,0,0,57,100,0,57],13),&[1]);
        1
    }else{
        let phrase=b"AA1 IY2 UW1 OW2 AA1 IY2 UW1 OW2";
        let mut chunk=vec![1,0,0,phrase.len() as u8];chunk.extend_from_slice(phrase);
        expect_payload(request(m,10,session,1,&chunk,13),&[3]);
        expect_payload(request(m,11,session,2,&[1,phrase.len() as u8,0],13),&[1]);
        2
    }
}
fn speech_cable_lifecycle(image:Vec<u8>,opts:&Options,herald:bool,out:&Path){
    let mut m=Machine::from_image(image,0x02000120,opts);
    let id=if herald{7}else{6};
    run_to(&mut m,1100);
    m.soc.usb_plug();m.soc.usb.audio_record(44100);
    let until=m.soc.periph.ms()+1200;run_to(&mut m,until);
    assert!(m.soc.usb.product().is_some(),"cable witness USB enumeration");
    let ident=[id,1,0,if herald{0}else{2},if herald{6}else{3},2];
    expect_payload(request(&mut m,1,51,0,&[id],2),&ident);
    let before=m.soc.periph.audio.len();
    let mut seq=speech_cable_play(&mut m,herald,51,2);
    if !herald{seq+=1;expect_payload(request(&mut m,10,51,seq,&[1,0,0,4,b'A',b'A',b'1',b' '],13),&[3]);}
    let until=m.soc.periph.ms()+80;run_to(&mut m,until);
    assert!(audible(&m.soc.periph.audio[before..])>256,"remote cable witness speech must start");
    let start=speech_cable_cycle(&mut m);
    expect_payload(request(&mut m,16,51,seq+1,&[0],9),&[3]);
    expect_payload(request(&mut m,1,51,0,&[id],9),&[3]);
    expect_payload(request(&mut m,1,52,0,&[id],2),&ident);
    assert!(m.soc.periph.ms()-start<1500,"cable witness must precede old lease expiry");
    let until=m.soc.periph.ms()+150;run_to(&mut m,until);
    let pcm=&m.soc.periph.audio;
    assert!(pcm.len()>4410&&pcm[pcm.len()-4410..].iter().all(|v|*v==0),"retired remote cable audio tail");
    if !herald{
        // Staged text from the retired generation must not carry over.
        expect_payload(request(&mut m,11,52,1,&[1,4,0],9),&[4]);
    }
    // Use a fresh session for the next real utterance, not a relaxed retry.
    let start=speech_cable_cycle(&mut m);
    expect_payload(request(&mut m,1,53,0,&[id],2),&ident);
    assert!(m.soc.periph.ms()-start<1500);
    let before=m.soc.periph.audio.len();
    let seq=speech_cable_play(&mut m,herald,53,3);
    let until=m.soc.periph.ms()+100;run_to(&mut m,until);
    assert!(audible(&m.soc.periph.audio[before..])>256,"fresh speech after cable cycle");
    expect_payload(request(&mut m,8,53,seq+1,&[],13),&[3]);
    let until=m.soc.periph.ms()+150;run_to(&mut m,until);
    let pcm=&m.soc.periph.audio;
    assert!(pcm[pcm.len()-4410..].iter().all(|v|*v==0),"fresh panic silence");
    let before=m.soc.periph.audio.len();
    panel_press(&mut m,"PLAY");
    assert!(audible(&m.soc.periph.audio[before..])>256,"local speech before retired session replay");
    let after_play=m.soc.periph.audio.len();
    expect_payload(request(&mut m,8,51,seq+2,&[],9),&[3]);
    let until=m.soc.periph.ms()+80;run_to(&mut m,until);
    assert!(audible(&m.soc.periph.audio[after_play..])>256,"retired session panic must not cut local speech");
    panel_press(&mut m,"HOME");let until=m.soc.periph.ms()+150;run_to(&mut m,until);
    let pcm=&m.soc.periph.audio;assert!(pcm[pcm.len()-4410..].iter().all(|v|*v==0),"local HOME silence");
    wav(&out.join("cable-lifecycle-target.wav"),pcm);
    println!("SPEECH_CABLE_LIFETIME_PASS: pre-expiry retirement, stale ID refusal, fresh speech, local PLAY/HOME");
}

fn main(){
    let args:Vec<String>=std::env::args().collect();
    assert!(args.len()==4||(args.len()==6&&args[4]=="--resources"),"population USB INSTRUMENT XIP OUT [--resources SYMBOLS]");
    let herald=args[1]=="semantic_herald";assert!(herald||args[1]=="chimeravox");
    // Fail before long emulator execution if the pinned panel aliases drift.
    for (name, matrix_id) in [("PLAY",12),("HOME",8),("SCL",3)] {
        assert_eq!(key_id(name),Some(matrix_id),"pinned panel mapping {name}");
    }
    let out=Path::new(&args[3]);fs::create_dir_all(out).unwrap();
    let id=if herald{7}else{6};
    let image=fs::read(&args[2]).expect("candidate raw XIP");
    if args.len()==6 {speech_resources(image,herald,out,&fs::read_to_string(&args[5]).expect("ELF symbols"));return;}
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image,0x02000120,&opts);
    run_to(&mut m,1100);
    let start=m.soc.periph.audio.len();
    panel_press(&mut m,"PLAY");let until=m.soc.periph.ms()+300;run_to(&mut m,until);
    assert!(audible(&m.soc.periph.audio[start..])>256,"candidate standalone PLAY");
    lcd_capture(&m,out,"standalone-play",herald);
    panel_press(&mut m,"HOME");let until=m.soc.periph.ms()+150;run_to(&mut m,until);
    m.soc.usb_plug();m.soc.usb.audio_record(44100);
    let until=m.soc.periph.ms()+1200;run_to(&mut m,until);
    assert!(m.soc.usb.product().is_some(),"USB enumeration");
    let ident=request(&mut m,1,SESSION,0,&[id],2);
    expect_payload(ident,&[id,1,0,if herald{0}else{2},if herald{6}else{3},2]);
    let mut seq=0u16;
    let before=m.soc.periph.audio.len();
    if herald{
        seq+=1;
        // Source 3, conflict, revision 0xffff; native pitch 84, rate 200, note 36.
        expect_payload(request(&mut m,12,SESSION,seq,&[1,3,2,3,3,127,127,3,0,0,0,4,84,72,1,36],13),&[1]);
        seq+=1;
        expect_payload(request(&mut m,14,SESSION,seq,&[3],15),&[1,3,2,3,3,127,127,3,0,0,0,1]);
    }else{
        seq+=1;expect_payload(request(&mut m,5,SESSION,seq,&[6,127],13),&[3]);
        let phrase=b"AA1 IY2 UW1 OW2 AA1 IY2 UW1";
        let mut chunk=vec![1,0,0,phrase.len() as u8];chunk.extend_from_slice(phrase);
        seq+=1;expect_payload(request(&mut m,10,SESSION,seq,&chunk,13),&[3]);
        seq+=1;expect_payload(request(&mut m,11,SESSION,seq,&[1,phrase.len() as u8,0],13),&[1]);
    }
    let until=m.soc.periph.ms()+160;run_to(&mut m,until);
    let voice=m.soc.periph.audio[before..].to_vec();
    assert!(audible(&voice)>256,"typed admission produced no target PCM");
    seq+=1;
    let current=request(&mut m,16,SESSION,seq,&[0],17);
    assert_eq!(current[13],29);assert_eq!(current[14+13],84);
    assert_eq!(current[14+28],2);assert_eq!(current[14+15],if herald{36}else{84});
    let remote_status=lcd_capture(&m,out,"remote-applied",herald);
    seq+=1;let history=request(&mut m,16,SESSION,seq,&[1],17);
    assert_eq!(history[13],24);assert_eq!(history[15],1);assert_eq!(history[14+23],2);
    if herald{assert_eq!(&history[16..27],&[1,3,2,3,3,127,127,3,0,0,0]);}
    else{assert!(history[16..27].iter().all(|v|*v==0));}
    expect_payload(request(&mut m,8,SESSION,seq,&[],9),&[6]);
    seq+=1;expect_payload(request(&mut m,8,SESSION,seq,&[],13),&[3]);
    let retired_panic_sequence=seq;
    let until=m.soc.periph.ms()+150;run_to(&mut m,until);
    let audio=&m.soc.periph.audio;assert!(audio.len()>4410&&audio[audio.len()-4410..].iter().all(|v|*v==0),"explicit panic silence");
    let panic_status=lcd_capture(&m,out,"panic",herald);
    assert_ne!(remote_status,panic_status,"remote and panic status pixels identical");
    println!("LCD_STATUS_DELTA_PASS instrument={}",args[1]);
    if !herald{
        seq+=1;expect_payload(request(&mut m,10,SESSION,seq,&[0,0,0,1,b'A'],13),&[3]);
    }
    // Idle lease retirement must not poison standalone controls.
    let until=m.soc.periph.ms()+1650;run_to(&mut m,until);
    seq+=1;expect_payload(request(&mut m,8,SESSION,seq,&[],9),&[3]);
    let start=m.soc.periph.audio.len();
    // Herald's duplicate SIGNAL intentionally suppresses. Select a different
    // source before triggering a new standalone event after lease retirement.
    // Dinghy BTN_SEL is matrix button 3, named SCL in the pinned emulator.
    if herald{
        // The old source still has an active canonical SIGNAL. PLAY is
        // suppressed after panic; this is not an audio start.
        let blank=m.soc.lcd.fb[222*240..238*240].to_vec();
        assert!(blank.iter().all(|p|*p==blank[0]),"PLAY row not cleared by HOME");
        let suppressed_start=m.soc.periph.audio.len();
        panel_press(&mut m,"PLAY");let until=m.soc.periph.ms()+150;run_to(&mut m,until);
        assert!(m.soc.periph.audio.len()>suppressed_start);
        assert_eq!(audible(&m.soc.periph.audio[suppressed_start..]),0,"suppressed PLAY must stay muted");
        let suppressed_status=lcd_capture(&m,out,"local-suppressed",herald);
        assert_eq!(panic_status,suppressed_status,"suppressed PLAY changed audio status");
        let feedback=m.soc.lcd.fb[222*240..238*240].to_vec();
        assert_ne!(blank,feedback,"suppressed PLAY feedback not visible");
        assert!(feedback.iter().any(|p|*p!=feedback[0]),"blank PLAY feedback");
        panel_press(&mut m,"SCL");
        panel_press(&mut m,"PLAY");let until=m.soc.periph.ms()+250;run_to(&mut m,until);
        lcd_capture(&m,out,"local-queued",herald);
        assert_ne!(feedback.as_slice(),&m.soc.lcd.fb[222*240..238*240],"queued PLAY feedback unchanged");
        println!("HERALD_PLAY_FEEDBACK_LCD_PASS");
    }else{
        panel_press(&mut m,"PLAY");let until=m.soc.periph.ms()+250;run_to(&mut m,until);
    }
    assert!(audible(&m.soc.periph.audio[start..])>256,"standalone after lease expiry");
    // Actual replay of the original wire discovery and accepted panic.
    // After expiry it must not reacquire the retired native generation.
    expect_payload(request(&mut m,1,SESSION,0,&[id],9),&[3]);
    expect_payload(request(&mut m,8,SESSION,retired_panic_sequence,&[],9),&[3]);
    let new=43;
    expect_payload(request(&mut m,1,new,0,&[id],2),&[id,1,0,if herald{0}else{2},if herald{6}else{3},2]);
    if !herald{expect_payload(request(&mut m,11,new,1,&[0,1,0],9),&[4]);}
    let until=m.soc.periph.ms()+1650;run_to(&mut m,until);
    expect_payload(request(&mut m,16,new,2,&[0],9),&[3]);
    // Retaining just the most recent retired ID would re-admit SESSION here.
    expect_payload(request(&mut m,1,SESSION,0,&[id],9),&[3]);
    expect_payload(request(&mut m,1,new,0,&[id],9),&[3]);
    expect_payload(request(&mut m,1,44,0,&[id],2),&[id,1,0,if herald{0}else{2},if herald{6}else{3},2]);
    // Same-live-ID discovery retry remains supported.
    expect_payload(request(&mut m,1,44,0,&[id],2),&[id,1,0,if herald{0}else{2},if herald{6}else{3},2]);
    println!("RETIRED_DISCOVERY_REPLAY_REFUSED instrument={}",args[1]);
    if !herald{
        // The previous actual bank 1 LCD touched both edges. Cycle the
        // real panel through every bank; test the extra row and its clearing.
        chimera_bank_rows(&m,false);
        for selected in [1u8,2,3,0] {
            panel_press(&mut m,"SCL");
            chimera_bank_rows(&m,selected==1);
            lcd_capture(&m,out,&format!("bank-{selected}"),false);
            if selected==1{
                let start=m.soc.periph.audio.len();
                panel_press(&mut m,"PLAY");
                let until=m.soc.periph.ms()+250;run_to(&mut m,until);
                assert!(audible(&m.soc.periph.audio[start..])>256,"split bank must play");
                panel_press(&mut m,"HOME");
                let until=m.soc.periph.ms()+150;run_to(&mut m,until);
                let pcm=&m.soc.periph.audio;
                assert!(pcm[pcm.len()-4410..].iter().all(|v|*v==0),"bank panic");
            }
        }
        println!("LCD_CHIMERA_BANK_MARGIN_PASS");
    }
    speech_cable_lifecycle(fs::read(&args[2]).expect("cable witness XIP"),&opts,herald,out);
    wav(&out.join("typed-target.wav"),&voice);
    fs::write(out.join("result.txt"),"CANDIDATE_TYPED_USB_PASS: actual emulated target, no physical or independent claim\n").unwrap();
    println!("CANDIDATE_TYPED_USB_PASS instrument={} samples={}",args[1],voice.len());
}

// Resource-only witness: no target firmware instrumentation or writes to RAM.
// A strict-clock interpreter samples each Machine::run(1) boundary; pairs and
// peripheral event edges can share a step, so IRQ/ack bounds include that step.
// This is virtual timing evidence, never physical timing or a WCET proof.
fn resource_symbol(symbols:&str,name:&str)->u32 {
    let matches:Vec<u32>=symbols.lines().filter_map(|l|{
        let mut w=l.split_whitespace();
        let a=w.next()?; let _t=w.next()?;
        if w.next()?==name {Some(u32::from_str_radix(a,16).expect("symbol address"))}else{None}
    }).collect();
    assert_eq!(matches.len(),1,"unique ELF symbol {name}");
    matches[0]
}
fn resource_word(m:&Machine,address:u32)->u32 {
    assert!(address>=fm1_soc::RAM_BASE && address+4<=fm1_soc::RAM_BASE+m.soc.ram.len() as u32);
    m.soc.ram.read32(address-fm1_soc::RAM_BASE)
}
fn resource_guard(m:&Machine,address:u32)->Vec<u32>{
    (0..64).map(|i|resource_word(m,address+4*i)).collect()
}
fn resource_global_off(m:&Machine)->bool {
    !m.cpu.ie || m.cpu.sreg_store[0]&0x100==0
}
fn resource_pending(m:&mut Machine)->bool {
    m.soc.periph.read(0x12e08).expect("pinned ALNK pending register")&0x80!=0
}
struct ResourceProbe {
    user_lo:u32,user_top:u32,sup_lo:u32,sup_top:u32,
    user_min:u32,sup_min:u32, user_seen:u64,sup_seen:u64,
    max_step:u64,max_step_insns:u64,max_global_off:u64,max_foreground_off:u64,
    global_start:Option<u64>,foreground_start:Option<u64>,
    half_start:Option<u64>,max_half_ack:u64,missed_upper:u64,
    halves:u64,steps:u64,
}
fn close_interval(start:&mut Option<u64>,max:&mut u64,before:bool,after:bool,t0:u64,t1:u64){
    if before||after {
        let begin=*start.get_or_insert(t0);
        *max=(*max).max(t1-begin);
    }
    if !after {*start=None;}
}
impl ResourceProbe {
    fn new(m:&mut Machine,symbols:&str)->Self {
        let user_lo=resource_symbol(symbols,"_ustack_lo");
        let user_top=resource_symbol(symbols,"_ustack_top");
        let sup_lo=resource_symbol(symbols,"_sstack_lo");
        let sup_top=resource_symbol(symbols,"_sstack_top");
        assert_eq!(user_top-user_lo,24320);
        assert_eq!(sup_top-sup_lo,7936);
        assert_eq!(resource_symbol(symbols,"_guard0")+256,user_lo);
        assert_eq!(resource_symbol(symbols,"_guard1")+256,sup_lo);
        let mut p=Self{user_lo,user_top,sup_lo,sup_top,user_min:user_top,sup_min:sup_top,
            user_seen:0,sup_seen:0,max_step:0,max_step_insns:0,max_global_off:0,max_foreground_off:0,
            global_start:None,foreground_start:None,half_start:None,max_half_ack:0,missed_upper:0,
            halves:0,steps:0};
        // Begin at a clean foreground boundary; never truncate an already
        // pending half or an already masked interval in the measurement.
        for _ in 0..1000000 {
            if !resource_global_off(m)&&m.cpu.irq_levels.is_empty()&&!resource_pending(m) {
                p.stack(m);return p;
            }
            m.run(1).expect("resource observer synchronization");
        }
        panic!("no clean resource observation boundary")
    }
    fn stack(&mut self,m:&Machine){
        let sp=m.cpu.sp;
        if m.cpu.user {
            assert!((self.user_lo..=self.user_top).contains(&sp),"user stack out of bounds {sp:08x}");
            self.user_min=self.user_min.min(sp);self.user_seen+=1;
        } else {
            assert!((self.sup_lo..=self.sup_top).contains(&sp),"supervisor stack out of bounds {sp:08x}");
            self.sup_min=self.sup_min.min(sp);self.sup_seen+=1;
        }
    }
    fn step(&mut self,m:&mut Machine){
        let t0=m.soc.periph.cycles;let i0=m.cpu.insn_count;let h0=m.soc.periph.audio_halves;
        let g0=resource_global_off(m);let f0=g0&&m.cpu.irq_levels.is_empty();
        let pend0=resource_pending(m);
        m.run(1).expect("actual strict-clock resource execution");
        let t1=m.soc.periph.cycles;let h1=m.soc.periph.audio_halves;
        let g1=resource_global_off(m);let f1=g1&&m.cpu.irq_levels.is_empty();
        let pend1=resource_pending(m);
        assert!(t1>=t0&&h1>=h0&&h1-h0<=1,"invalid resource observation interval");
        self.max_step=self.max_step.max(t1-t0);
        self.max_step_insns=self.max_step_insns.max(m.cpu.insn_count-i0);
        close_interval(&mut self.global_start,&mut self.max_global_off,g0,g1,t0,t1);
        close_interval(&mut self.foreground_start,&mut self.max_foreground_off,f0,f1,t0,t1);
        if h1!=h0{
            self.halves+=1;
            // If the old pending bit is still set at the last observation
            // before the new half, count it conservatively as a missed deadline.
            if pend0||self.half_start.is_some(){self.missed_upper+=1;}
            self.half_start=Some(t0);
        }
        if let Some(start)=self.half_start{
            self.max_half_ack=self.max_half_ack.max(t1-start);
            if !pend1{self.half_start=None;}
        }
        self.stack(m);self.steps+=1;
    }
    fn run_ms(&mut self,m:&mut Machine,ms:u64){
        let end=m.soc.periph.ms()+ms;
        while m.soc.periph.ms()<end {self.step(m);}
    }
    fn request(&mut self,m:&mut Machine,op:u8,session:u32,seq:u16,payload:&[u8],expected:u8)->Vec<u8>{
        assert!(m.soc.usb.midi_take().is_empty(),"unsolicited resource reply");
        m.soc.usb.midi_send(&frame(op,session,seq,payload));
        let end=m.soc.periph.ms()+500;
        while m.soc.periph.ms()<end{
            self.step(m);
            for reply in m.soc.usb.midi_take(){
                assert!(reply.len()>=15&&reply[0..4]==[0xf0,0x7d,b'C',b'Y']&&reply[reply.len()-1]==0xf7);
                assert_eq!(reply.len(),15+reply[13] as usize);
                assert_eq!(reply[6],expected,"resource reply op={op} seq={seq}: {reply:02x?}");
                assert_eq!((0..4).fold(0u32,|v,i|v|((reply[7+i] as u32)<<(7*i))),session);
                assert_eq!(reply[11] as u16|((reply[12] as u16)<<7),seq);
                return reply;
            }
        }
        panic!("resource USB deadline op={op} seq={seq}")
    }
}
fn speech_resources(image:Vec<u8>,herald:bool,out:&Path,symbols:&str){
    let opts=Options{strict:true,jit:false,skip_idle:false,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image,0x02000120,&opts);
    run_to(&mut m,1100);m.soc.usb_plug();m.soc.usb.audio_record(44100);
    let until=m.soc.periph.ms()+1200;run_to(&mut m,until);
    assert!(m.soc.usb.product().is_some(),"strict resource USB enumeration");
    assert_eq!(m.soc.periph.cycle_ticks,8);
    let mut p=ResourceProbe::new(&mut m,symbols);
    let g0=resource_symbol(symbols,"_guard0");let g1=resource_symbol(symbols,"_guard1");
    let guards=(resource_guard(&m,g0),resource_guard(&m,g1));
    let blocks=resource_symbol(symbols,"target_audio_blocks");
    let max_ticks=resource_symbol(symbols,"target_audio_max_ticks");
    let start_blocks=resource_word(&m,blocks);
    let start_halves=m.soc.periph.audio_halves;
    let start_pcm=m.soc.periph.audio.len();
    let start_resets=m.soc.resets;let start_skips=m.soc.periph.skipped;
    let id=if herald{7}else{6};let session=0x0abcde1u32;
    expect_payload(p.request(&mut m,1,session,0,&[id],2),&[id,1,0,if herald{0}else{2},if herald{6}else{3},2]);
    let mut seq=0u16;
    if herald{
        // Default policy is the only legal USB policy: longest expanded
        // source/kind/unknown descriptors, every style, with active audio.
        // A 16-byte HERALD event is the maximum accepted request payload.
        for style in 0..5u8 {
            seq+=1;
            let rev=seq;let event=[1,0,2,0,0,(rev&127)as u8,(rev>>7)as u8,0,0,0,0,style,84,50,0,84];
            expect_payload(p.request(&mut m,12,session,seq,&event,13),&[1]);
            p.run_ms(&mut m,8);
        }
    }else{
        // 384 legal bytes and 192 segments, through maximum 43-byte chunks.
        // Exercise ASCII and diphthong planning while previous speech runs.
        let ascii=b"B ".repeat(192);
        let mut phonemes=b"AY ".repeat(96);phonemes.resize(384,b' ');
        for (mode,phrase) in [(0u8,ascii),(1u8,phonemes)]{
            assert_eq!(phrase.len(),384);
            for (i,chunk) in phrase.chunks(43).enumerate(){
                let offset=i*43;
                let mut payload=vec![mode,(offset&127)as u8,(offset>>7)as u8,chunk.len()as u8];
                payload.extend_from_slice(chunk);seq+=1;
                expect_payload(p.request(&mut m,10,session,seq,&payload,13),&[3]);
            }
            seq+=1;expect_payload(p.request(&mut m,11,session,seq,&[mode,0,3],13),&[1]);
            p.run_ms(&mut m,20);
        }
    }
    p.run_ms(&mut m,40);
    assert!(audible(&m.soc.periph.audio[start_pcm..])>256,"resource workload must render real audio");
    seq+=1;expect_payload(p.request(&mut m,8,session,seq,&[],13),&[3]);
    p.run_ms(&mut m,20);
    for _ in 0..1000000 {
        if p.half_start.is_none()&&p.global_start.is_none()&&p.foreground_start.is_none()&&!resource_pending(&mut m){break;}
        p.step(&mut m);
    }
    assert!(p.half_start.is_none()&&p.global_start.is_none()&&p.foreground_start.is_none(),"incomplete final observation interval");
    let callback_blocks=resource_word(&m,blocks).wrapping_sub(start_blocks);
    let callback_ticks=resource_word(&m,max_ticks);
    let callback_budget=24_000_000u64*256/44_100;
    let period=m.soc.periph.hz*256/44_100;
    let user_margin=p.user_min-p.user_lo;let sup_margin=p.sup_min-p.sup_lo;
    let guard_ok=guards==(resource_guard(&m,g0),resource_guard(&m,g1));
    let receipt=format!("clock_hz={} step_ticks_max={} step_insns_max={} steps={} global_irq_off_upper_ticks={} foreground_irq_off_upper_ticks={} half_period_ticks={} half_ack_upper_ticks={} missed_half_upper={} observed_halves={} callback_blocks={} callback_timer4_max={} callback_timer4_budget={} user_stack_used_sampled={} user_margin_sampled={} supervisor_stack_used_sampled={} supervisor_margin_sampled={} user_samples={} supervisor_samples={} guards_unchanged={} resets_delta={} idle_skips_delta={}\n",
        m.soc.periph.hz,p.max_step,p.max_step_insns,p.steps,p.max_global_off,p.max_foreground_off,period,p.max_half_ack,p.missed_upper,p.halves,callback_blocks,callback_ticks,callback_budget,p.user_top-p.user_min,user_margin,p.sup_top-p.sup_min,sup_margin,p.user_seen,p.sup_seen,guard_ok,m.soc.resets-start_resets,m.soc.periph.skipped-start_skips);
    fs::write(out.join("resource-receipt.txt"),&receipt).expect("resource receipt");
    print!("{receipt}");
    assert_eq!(m.soc.resets,start_resets);assert_eq!(m.soc.periph.skipped,start_skips);
    assert!(p.steps>0&&p.max_step_insns<=2&&p.max_step<period/16,"observer resolution insufficient");
    assert!(p.halves>=5&&p.halves==m.soc.periph.audio_halves-start_halves);
    assert_eq!(p.halves,callback_blocks as u64,"DMA/callback population mismatch");
    assert_eq!(p.missed_upper,0,"conservative virtual missed-half deadline count");
    assert!(p.max_global_off<period&&p.max_half_ack<period&&callback_ticks>0&&(callback_ticks as u64)<callback_budget,"virtual callback/IRQ deadline");
    assert!(p.user_seen>0&&p.sup_seen>0&&user_margin>0&&sup_margin>0&&guard_ok,"sampled stack/guard margin");
    println!("SPEECH_RESOURCE_WITNESS_PASS: strict virtual deadline, sampled stack/guard, not physical WCET");
}
