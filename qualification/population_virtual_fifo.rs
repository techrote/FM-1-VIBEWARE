// SPDX-License-Identifier: MIT
// Actual pinned target USB pressure witness; no firmware or emulator modifications.
// One independent UART1/TRS MIDI stream competes with a typed USB request.
// Use the pinned emulator's natural 31250-baud Action::Midi path, not a shared OUT.
// Read-only, exact-image queue observation; never write target RAM or alter its scheduler.
use fm1_soc::machine::{Machine, Options};
use fm1_soc::periph::{Action,key_id};
use std::{fs, path::Path};

const SID:u32=0x12641;
// Local OBJECT symbols, 4 bytes each, section .bss, authenticated target ZIP
// 0d14a439567d3a843f932f763acb190a63a086d3d2dfa9e38b50eca7229986f2.
// Offsets from fm1_soc::RAM_BASE (not general FM-1 addresses).
// ELF SHA256: Chimera 189ec2feae6139d9a2dcb63e78d6f4f3206cf25ec0916e783dac6660738713e3
// Herald aaf2962a67881370a036c4a4b84f71ecad0ad6fd2b2f7ab175bbcc095008b02f.
// Order: rd, wr, overflow, event_id, target_audio_blocks.
struct Probe {
    offsets:[u32;5],
    first:Option<[u32;5]>,
    last:Option<[u32;5]>,
    peak:u32,
    full_samples:u32,
}
impl Probe {
    fn new(herald:bool)->Self{
        Self{offsets:if herald{[0xcc58,0xcc68,0xccd8,0xca08,0xcc78]}
                     else{[0xcdb0,0xcdc0,0xce34,0xcb5c,0xcdd0]},
             first:None,last:None,peak:0,full_samples:0}
    }
    fn sample(&mut self,m:&Machine)->u32{
        let state=self.offsets.map(|o|{
            assert!(o%4==0 && (o as usize)+4<=m.soc.ram.len());
            m.soc.ram.read32(o)
        });
        let depth=state[1].wrapping_sub(state[0]);
        assert!(depth<=4,"actual target FIFO bound");
        self.peak=self.peak.max(depth);
        if depth==4 {self.full_samples+=1;}
        if self.first.is_none(){self.first=Some(state);}
        if self.last!=Some(state){
            println!("QUEUE_SAMPLE ms={} cycles={} rd={} wr={} depth={} overflow={} event_id={} audio_blocks={}",
                     m.soc.periph.ms(),m.soc.periph.cycles,state[0],state[1],depth,state[2],state[3],state[4]);
            self.last=Some(state);
        }
        depth
    }
    fn summary(&self,trial:usize)->String{
        let a=self.first.expect("initial queue sample");
        let b=self.last.expect("final queue sample");
        format!("QUEUE_SUMMARY trial={trial} peak={} full_samples={} producer_delta={} consumer_delta={} overflow_delta={} audio_blocks_delta={}",
            self.peak,self.full_samples,b[1].wrapping_sub(a[1]),b[0].wrapping_sub(a[0]),
            b[2].wrapping_sub(a[2]),b[4].wrapping_sub(a[4]))
    }
}
fn advance(m:&mut Machine,ms:u64){
    let end=m.soc.periph.ms()+ms;
    while m.soc.periph.ms()<end {m.run(8192).expect("target CPU execution");}
}
fn frame(op:u8,seq:u16,p:&[u8])->Vec<u8>{
    assert!(seq<16384 && p.len()<=48 && p.iter().all(|v|*v<128));
    let mut f=vec![0xf0,0x7d,b'C',b'Y',1,0,op];
    for i in 0..4 {f.push(((SID>>(7*i))&127) as u8);}
    f.extend([seq as u8&127,(seq>>7) as u8,p.len() as u8]);
    f.extend(p);f.push(0xf7);f
}
// Separate natural input path: panel keys N4..6 (CHANGE) and N8..10
// (CONFLICT) address only standalone sources 0..2, never typed source 3.
// A second chord is delivered only if the typed reply is still outstanding.
// This uses the pinned emulator panel input API, not target RAM or IRQ control.
fn panel_chord(m:&mut Machine,down:bool){
    for k in [4u8,5,6,8,9,10] {
        let id=key_id(&format!("N{k}")).expect("pinned matrix key");
        assert_eq!(id,14+k);
        m.soc.periph.apply(&Action::Key{id,down});
    }
}
fn request(m:&mut Machine,op:u8,seq:u16,p:&[u8])->(u8,Vec<u8>){
    request_probed(m,op,seq,p,None,false)
}
fn request_probed(m:&mut Machine,op:u8,seq:u16,p:&[u8],mut probe:Option<&mut Probe>,panel_pressure:bool)->(u8,Vec<u8>){
    assert!(m.soc.usb.midi_take().is_empty(),"unexpected stale response");
    let f=frame(op,seq,p);
    let sent=m.soc.periph.ms();
    m.soc.usb.midi_send(&f);
    let mut panel_down=false;let mut panel_repeated=false;
    if panel_pressure {
        assert!(probe.is_some());panel_chord(m,true);panel_down=true;
        println!("PANEL_PRESSURE initial ms={sent}");
    }
    while m.soc.periph.ms()<sent+500 {
        m.run(if probe.is_some(){512}else{8192}).expect("actual USB target");
        if let Some(q)=probe.as_deref_mut(){q.sample(m);}
        let replies=m.soc.usb.midi_take();
        if !replies.is_empty(){
            assert_eq!(replies.len(),1,"ambiguous response");
            let v=&replies[0];
            assert!(v.len()>=15 && v.len()==15+v[13] as usize);
            assert_eq!(&v[..6],&f[..6]);assert_eq!(&v[7..13],&f[7..13]);
            assert_eq!(v[v.len()-1],0xf7);
            assert!(v[6..v.len()-1].iter().all(|b|*b<128));
            println!("ms={} rtt={} seq={} request={} reply={:02x?}",m.soc.periph.ms(),m.soc.periph.ms()-sent,seq,op,v);
            if panel_down {panel_chord(m,false);}
            return (v[6],v[14..v.len()-1].to_vec());
        }
        // The prior actual Herald traces split into ~2ms and 50–55ms
        // dispatch paths. Release the first chord, then re-press once while
        // the long request is still outstanding. Do not alter audio timing.
        let elapsed=m.soc.periph.ms()-sent;
        if panel_pressure && !panel_repeated {
            if panel_down && elapsed>=20 {
                panel_chord(m,false);panel_down=false;
            }
            if !panel_down && elapsed>=44 {
                panel_chord(m,true);panel_down=true;panel_repeated=true;
                println!("PANEL_PRESSURE deferred ms={} elapsed={elapsed}",m.soc.periph.ms());
            }
        }
    }
    if panel_down {panel_chord(m,false);}
    panic!("TRANSPORT_TIMEOUT seq={seq} op={op} pending={}",m.soc.usb.midi_pending());
}
fn next(m:&mut Machine,s:&mut u16,op:u8,p:&[u8])->(u8,Vec<u8>){
    *s+=1;request(m,op,*s,p)
}
fn expect(m:&mut Machine,s:&mut u16,op:u8,p:&[u8],reply:u8,body:&[u8]){
    assert_eq!(next(m,s,op,p),(reply,body.to_vec()));
}
fn event(rev:u16,reference:u16)->[u8;16]{
    [1,3,if reference==0{2}else{3},3,3,
     (rev&127) as u8,((rev>>7)&127) as u8,(rev>>14) as u8,
     (reference&127) as u8,((reference>>7)&127) as u8,(reference>>14) as u8,
     0,84,50,0,36]
}
fn canonical(e:&[u8;16])->Vec<u8>{
    let mut p=e[..11].to_vec();p.push(1);p
}
fn read_current(m:&mut Machine,s:&mut u16)->Vec<u8>{
    let (op,p)=next(m,s,16,&[0]);assert_eq!(op,17);assert_eq!(p.len(),29);
    assert!(p[17]<=4,"FIFO bound");p
}
fn history(m:&mut Machine,s:&mut u16)->Vec<u8>{
    let (op,p)=next(m,s,16,&[1]);assert_eq!(op,17);assert_eq!(p.len(),24);assert_eq!(p[1],1);p
}
fn event_id(p:&[u8])->u32{
    assert!(p[17]<=15);
    (0..5).fold(0u32,|v,i|v|((p[13+i] as u32)<<(7*i)))
}
fn wav(path:&Path,pcm:&[i16]){
    assert_eq!(pcm.len()%2,0);
    let bytes=(pcm.len()*2) as u32;let mut v=Vec::new();
    v.extend(b"RIFF");v.extend((bytes+36).to_le_bytes());v.extend(b"WAVEfmt ");
    v.extend(16u32.to_le_bytes());v.extend(1u16.to_le_bytes());v.extend(2u16.to_le_bytes());
    v.extend(44100u32.to_le_bytes());v.extend(176400u32.to_le_bytes());
    v.extend(4u16.to_le_bytes());v.extend(16u16.to_le_bytes());v.extend(b"data");v.extend(bytes.to_le_bytes());
    for s in pcm {v.extend(s.to_le_bytes());}fs::write(path,v).unwrap();
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),4);
    let herald=args[1]=="semantic_herald";assert!(herald,"Herald-only UART successor; Chimera evidence retained from #102");
    let out=Path::new(&args[3]);fs::create_dir_all(out).unwrap();
    let image=fs::read(&args[2]).unwrap();
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(image,0x02000120,&opts);
    advance(&mut m,1100);m.soc.usb_plug();m.soc.usb.audio_record(44100);advance(&mut m,1200);
    assert!(m.soc.usb.product().is_some(),"USB enumeration");
    let mut seq=0;
    let id=if herald{7}else{6};
    assert_eq!(request(&mut m,1,seq,&[id]),(2,vec![id,1,0,if herald{0}else{2},if herald{6}else{3},2]));
    let phrase=b"AA1 IY2 UW1 OW2 AA1 IY2 UW1";
    let mut chunk=vec![1,0,0,phrase.len() as u8];chunk.extend(phrase);
    let commit=[1,phrase.len() as u8,0];
    let mut accepted=event(16383,0);let mut revision=16383;
    if herald{
        expect(&mut m,&mut seq,12,&accepted,13,&[1]);
        expect(&mut m,&mut seq,14,&[3],15,&canonical(&accepted));
    }
    // Independent ingress: UART notes arrive at the pinned physical byte rate
    // while the USB controller processes its own typed request. No target RAM
    // writes, clock changes, IRQ manipulation or paused audio.
    let mut summaries=String::new();
    let mut global_peak=0;
    for trial in 0..1usize {
        expect(&mut m,&mut seq,8,&[],13,&[3]);advance(&mut m,100);
        assert_eq!(m.soc.usb.midi_pending(),0);
        assert_eq!(m.soc.periph.midi_queued(),0);
        let dropped_before=m.soc.periph.midi_dropped();
        let mut probe=Probe::new(true);
        assert_eq!(probe.sample(&m),0,"idle before independent pressure");
        // 120 complete note messages, 360 bytes, ~115 ms at 31.25 kbaud.
        // Sources 0..2, CONFLICT; never touch companion source 3.
        for i in 0..120 {
            for b in [0x90u8,48+(i%3) as u8,100] {
                m.soc.periph.apply(&Action::Midi{b});
            }
        }
        assert_eq!(m.soc.periph.midi_queued(),360);
        let deadline=m.soc.periph.ms()+100;
        let mut observed_full=false;
        while m.soc.periph.ms()<deadline && m.soc.periph.midi_queued()>0 {
            m.run(512).expect("natural UART/target execution");
            let depth=probe.sample(&m);
            if depth==4 && m.soc.periph.midi_queued()>0 {
                observed_full=true;
                println!("UART_FULL ms={} queued={} dropped={}",m.soc.periph.ms(),m.soc.periph.midi_queued(),m.soc.periph.midi_dropped());
                break;
            }
        }
        if !observed_full {
            let summary=probe.summary(trial);
            fs::write(out.join("queue-observations.txt"),&summary).unwrap();
            fs::write(out.join("result.txt"),format!("VIRTUAL_FIFO_RETRY_NOT_REACHED: UART did not fill target FIFO while stream active; {summary}")).unwrap();
            panic!("UART_PRESSURE_NOT_REACHED");
        }
        let proposed=event(revision+1,revision);
        let (op,payload):(u8,&[u8])=if herald{(12,&proposed)}else{(11,&commit)};
        seq+=1;
        assert_eq!(m.soc.usb.midi_pending(),0);
        assert_eq!((frame(op,seq,payload).len()+2)/3,11);
        let result=request_probed(&mut m,op,seq,payload,Some(&mut probe),false);
        assert_eq!(m.soc.usb.midi_pending(),0,"complete typed OUT delivered");
        // UART pressure is independent of the USB reply. Drain the bounded
        // stream and let audio run normally before making canonical queries.
        advance(&mut m,200);
        probe.sample(&m);
        assert_eq!(m.soc.periph.midi_queued(),0,"complete UART stream delivered");
        assert_eq!(m.soc.periph.midi_dropped(),dropped_before,"no emulator UART byte loss");
        println!("UART_DRAIN ms={} dropped_delta=0",m.soc.periph.ms());
        let summary=probe.summary(trial);
        println!("{summary}");
        summaries.push_str(&summary);summaries.push('\n');
        global_peak=global_peak.max(probe.peak);
        fs::write(out.join("queue-observations.txt"),&summaries).unwrap();
        if result==(13,vec![1]){
            if herald {
                accepted=proposed;revision+=1;
                expect(&mut m,&mut seq,14,&[3],15,&canonical(&accepted));
            }
            advance(&mut m,100);
            assert_eq!(m.soc.usb.midi_pending(),0);
            continue;
        }
        assert_eq!(result,(9,vec![7]),"expected QUEUED or explicit full-FIFO BUSY");
        assert_eq!(probe.peak,4,"correlated BUSY requires observed full target FIFO");
        let busy_seq=seq;
        println!("FIFO_BUSY_OBSERVED trial={trial} sequence={busy_seq}");
        if herald {expect(&mut m,&mut seq,14,&[3],15,&canonical(&accepted));}
        // Let the target's own audio consumer drain; never fake free capacity.
        advance(&mut m,200);
        assert_eq!(m.soc.usb.midi_pending(),0);
        assert_eq!(read_current(&mut m,&mut seq)[17],0);
        let prior=history(&mut m,&mut seq);let prior_id=event_id(&prior);
        assert_eq!(request(&mut m,op,busy_seq,payload),(9,vec![6]),"old BUSY sequence must not replay");
        if !herald {expect(&mut m,&mut seq,5,&[6,127],13,&[3]);}
        let start=m.soc.periph.audio.len();
        expect(&mut m,&mut seq,op,payload,13,&[1]); // no restaging or changed event revision
        if herald {expect(&mut m,&mut seq,14,&[3],15,&canonical(&proposed));}
        advance(&mut m,100);
        let current=read_current(&mut m,&mut seq);
        assert_eq!(current[13],84);assert_eq!(current[14],1);
        assert_eq!(current[15],if herald{36}else{84});
        assert_eq!(current[17],0);assert_eq!(current[28],2);
        let hist=history(&mut m,&mut seq);
        assert_eq!(event_id(&hist),prior_id+1);assert_eq!(hist[23],2);
        if herald {assert_eq!(&hist[2..13],&proposed[..11]);}
        else {
            assert!(hist[2..13].iter().all(|v|*v==0));
            expect(&mut m,&mut seq,11,&commit,9,&[4]); // one successful consumption
        }
        let pcm=&m.soc.periph.audio[start..];
        assert!(pcm.iter().filter(|v|**v!=0).count()>256);
        wav(&out.join("retried-speech.wav"),pcm);
        expect(&mut m,&mut seq,8,&[],13,&[3]);advance(&mut m,150);
        let audio=&m.soc.periph.audio;
        assert!(audio.len()>=4410&&audio[audio.len()-4410..].iter().all(|v|*v==0));
        wav(&out.join("panic-tail.wav"),&audio[audio.len()-4410..]);
        fs::write(out.join("result.txt"),format!("VIRTUAL_FIFO_RETRY_PASS instrument={} trial={trial} busy_seq={busy_seq} prior_id={prior_id} retried_id={}\n",args[1],event_id(&hist))).unwrap();
        println!("VIRTUAL_FIFO_RETRY_PASS {}",args[1]);return;
    }
    fs::write(out.join("result.txt"),format!("VIRTUAL_FIFO_RETRY_NOT_REACHED: no correlated BUSY in bounded independent UART/USB pressure; observed_peak={global_peak}; not PASS\n")).unwrap();
    panic!("VIRTUAL_FIFO_RETRY_NOT_REACHED");
}
