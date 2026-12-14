// PLATFORM346: directed public USB/panel stimulus, exact uploaded XIPs.
// Appended to the exact selected tts_usb_harness.rs without its main.
// Read-only RAM observation of symbols from the authenticated original artifact.
// No target writes, no audio interrupt manipulation, no synthetic target replies.
fn symbol(text:&str,name:&str)->u32 {
    let found:Vec<u32>=text.lines().filter_map(|line|{
        let p:Vec<_>=line.split_whitespace().collect();
        if p.len()==3 && p[2]==name { Some(u32::from_str_radix(p[0],16).unwrap()) } else {None}
    }).collect();
    assert_eq!(found.len(),1,"missing/ambiguous symbol {name}");
    assert_eq!(found[0]&3,0,"unaligned symbol {name}");
    found[0]
}
struct Observe { read:u32,write:u32,overflow:u32,applied:u32,blocks:u32 }
impl Observe {
    fn new(s:&str)->Self { Self {
        read:symbol(s,"event_read"),write:symbol(s,"event_write"),
        overflow:symbol(s,"event_overflow"),applied:symbol(s,"applied_version"),
        blocks:symbol(s,"target_audio_blocks")
    }}
    fn occupancy(&self,m:&mut Machine)->u32 {
        let w=m.soc.read32(self.write);let r=m.soc.read32(self.read);w.wrapping_sub(r)
    }
}
fn observed_exchange(m:&mut Machine,o:&Observe,sequence:u16,op:u8,payload:&[u8])->(Vec<u8>,bool) {
    assert!(m.soc.usb.midi_take().is_empty());
    let prior_write=m.soc.read32(o.write);
    let start=m.soc.periph.ms();
    m.soc.usb.midi_send(&frame(op,SESSION,sequence,payload));
    let mut pending_audio=false;
    while m.soc.periph.ms()<start+500 {
        m.run(256).expect("actual target instruction run");
        let replies=m.soc.usb.midi_take();
        assert!(replies.len()<=1,"unexpected multiple replies");
        if let Some(v)=replies.into_iter().next(){
            assert!(v.len()>=15&&v[..6]==[0xf0,0x7d,b'C',b'Y',1,0]&&v[v.len()-1]==0xf7);
            assert_eq!(v.len(),15+v[13] as usize);
            assert_eq!((0..4).fold(0u32,|x,i|x|((v[7+i] as u32)<<(7*i))),SESSION);
            assert_eq!(v[11] as u16|((v[12] as u16)<<7),sequence);
            assert!(v[6]==4||v[6]==9);
            println!("reply seq={sequence} op={} code={} ms={} blocks={} occupancy={} applied={} pending_audio={} bytes={v:02x?}",v[6],v[14],m.soc.periph.ms(),m.soc.read32(o.blocks),o.occupancy(m),m.soc.read32(o.applied),pending_audio);
            return (v,pending_audio);
        }
        if m.soc.read32(o.write)!=prior_write && o.occupancy(m)>0 {pending_audio=true;}
    }
    panic!("no authenticated reply seq={sequence}");
}
fn set_notes(m:&mut Machine,down:bool) {
    for name in ["N1","N2","N3","N4","N5","N6","N7","N8","N9","N10","N11","N12"] {
        m.soc.periph.apply(&Action::Key{id:key_id(name).unwrap(),down});
    }
}

