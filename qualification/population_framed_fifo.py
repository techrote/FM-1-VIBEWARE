"""Deterministic real adapter/decoder FIFO witness; not target USB timing."""
import population_origin as runner

# Reuse the frozen extraction/compiler harness and its actual frame helper.
prefix = runner.DRIVER.split("static unsigned pcm(void){", 1)[0]
assert "static size_t frame_request(" in prefix and "adapter.inc" in prefix
runner.DRIVER = prefix + r'''
static CydEndpoint ep;
static PopFrameLease lease;
static uint8_t reply[CYD_ENDPOINT_MAX_FRAME];
static uint16_t seq;
static uint32_t now=10;
static size_t req(unsigned op,const uint8_t *p,size_t n,unsigned expected){
    return frame_request(&ep,42,++seq,op,p,n,++now,expected,reply);
}
static void admission(unsigned op,const uint8_t *p,size_t n,unsigned result){
    assert(req(op,p,n,POP_WIRE_ADMISSION)==1&&reply[14]==result);
}
static unsigned block(void){
    int32_t samples[512]={0};
    unsigned nonzero=0;
    app_audio(samples,256);
    for(unsigned i=0;i<512;i+=2){
        assert(samples[i]==samples[i+1]);nonzero+=samples[i]!=0;
    }
    return nonzero;
}
static uint32_t unpack32(const uint8_t *p){
    assert(p[4]<=15);
    uint32_t v=0;for(unsigned i=0;i<5;i++)v|=(uint32_t)p[i]<<(7u*i);
    return v;
}
#ifdef POP_HERALD
static void payload(uint8_t p[POP_DEFAULT_BYTES],unsigned revision,unsigned pitch){
    ShEvent e={SH_VERSION,3,SH_CONFLICT,3,3,(uint16_t)revision,0};
    assert(pop_wire_event_encode(p,POP_EVENT_BYTES,&e));
    p[11]=SH_ABSTRACT;p[12]=(uint8_t)pitch;p[13]=100;p[14]=0;p[15]=36;
}
static void canonical(unsigned revision){
    uint8_t source_id=3;ShEvent e;
    assert(req(POP_WIRE_CANONICAL_QUERY,&source_id,1,POP_WIRE_CANONICAL_REPLY)==POP_CANONICAL_BYTES);
    assert(pop_wire_event_decode(reply+14,POP_EVENT_BYTES,&e)&&e.revision==revision&&e.source==3);
}
#else
static const uint8_t chunk[]={POP_TEXT_PHONEMES,0,0,3,'A','A','1'};
static const uint8_t commit[]={POP_TEXT_PHONEMES,3,0};
static void pitch(unsigned value){
    uint8_t p[]={POP_PITCH,(uint8_t)value};
    admission(POP_WIRE_PARAMETER,p,sizeof p,3);
}
#endif
int main(void){
#ifdef POP_HERALD
    sh_init(&context);
#endif
    assert(population_frame_init(&ep,&lease,1));
    uint8_t profile_id=POP_CANDIDATE_PROFILE;
    assert(req(CYD_DISCOVER,&profile_id,1,CYD_IDENTITY)==6&&lease.token);
    assert(block()==0);
    uint8_t selector=1;
    assert(req(POP_WIRE_APPLIED_QUERY,&selector,1,POP_WIRE_APPLIED_REPLY)==POP_WIRE_HISTORY_BYTES&&reply[15]==0);
    uint32_t versions[CAP+1];
    unsigned notes[CAP+1]={36,48,60,72,84};
    for(unsigned i=0;i<CAP;i++){
#ifdef POP_HERALD
        uint8_t event[POP_DEFAULT_BYTES];
        payload(event,16383u+i,notes[i]);
        admission(POP_WIRE_HERALD,event,sizeof event,1);
#else
        pitch(i*32u);
        admission(POP_WIRE_CHUNK,chunk,sizeof chunk,3);
        admission(POP_WIRE_COMMIT,commit,sizeof commit,1);
#endif
        versions[i]=wanted.version;
        assert(wr-rd==i+1u&&event_id==i+1u);
    }
#ifdef POP_HERALD
    uint8_t pending[POP_DEFAULT_BYTES];
    payload(pending,16387,84);
    const unsigned op=POP_WIRE_HERALD;
    canonical(16386);
#else
    pitch(0);
    admission(POP_WIRE_CHUNK,chunk,sizeof chunk,3);
    const uint8_t *pending=commit;
    const unsigned op=POP_WIRE_COMMIT;
#endif
#ifdef POP_HERALD
    const size_t length=sizeof pending;
#else
    const size_t length=sizeof commit;
#endif
    uint32_t w=wr,d=rd,v=wanted.version,o=overflow,s=slot,last=ep.last_ms;
    assert(req(op,pending,length,CYD_ERROR)==1&&reply[14]==7);
    uint16_t refused=seq;
    assert(wr==w&&rd==d&&wanted.version==v&&event_id==CAP&&slot==s&&overflow==o+1u);
    assert(ep.sequence==refused&&ep.last_ms==last);
#ifdef POP_HERALD
    canonical(16386);
#else
    assert(staged_length==3);
#endif
    assert(req(POP_WIRE_APPLIED_QUERY,&selector,1,POP_WIRE_APPLIED_REPLY)==POP_WIRE_HISTORY_BYTES&&reply[15]==0);
    /* Exactly one actual audio callback makes exactly one queue slot free. */
    unsigned signal=block();
    assert(wr-rd==CAP-1u&&applied_event==1);
    assert(frame_request(&ep,42,refused,op,pending,length,++now,CYD_ERROR,reply)==1&&reply[14]==6);
    assert(wr==w&&event_id==CAP&&overflow==o+1u);
#ifndef POP_HERALD
    pitch(127);
#endif
    admission(op,pending,length,1);
    versions[CAP]=wanted.version;
    assert(wr-rd==CAP&&event_id==CAP+1u);
#ifdef POP_HERALD
    canonical(16387);
#else
    assert(staged_length==0);
    assert(req(op,pending,length,CYD_ERROR)==1&&reply[14]==4);
#endif
    /* History is audio-owned: queued fifth event cannot replace first yet. */
    assert(req(POP_WIRE_APPLIED_QUERY,&selector,1,POP_WIRE_APPLIED_REPLY)==POP_WIRE_HISTORY_BYTES);
    assert(reply[15]==1&&unpack32(reply+27)==1&&unpack32(reply+32)==versions[0]&&reply[37]==2);
    for(unsigned i=1;i<=CAP;i++){
        signal+=block();
        assert(wr-rd==CAP-i&&applied_event==i+1u);
        assert(req(POP_WIRE_APPLIED_QUERY,&selector,1,POP_WIRE_APPLIED_REPLY)==POP_WIRE_HISTORY_BYTES);
        assert(reply[15]==1&&unpack32(reply+27)==i+1u&&unpack32(reply+32)==versions[i]&&reply[37]==2);
#ifdef POP_HERALD
        ShEvent e;assert(pop_wire_event_decode(reply+16,POP_EVENT_BYTES,&e)&&e.revision==16383u+i);
#endif
        uint8_t current=0;
        assert(req(POP_WIRE_APPLIED_QUERY,&current,1,POP_WIRE_APPLIED_REPLY)==POP_WIRE_CURRENT_BYTES);
        assert(reply[27]==notes[i]&&reply[28]==1&&reply[31]==CAP-i&&reply[42]==2);
#ifdef POP_HERALD
        assert(reply[29]==36);
#else
        assert(reply[29]==notes[i]);
#endif
    }
    assert(signal>0);
    admission(POP_WIRE_PANIC,0,0,3);
    assert(block()==0);
    cyd_endpoint_disconnect(&ep);assert(!lease.token&&block()==0);
    printf("FRAMED_FIFO_RETRY_PASS profile=%u capacity=%u busy_seq=%u applied=%u nonzero=%u\\n",
           profile_id,CAP,refused,applied_event,signal);
    return 0;
}
'''
if __name__ == "__main__":
    runner.main()
