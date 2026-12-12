// SPDX-License-Identifier: MIT
// Actual FM-1 virtual CPU/USB paired with the pinned CYDaux C++ foreground codec.
// No physical bridge, radio, flash or publication of target binaries.
use fm1_soc::machine::{Machine, Options};
use fm1_soc::periph::{Action,key_id};
use std::{fs,io::Write,path::Path};
extern "C" {
    fn pair_open(generation:u32,session:u32,now:u32)->i32;
    fn pair_close();
    fn pair_begin(f:u32,s:u32,p:u32,intent:u32,now:u32)->i32;
    fn pair_pump(now:u32,out:*mut u8,capacity:usize)->i32;
    fn pair_receive(generation:u32,p:*const u8,n:usize,now:u32)->i32;
    fn pair_flags()->u32;
    fn pair_ticket()->u32;
    fn pair_outcome()->u32;
}
fn now(m:&Machine)->u32 {m.soc.periph.ms() as u32}
fn advance(m:&mut Machine,ms:u64) {
    let deadline=m.soc.periph.ms()+ms;
    for _ in 0..2_000_000 {
        if m.soc.periph.ms()>=deadline{return;}
        m.run(8192).expect("actual CPU/SoC execution");
    }
    panic!("clock stopped");
}
fn press(m:&mut Machine,name:&str) {
    let id=key_id(name).expect("reviewed panel key");
    m.soc.periph.apply(&Action::Key{id,down:true});advance(m,80);
    m.soc.periph.apply(&Action::Key{id,down:false});advance(m,80);
}
fn flags()->u32 {unsafe{pair_flags()}}
fn pump(m:&mut Machine,generation:u32,busy:&mut usize,prior:&mut Option<Vec<u8>>)->Option<Vec<u8>> {
    let mut request=[0u8;63];
    let n=unsafe{pair_pump(now(m),request.as_mut_ptr(),request.len())};
    assert!(n>=0,"companion unexpectedly retired");
    if n==0{return None;}
    let b=&request[..n as usize];
    if let Some(old)=prior.take(){assert_eq!(b[6],5);assert_eq!(&b[14..b.len()-1],&old[..]);}
    assert!(m.soc.usb.midi_take().is_empty(),"unsolicited response");
    println!("TX ms={} bytes={b:02x?}",now(m));m.soc.usb.midi_send(b);
    let deadline=m.soc.periph.ms()+500;
    for _ in 0..2_000_000 {
        if m.soc.periph.ms()>=deadline{break;}
        m.run(8192).expect("actual CPU while processing request");
        let mut replies=m.soc.usb.midi_take();if replies.is_empty(){continue;}
        assert_eq!(replies.len(),1);let r=replies.remove(0);
        println!("RX ms={} bytes={r:02x?}",now(m));
        assert_eq!(&r[7..13],&b[7..13]);
        assert_eq!(unsafe{pair_receive(generation,r.as_ptr(),r.len(),now(m))},1);
        if r[6]==13&&r[19]==1{*busy+=1;*prior=Some(b[14..b.len()-1].to_vec());}
        if (r[6]==13||r[6]==15)&&r[19]==2{assert_eq!(unsafe{pair_ticket()},0,"QUEUED is not applied");}
        return Some(r);
    }
    panic!("no actual USB reply");
}
fn pcm(m:&mut Machine,ms:u64,sounding:bool,path:&Path) {
    let start=m.soc.periph.audio.len();advance(m,ms);
    let p=&m.soc.periph.audio[start..];assert!(!p.is_empty());
    let nonzero=p.iter().filter(|s|**s!=0).count();assert_eq!(nonzero>0,sounding);
    let mut f=fs::File::create(path).unwrap();for &sample in p{f.write_all(&sample.to_le_bytes()).unwrap();}
    println!("PCM file={} values={} nonzero={nonzero}",path.display(),p.len());
}
fn transact(m:&mut Machine,g:u32,values:[u32;4],ticket:u32,busy:&mut usize)->Vec<u8>{
    assert_eq!(unsafe{pair_begin(values[0],values[1],values[2],values[3],now(m))},1);
    assert_eq!(unsafe{pair_ticket()},0);let mut prior=None;let mut ack=None;
    for _ in 0..40 {
        if let Some(r)=pump(m,g,busy,&mut prior){
            if r[6]==17{ack=Some(r);break;}
            if unsafe{pair_ticket()}!=0 {
                assert_eq!(unsafe{pair_ticket()},ticket);assert_eq!(flags()&8,0);
                assert!([3,4].contains(&unsafe{pair_outcome()}));
                assert_eq!(unsafe{pair_begin(1,1,1,0,now(m))},0);
            }
        }
        advance(m,20);
    }
    assert!(prior.is_none());assert_eq!(flags(),15);assert_eq!(unsafe{pair_ticket()},ticket);
    ack.expect("terminal ACK")
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),3);
    let out=Path::new(&args[2]);
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(fs::read(&args[1]).unwrap(),0x02000120,&opts);
    m.soc.usb_plug();m.soc.usb.audio_record(44100);advance(&mut m,1200);
    assert!(m.soc.usb.product().is_some());press(&mut m,"PLAY");
    pcm(&mut m,100,true,&out.join("lead-in.s16le"));
    let mut busy=0;let mut prior=None;
    assert_eq!(unsafe{pair_open(1,81,now(&m))},1);
    assert!(pump(&mut m,1,&mut busy,&mut prior).is_some());assert_eq!(flags(),7);
    let ack=transact(&mut m,1,[255,220,0,1],1,&mut busy);
    pcm(&mut m,100,true,&out.join("rain.s16le"));
    let _=transact(&mut m,1,[0,0,255,1],2,&mut busy);
    pcm(&mut m,100,true,&out.join("dry.s16le"));
    // A stale generation/duplicate ACK must neither be accepted nor retire a healthy idle session.
    advance(&mut m,751);assert_eq!(unsafe{pair_receive(1,ack.as_ptr(),ack.len(),now(&m))},0);assert_eq!(flags(),15);
    unsafe{pair_close()};advance(&mut m,1600);
    assert_eq!(unsafe{pair_open(2,82,now(&m))},1);
    assert!(pump(&mut m,2,&mut busy,&mut prior).is_some());assert_eq!(flags(),7);
    assert_eq!(unsafe{pair_receive(1,ack.as_ptr(),ack.len(),now(&m))},0);
    let _=transact(&mut m,2,[255,220,0,1],1,&mut busy);
    pcm(&mut m,100,true,&out.join("recovered.s16le"));
    // Cable cycle forces a real emulated bus reset while the remote lease is
    // still live. No target FIFO injection or mutation of firmware RAM.
    let reset_start=now(&m);
    unsafe{pair_close()};
    m.soc.usb.cable=false;advance(&mut m,10);
    assert!(m.soc.usb.product().is_none(),"virtual cable detach not observed");
    m.soc.usb_plug();
    // Observe host configuration at a finer CPU-step boundary, without
    // injecting target RAM or sending before the host reports readiness.
    let enum_deadline=m.soc.periph.ms()+800;
    for _ in 0..2_000_000 {
        if m.soc.usb.product().is_some()||m.soc.periph.ms()>=enum_deadline{break;}
        m.run(256).expect("actual CPU/SoC during re-enumeration");
    }
    assert!(m.soc.usb.product().is_some(),"virtual USB re-enumeration failed");
    assert_eq!(unsafe{pair_open(3,83,now(&m))},1);
    assert!(pump(&mut m,3,&mut busy,&mut prior).is_some());assert_eq!(flags(),7);
    assert!(now(&m).wrapping_sub(reset_start)<1500,"reconnect must precede lease expiry");
    let _=transact(&mut m,3,[0,0,255,1],1,&mut busy);
    println!("PASS actual virtual cable reset and fresh negotiation before old lease expiry");
    pcm(&mut m,100,true,&out.join("reset-recovered.s16le"));
    press(&mut m,"HOME");advance(&mut m,100);pcm(&mut m,100,false,&out.join("home.s16le"));
    println!("PASS actual paired C++ codec and target virtual USB; BUSY count={busy}; full FIFO coverage={}",if busy>0{"REACHED"}else{"NOT_REACHED"});
}
