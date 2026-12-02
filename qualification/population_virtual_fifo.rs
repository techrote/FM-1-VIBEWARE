// SPDX-License-Identifier: MIT
// Actual pinned target USB pressure witness; no firmware or emulator modifications.
// Ordinary MIDI notes are pipelined; exactly one CY1 request is outstanding.
use fm1_soc::machine::{Machine, Options};
use std::{fs, path::Path};

const SID:u32=0x12641;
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
fn request(m:&mut Machine,op:u8,seq:u16,p:&[u8])->(u8,Vec<u8>){
    assert!(m.soc.usb.midi_take().is_empty(),"unexpected stale response");
    let f=frame(op,seq,p);
    let sent=m.soc.periph.ms();
    m.soc.usb.midi_send(&f);
    while m.soc.periph.ms()<sent+500 {
        m.run(8192).expect("actual USB target");
        let replies=m.soc.usb.midi_take();
        if !replies.is_empty(){
            assert_eq!(replies.len(),1,"ambiguous response");
            let v=&replies[0];
            assert!(v.len()>=15 && v.len()==15+v[13] as usize);
            assert_eq!(&v[..6],&f[..6]);assert_eq!(&v[7..13],&f[7..13]);
            assert_eq!(v[v.len()-1],0xf7);
            assert!(v[6..v.len()-1].iter().all(|b|*b<128));
            println!("ms={} rtt={} seq={} request={} reply={:02x?}",m.soc.periph.ms(),m.soc.periph.ms()-sent,seq,op,v);
            return (v[6],v[14..v.len()-1].to_vec());
        }
    }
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
    let herald=args[1]=="semantic_herald";assert!(herald||args[1]=="chimeravox");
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
    // CAP=4; the pinned emulator packs standard MIDI messages into USB OUT
    // packets without advancing the CPU. Vary count and relative phase of the
    // single typed request. The ordinary MIDI sources never touch Herald source3.
    // No writes to target memory, interrupt masking or scheduler changes.
    for trial in 0..24 {
        expect(&mut m,&mut seq,8,&[],13,&[3]);advance(&mut m,100);
        if !herald {
            expect(&mut m,&mut seq,5,&[6,0],13,&[3]);
            expect(&mut m,&mut seq,10,&chunk,13,&[3]);
        }
        assert_eq!(m.soc.usb.midi_pending(),0);
        let n=[8,12,15][trial%3];
        let phase=(trial/3)%4;
        advance(&mut m,(trial%5) as u64);
        for i in 0..n {
            // All three Herald notes are CONFLICT, sources 0..2. Unlike
            // duplicate SIGNAL, each is a planned event. Ordinary MIDI is
            // independently owned standalone input, not companion traffic.
            m.soc.usb.midi_send(&[0x90,48+(i%3) as u8,100]);
        }
        println!("trial={trial} notes={n} phase_ms={phase} queued_usb_packets={}",m.soc.usb.midi_pending());
        advance(&mut m,phase as u64);
        let proposed=event(revision+1,revision);
        let (op,payload):(u8,&[u8])=if herald{(12,&proposed)}else{(11,&commit)};
        let result=next(&mut m,&mut seq,op,payload);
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
    fs::write(out.join("result.txt"),"VIRTUAL_FIFO_RETRY_NOT_REACHED: no correlated BUSY in bounded mixed-input pressure; not PASS\n").unwrap();
    panic!("VIRTUAL_FIFO_RETRY_NOT_REACHED");
}
