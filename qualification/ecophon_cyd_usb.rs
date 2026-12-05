// SPDX-License-Identifier: MIT
// Actual candidate CPU/USB smoke, independent of host DSP. No physical claim.
use fm1_soc::machine::{Machine, Options};
use fm1_soc::periph::{Action,key_id};
use std::fs;
fn advance(m:&mut Machine,ms:u64){
    let deadline=m.soc.periph.ms()+ms;
    for _ in 0..2_000_000 {
        if m.soc.periph.ms()>=deadline{return;}
        m.run(8192).expect("actual CPU/SoC execution");
    }
    panic!("clock stopped");
}
fn press(m:&mut Machine,name:&str){
    let id=key_id(name).expect("reviewed panel key");
    m.soc.periph.apply(&Action::Key{id,down:true});advance(m,80);
    m.soc.periph.apply(&Action::Key{id,down:false});advance(m,80);
}
fn exchange(m:&mut Machine,op:u8,session:u32,seq:u16,payload:&[u8],expected:u8)->Vec<u8>{
    let mut b=vec![0xf0,0x7d,b'C',b'Y',1,0,op];
    for i in 0..4{b.push(((session>>(7*i))&127) as u8);}
    b.extend([(seq&127) as u8,(seq>>7) as u8,payload.len() as u8]);b.extend_from_slice(payload);b.push(0xf7);
    assert!(m.soc.usb.midi_take().is_empty(),"unsolicited reply");
    m.soc.usb.midi_send(&b);
    let deadline=m.soc.periph.ms()+500;
    for _ in 0..2_000_000 {
        if m.soc.periph.ms()>=deadline{break;}
        m.run(8192).expect("actual CPU while processing request");
        let mut replies=m.soc.usb.midi_take();
        if replies.is_empty(){continue;}
        assert_eq!(replies.len(),1);
        let r=replies.remove(0);
        assert!(r.len()>=15&&r.len()==15+r[13] as usize&&r[r.len()-1]==0xf7);
        assert_eq!(&r[..6],&b[..6]);assert_eq!(&r[7..13],&b[7..13]);assert_eq!(r[6],expected);
        println!("USB op={op} seq={seq} reply={r:02x?}");
        return r[14..r.len()-1].to_vec();
    }
    panic!("no actual USB reply op={op} seq={seq}");
}
fn pcm(m:&mut Machine,ms:u64,sounding:bool){
    let start=m.soc.periph.audio.len();advance(m,ms);
    let p=&m.soc.periph.audio[start..];assert!(!p.is_empty());
    let nonzero=p.iter().filter(|s|**s!=0).count();
    assert_eq!(nonzero>0,sounding);println!("PCM values={} nonzero={nonzero}",p.len());
}
fn main(){
    let args:Vec<String>=std::env::args().collect();assert_eq!(args.len(),2);
    let opts=Options{strict:false,jit:true,lcd_timed:true,..Options::default()};
    let mut m=Machine::from_image(fs::read(&args[1]).unwrap(),0x02000120,&opts);
    m.soc.usb_plug();m.soc.usb.audio_record(44100);advance(&mut m,1200);
    assert!(m.soc.usb.product().is_some(),"USB enumeration failed");
    press(&mut m,"PLAY");pcm(&mut m,100,true);
    assert_eq!(exchange(&mut m,1,81,0,&[8],2),[8,1,0,0,8,2]);
    let ticket=[1,0,0,0,0];
    let mut payload=ticket.to_vec();payload.extend([1,127,1,92,1,0,0]);
    let mut seq=1;
    let mut r=exchange(&mut m,5,81,seq,&payload,13);
    // A correlated BUSY is allowed only with immutable same-ticket retry.
    for _ in 0..4 {
        if r[5]!=1{break;}
        advance(&mut m,30);seq+=1;r=exchange(&mut m,5,81,seq,&payload,13);
    }
    assert_eq!(&r[..5],&ticket);assert!([2,3,4].contains(&r[5]));
    for _ in 0..4 {
        if r[5]!=2{break;}
        advance(&mut m,30);seq+=1;r=exchange(&mut m,14,81,seq,&ticket,15);
    }
    assert_eq!(&r[..5],&ticket);assert!([3,4].contains(&r[5]));
    let terminal=r.clone();seq+=1;assert_eq!(exchange(&mut m,5,81,seq,&payload,13),terminal);
    seq+=1;assert_eq!(exchange(&mut m,16,81,seq,&ticket,17),[1,0,0,0,0,1]);
    seq+=1;assert_eq!(exchange(&mut m,16,81,seq,&ticket,17),[1,0,0,0,0,1]);
    pcm(&mut m,100,true);
    advance(&mut m,1600);assert_eq!(exchange(&mut m,1,81,0,&[8],9),[3]);
    assert_eq!(exchange(&mut m,1,82,0,&[8],2),[8,1,0,0,8,2]);
    pcm(&mut m,100,true);press(&mut m,"HOME");advance(&mut m,100);pcm(&mut m,100,false);
    println!("PASS actual candidate USB negotiation, terminal replay, ACK, expiry, reconnect and local HOME. Full-FIFO BUSY not required for this smoke.");
}