// PLATFORM347: overlap real USB delivery with four-note pressure while the
// panel is already awake, avoiding a cold-display redraw after every burst.
// The alternate raw USB note burst is queued BEFORE the authenticated commit.
// Timing uses only public host input and read-only cycle/RAM/USB observations.
fn panel_count(m:&mut Machine,count:usize,down:bool){
    for name in ["N1","N2","N3","N4","N5","N6","N7","N8","N9","N10","N11","N12"].iter().take(count){
        m.soc.periph.apply(&Action::Key{id:key_id(name).unwrap(),down});
    }
}
// PLATFORM348: PC-correlated observation, not another phase sweep.
// AQ347 authenticated these instruction addresses against the exact original
// ELF and XIP bytes. All firmware and target memory remain untouched.
fn phase_exchange(m:&mut Machine,o:&Observe,seq:u16,payload:&[u8],attempt:u64,instrument:&str)
    ->(Vec<u8>,bool,u32,u32,u32){
    let (entry,plan_end,space_call,space_entry,compare,ret,publish,serializer)=if instrument=="voxform"{
        (0x02003dbau32,0x0200411a,0x02004124,0x02003e38,0x02003e4a,0x02004128,0x02004130,0x02004258)
    }else{
        assert_eq!(instrument,"glossolalia");
        (0x02003d98u32,0x020041c4,0x020041ce,0x020043ca,0x020043dc,0x020041d2,0x020041e8,0x02004318)
    };
    assert!(m.soc.usb.midi_take().is_empty());
    assert_eq!(m.soc.usb.midi_pending(),0);
    assert_eq!(o.occupancy(m),0);
    // Use only the two previously evidenced pressure families (attempt 10
    // raw USB and attempt 4 panel); no timing search. The observer changes
    // emulator execution granularity, not firmware or IRQ state.
    assert!(attempt==10 || attempt==4);
    let tick_per_us=(m.soc.periph.hz as u64)/1_000_000;
    let offset=2000*tick_per_us;
    let start=m.soc.periph.cycles;
    let prior_write=m.soc.read32(o.write);
    if attempt==10 {for note in 48..56u8{m.soc.usb.midi_send(&[0x90,note,100]);}}
    else {panel_count(m,4,true);}
    let old_jit=m.cpu.jit_on;
    let old_skip=m.soc.periph.skip_idle;
    // CPU0 is the observed firmware core. Fail closed rather than attribute
    // a different core's execution to this handler.
    assert!(m.cpu1.is_none(),"unexpected active second core");
    m.cpu.jit_on=false;
    m.soc.periph.skip_idle=false;
    let mut sent=false;
    let mut stage=0u8;
    let mut effective=None;
    let mut caller_sp=None;
    let mut space_entered=false;
    let mut accepted=None;
    let mut peak=0u32;
    let mut pending_full=0u32;
    let mut delivered_full=0u32;
    let mut pending_audio=false;
    let mut samples=0u64;
    let mut stepped=0u64;
    let mut publish_hits=0u32;
    let mut serializer_hits=0u32;
    let mut serializer_full=0u32;
    let mut decision_write=0u32;
    let mut decision_applied=0u32;
    let deadline=m.soc.periph.ms()+500;
    while m.soc.periph.ms()<deadline && stepped<150_000_000 {
        let elapsed=m.soc.periph.cycles.saturating_sub(start);
        if !sent && elapsed>=offset{
            m.soc.usb.midi_send(&frame(11,SESSION,seq,payload));
            sent=true;
            println!("handler-send instrument={instrument} attempt={attempt} session={SESSION} seq={seq} occupancy={} ticks={elapsed}",o.occupancy(m));
        }
        let pc=m.cpu.pc;
        let regs=m.cpu.regs;
        let rets=m.cpu.rets;
        let count=m.cpu.insn_count;
        // Observe before instruction execution. In particular, only the
        // text-specific caller's event_space compare is attributed to this
        // wire command. Other local producers call the same function.
        if sent && pc==entry && regs[1]==11 {
            assert_eq!(stage,0,"duplicate text apply entry");
            stage=1;
            println!("handler-entry instrument={instrument} session={SESSION} seq={seq} pc={pc:#010x} r1={} ticks={elapsed}",regs[1]);
        }
        if stage==1 && pc==plan_end {stage=2;println!("handler-plan-end pc={pc:#010x} ticks={elapsed}");}
        if stage==2 && pc==space_call {
            stage=3;caller_sp=Some(m.cpu.sp);
            println!("handler-space-call pc={pc:#010x} caller_sp={:#010x} ticks={elapsed}",m.cpu.sp);
        }
        if stage==3 && pc==space_entry {
            assert!(!space_entered,"duplicate event_space entry before text-specific return");
            // The link register is valid at entry, not necessarily after the
            // nested event_base call. Match the caller here, not at compare.
            assert_eq!(rets,ret,"event_space entry is not the authenticated text caller");
            assert_eq!(Some(m.cpu.sp),caller_sp,"unexpected event_space entry stack");
            space_entered=true;
            println!("handler-space-entry pc={pc:#010x} rets={rets:#010x} sp={:#010x} ticks={elapsed}",m.cpu.sp);
        }
        if stage==3 && pc==compare {
            assert!(space_entered,"compare before authenticated event_space entry");
            assert!(effective.is_none(),"duplicate correlated compare");
            effective=Some(regs[1]);stage=4;
            println!("handler-capacity instrument={instrument} session={SESSION} seq={seq} pc={pc:#010x} rets={rets:#010x} effective={} raw={} ticks={elapsed}",regs[1],o.occupancy(m));
        }
        if stage==4 && pc==ret {
            assert_eq!(Some(m.cpu.sp),caller_sp,"event_space did not return to original caller stack");
            let ok=regs[0]!=0;
            assert_eq!(ok,effective.unwrap()<4,"capacity compare/return mismatch");
            accepted=Some(ok);stage=5;
            decision_write=m.soc.read32(o.write);
            decision_applied=m.soc.read32(o.applied);
            println!("handler-decision instrument={instrument} session={SESSION} seq={seq} pc={pc:#010x} r0={} effective={} write={decision_write} applied={decision_applied} ticks={elapsed}",regs[0],effective.unwrap());
        }
        if stage>=5 && pc==publish {
            assert_eq!(accepted,Some(true),"refused text reached publication");
            publish_hits+=1;
            println!("handler-publish pc={pc:#010x} ticks={elapsed}");
        }
        if sent && pc==serializer{
            serializer_hits+=1;
            if regs[2]>=65{serializer_full+=1;}
            println!("serializer-compare pc={pc:#010x} r2={} ticks={elapsed}",regs[2]);
        }
        m.run(1).expect("read-only single instruction observation");
        assert!(m.cpu1.is_none(),"unexpected second core release");
        assert_eq!(m.cpu.insn_count,count+1,"observer lost instruction granularity/reset");
        stepped+=1;
        if stepped%32==0 {
            samples+=1;
            let q=o.occupancy(m);assert!(q<=4);
            peak=peak.max(q);
            if sent && q==4 {if m.soc.usb.midi_pending()>0{pending_full+=1;}else{delivered_full+=1;}}
            if sent && m.soc.read32(o.write)!=prior_write && q>0{pending_audio=true;}
        }
        // Poll the public host reply interface at the same bounded sampling
        // interval; packet receipt is NOT the capacity decision.
        if stepped%32!=0 {continue;}
        let replies=m.soc.usb.midi_take();
        assert!(replies.len()<=1,"unexpected multiple replies");
        if let Some(v)=replies.into_iter().next(){
            assert!(sent);
            assert!(v.len()>=15&&v[..6]==[0xf0,0x7d,b'C',b'Y',1,0]&&v[v.len()-1]==0xf7);
            assert_eq!(v.len(),15+v[13] as usize);
            assert_eq!((0..4).fold(0u32,|x,i|x|((v[7+i] as u32)<<(7*i))),SESSION);
            assert_eq!(v[11] as u16|((v[12] as u16)<<7),seq);
            println!("handler-wire-before-adjudication instrument={instrument} seq={seq} stage={stage} effective={effective:?} bytes={v:02x?}");
            assert_eq!(stage,5,"no correlated actual text admission decision");
            assert_eq!(publish_hits,if accepted==Some(true){1}else{0});
            if accepted==Some(true) {
                assert_eq!(v[6],4);
            } else {
                assert_eq!(v[6],9);assert_eq!(v[14],7);
            }
            println!("handler-reply instrument={instrument} attempt={attempt} session={SESSION} seq={seq} op={} code={} effective={} accepted={} publish_hits={publish_hits} serializer_hits={serializer_hits} serializer_full={serializer_full} stepped={stepped} samples={samples} decision_write={decision_write} decision_applied={decision_applied} reply_write={} reply_applied={} bytes={v:02x?}",v[6],v[14],effective.unwrap(),accepted.unwrap(),m.soc.read32(o.write),m.soc.read32(o.applied));
            m.cpu.jit_on=old_jit;
            m.soc.periph.skip_idle=old_skip;
            return(v,pending_audio,peak,pending_full,delivered_full);
        }
    }
    panic!("bounded observer no reply instrument={instrument} attempt={attempt} stage={stage} effective={effective:?} stepped={stepped}");
}

fn revision(v:&[u8])->u32 {assert_eq!(v[6],4);(v[35] as u32)|((v[36] as u32)<<7)}
fn directed(instrument:&str, image:&[u8], symbols:&str,out:&Path) {
    let o=Observe::new(symbols);
    let mut m=Machine::from_image(image.to_vec(),0x02000120,&Options{strict:false,jit:true,lcd_timed:true,..Options::default()});
    run_to(&mut m,1100);m.soc.usb_plug();let until=m.soc.periph.ms()+1200;run_to(&mut m,until);
    assert!(m.soc.usb.product().is_some());
    let id=if instrument=="voxform"{4}else{5};
    assert_eq!(request(&mut m,1,SESSION,0,&[id],2)[14],id);
    let mut seq=0u16; let mut refused=false;let mut deferred=false;let mut pressure_observed=0;
    let mut tries=0;let mut pending_full_total=0u32;let mut delivered_full_total=0u32;
    for attempt in [10u64,4u64] {
        tries+=1;
        panic_silence(&mut m,&mut seq,SESSION);
        // Staged data must survive an actual refusal, without restaging on retry.
        let phrase="The word becomes music.";
        text_stage(&mut m,&mut seq,SESSION,0,phrase);
        let payload=[0,phrase.len() as u8,0];
        // Warm the existing standalone panel first; local notes do not replace
        // or restage the authenticated text. Let the warm event fully drain.
        trs_send(&mut m,&[0x90,60,100]);
        let until=m.soc.periph.ms()+120;run_to(&mut m,until);
        assert_eq!(o.occupancy(&mut m),0);
        let overflow_before=m.soc.read32(o.overflow);
        seq+=1;
        let (v,waited,peak,full_pending,full_delivered)=phase_exchange(&mut m,&o,seq,&payload,attempt,instrument);
        if peak==4 {pressure_observed+=1;}
        pending_full_total+=full_pending;delivered_full_total+=full_delivered;
        set_notes(&mut m,false);
        let until=m.soc.periph.ms()+120;run_to(&mut m,until);
        if v[6]==4 {
            println!("attempt={attempt} ordinary successful commit; full CY1 refusal not witnessed");
            assert_eq!(v[26],1);
            continue;
        }
        assert_eq!(v[14],7,"unexpected error, not queue refusal");
        assert!(m.soc.read32(o.overflow)>overflow_before,"refusal without overflow telemetry");
        refused=true;
        let rejected_seq=seq;
        seq+=1;let base=request(&mut m,3,SESSION,seq,&[],4);
        let w=m.soc.read32(o.write);let a=m.soc.read32(o.applied);
        assert_eq!(o.occupancy(&mut m),0);
        // Rejected sequence is not reusable after the queue has drained.
        let (replay,_)=observed_exchange(&mut m,&o,rejected_seq,11,&payload);
        assert_eq!(replay[6],9);assert_eq!(replay[14],6);
        assert_eq!(m.soc.read32(o.write),w);assert_eq!(m.soc.read32(o.applied),a);
        let audio_start=m.soc.periph.audio.len();let blocks=m.soc.read32(o.blocks);
        seq+=1;let (retried,pending)=observed_exchange(&mut m,&o,seq,11,&payload);
        assert_eq!(retried[6],4);assert_eq!(retried[26],1);
        assert_eq!(m.soc.read32(o.write),w.wrapping_add(1));
        assert_eq!(o.occupancy(&mut m),0);
        assert_eq!(revision(&retried),(revision(&base)+1)&16383);
        assert_eq!(revision(&retried),m.soc.read32(o.applied)&16383);
        assert!(m.soc.read32(o.blocks)>blocks);
        deferred=pending;
        let until=m.soc.periph.ms()+450;run_to(&mut m,until);
        let capture=&m.soc.periph.audio[audio_start..];
        assert!(audible(capture)>256);
        wav(&out.join(format!("{instrument}-retry.wav")),capture);
        panic_silence(&mut m,&mut seq,SESSION);
        println!("refusal/replay/fresh retry witnessed; initial pending={waited}, retry pending={pending}");
        break;
    }
    // A reached FIFO refusal and successful retry is distinct from proof of
    // waiting for audio application and from USB serializer backpressure.
    let report=format!("{{\"instrument\":\"{instrument}\",\"attempts\":{tries},\"phase_method\":\"exact-text-handler-PC\",\"full_pending_samples\":{pending_full_total},\"full_delivered_samples\":{delivered_full_total},\"full_panel_occupancy_observations\":{pressure_observed},\"cy1_full_fifo\":\"{}\",\"fresh_retry\":\"{}\",\"audio_pending_observed_before_reply\":\"{}\",\"usb_serializer_deferral\":\"NOT_TESTED\"}}\n",if refused{"PASS"}else{"NOT_REACHED"},if refused{"PASS"}else{"NOT_REACHED"},if deferred{"PASS"}else{"NOT_REACHED"});
    fs::write(out.join(format!("{instrument}-receipt.json")),&report).unwrap();println!("{report}");
}
fn main(){
    let a:Vec<String>=std::env::args().collect();assert_eq!(a.len(),5);
    let out=Path::new(&a[4]);fs::create_dir_all(out).unwrap();
    directed(&a[1],&fs::read(&a[2]).unwrap(),&fs::read_to_string(&a[3]).unwrap(),out);
}
