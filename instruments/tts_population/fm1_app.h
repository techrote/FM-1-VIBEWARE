/* Common standalone adapter; no new CY1 wire IDs claimed. */
#ifdef POP_HERALD
#define APP_NAME "SEMANTIC HERALD"
#else
#define APP_NAME "CHIMERAVOX"
#endif
#ifdef POP_TYPED_USB_CANDIDATE
#define CYD_ENDPOINT_SERVICE 1
#define POP_TYPED_FRAME_CANDIDATE 1
#endif
#include "platform.c"
#ifdef POP_TYPED_FRAME_CANDIDATE
#include "cyd_endpoint.h"
#endif
#include "population.h"
#include "../../platform/companion/population_endpoint.h"
#include "../../platform/companion/population_receipt.h"
#include "../../platform/companion/population_wire.h"
#include "../../platform/companion/population_origin.h"
#include "rate.h"
#ifdef POP_TYPED_USB_CANDIDATE
/* USB foreground epoch and audio lease epoch are deliberately separate.
 * A foreground sync must not reauthorize an old audio command. */
static uint32_t pop_tx_reset_epoch, pop_tx_config_epoch;
static volatile uint32_t pop_audio_reset_epoch,pop_audio_config_epoch,pop_audio_token;
static int pop_tx_current(void){
    return *(volatile uint8_t *)&usb.config &&
        pop_tx_reset_epoch==*(volatile uint32_t *)&usb.resets &&
        pop_tx_config_epoch==cyd_config_epoch;
}
static int population_usb_commit_begin(uint32_t *lock){
    *lock=irq_save();
    if(pop_tx_current())return 1;
    irq_restore(*lock);return 0;
}
/* Caller owns the single non-nestable IRQ region. */
static void population_usb_bind_audio(uint32_t token){
    pop_audio_reset_epoch=pop_tx_reset_epoch;pop_audio_config_epoch=pop_tx_config_epoch;
    RING_PUBLISH();pop_audio_token=token;
}
/* Audio samples transport ownership independently of foreground progress. */
static int population_usb_audio_current(uint32_t token){
    return token&&token==pop_audio_token&&*(volatile uint8_t *)&usb.config&&
        pop_audio_reset_epoch==*(volatile uint32_t *)&usb.resets&&
        pop_audio_config_epoch==cyd_config_epoch;
}
#endif
#if BOARD_SMK37 || FS != 44100u || VF_RATE != 24000u
#error Wrong target audio contract
#endif
enum { CAP=4 };
typedef struct { vf_plan plan; CvControls controls; uint32_t id,version; uint8_t note; ShEvent context; uint32_t origin; } Event;
typedef struct { CvControls controls; uint32_t version,serial,cutoff; uint8_t mute; uint32_t companion_epoch; } Command;
static Chimera engine;
static VwRate rate;
static Event fifo[CAP];
static Command wanted={{57,100,128,128,0,180,0},0,0,0,1,0},slots[2]={{{57,100,128,128,0,180,0},0,0,0,1,0},{{57,100,128,128,0,180,0},0,0,0,1,0}};
static PopOrigin companion_origin;
static uint32_t audio_origin;
static volatile uint32_t slot,rd,wr,applied,applied_event,overflow,applied_serial;
static volatile uint8_t owner,active;
static uint32_t seen_serial,event_id,control_version;
/* Single audio writer; foreground retries on a changed generation, never waits. */
static PopAppliedReceipt audio_state;
static volatile PopAppliedReceipt audio_receipt;
static volatile uint32_t audio_generation;
static volatile uint32_t target_audio_blocks,target_audio_max_ticks;
#ifdef POP_HERALD
static volatile uint16_t applied_context_revision,applied_context_reference;
static volatile uint8_t applied_context_source,applied_context_kind;
#endif
#ifdef POP_HERALD
static unsigned style;
static ShContext context;
static volatile PopCanonicalReceipt canonical_receipts[SH_SOURCES];
static unsigned source,kind,urgency,certainty;
#else
static unsigned bank;
static char staged_text[VF_TEXT_MAX];
static size_t staged_length;
static unsigned staged_mode;
static void clear_staged_text(void){staged_length=0;}
#define POP_BANK1_FIRST "M AE1 SH IY2 N SIL"
#define POP_BANK1_SECOND "V OW1 K AH L"
static const char *const banks[]={"the voice changes shape",POP_BANK1_FIRST " " POP_BANK1_SECOND,"a breath becomes a tone","AA1 IY2 UW1 OW2 SH HH"};
static const char *population_panel_bank_line(unsigned selected,unsigned line){
    if(selected>=sizeof banks/sizeof banks[0]||line>1u)return "";
    if(selected==1u)return line?POP_BANK1_SECOND:POP_BANK1_FIRST;
    return line?"":banks[selected];
}
#endif
static void publish(void){unsigned x=slot^1u;slots[x]=wanted;RING_PUBLISH();slot=x;}
static int space(void){return wr-rd<CAP;}
/* Foreground-only native seam. A transport must retain the returned token. */
static uint32_t population_companion_begin(void){
    uint32_t token=pop_origin_begin(&companion_origin);
    if(token){wanted.companion_epoch=token;wanted.version++;publish();}
    return token;
}
static int population_companion_end(uint32_t token){
    if(!pop_origin_end(&companion_origin,token))return 0;
#ifndef POP_HERALD
    clear_staged_text();
#endif
    wanted.companion_epoch=0;wanted.version++;publish();return 1;
}
/* Native companion parameter ingress: unlike standalone origin zero, a
 * transport must present a live, nonzero lease. Refusal has no side effect.
 * Accepting a parameter never unmutes or adds a FIFO event. */
static int population_companion_parameter(uint32_t token,unsigned id,unsigned value){
    if(!token||!pop_origin_matches(companion_origin.live,token))return 0;
    CvControls trial=wanted.controls;
    if(!pop_chimera_parameter(&trial,id,value))return 0;
    wanted.controls=trial;wanted.version++;publish();return 1;
}
/* Candidate 7-bit scalar ingress, still using native IDs and the live lease.
 * No registered profile or feedback quantization is implied. */
static int population_companion_parameter7(uint32_t token,unsigned id,unsigned value){
    unsigned native;
    return pop_chimera_midi7_value(id,value,&native)&&population_companion_parameter(token,id,native);
}
static void panic_now(void){
#ifndef POP_HERALD
    clear_staged_text();
#endif
    wanted.mute=1;wanted.cutoff=wr;wanted.serial++;wanted.version++;publish();
}
/* Companion panic is the existing global safety action, not lease retirement.
 * A delayed request from a retired lease must not cut newer local audio. */
static int population_companion_panic(uint32_t token){
    if(!token||token!=companion_origin.live)return 0;
    panic_now();return 1;
}
static int enqueue(void *opaque,const vf_plan *p,CvControls controls,uint8_t note,ShEvent event_context){
    uint32_t origin=opaque?*(const uint32_t *)opaque:0;
    if(!pop_origin_matches(companion_origin.live,origin))return 0;
    if(!space()){overflow++;return 0;}
    uint32_t w=wr;fifo[w%CAP]=(Event){*p,controls,++event_id,wanted.version+1u,note,event_context,origin};
    RING_PUBLISH();wr=w+1u;
    wanted.controls=controls;wanted.mute=0;wanted.version++;publish();return 1;
}
#ifdef POP_HERALD
#ifdef POP_TYPED_USB_CANDIDATE
/* Speech planning can be expensive. Commit only the bounded trial and event
 * after rechecking the RX generation, with no IRQ lock during sh_plan. */
static PopAdmission population_usb_herald_commit(uint32_t origin,const ShEvent *e,const ShPolicy *p,uint8_t note){
    ShContext trial=context;
    vf_plan plan;CvControls controls;
    int result=sh_plan(&trial,e,p,&plan,&controls);
    if(result!=SH_PLANNED&&result!=SH_SUPPRESSED)return POP_REFUSED;
    uint32_t lock;
    if(!population_usb_commit_begin(&lock))return POP_REFUSED;
    if(origin!=companion_origin.live){irq_restore(lock);return POP_REFUSED;}
    if(!space()){irq_restore(lock);return POP_BUSY;}
    if(result==SH_PLANNED&&!enqueue(&origin,&plan,controls,note,*e)){
        irq_restore(lock);return POP_BUSY;
    }
    context=trial;
    PopCanonicalReceipt receipt;
    if(pop_canonical_read(&context,e->source,&receipt))canonical_receipts[e->source]=receipt;
    irq_restore(lock);
    return result==SH_SUPPRESSED?POP_SUPPRESSED:POP_QUEUED;
}
#endif
static PopAdmission population_submit_herald(uint32_t origin,const ShEvent *e,const ShPolicy *p,uint8_t note){
    if(!pop_origin_matches(companion_origin.live,origin)||(origin&&(note<36||note>84)))return POP_REFUSED;
    if(!space()){overflow++;return POP_BUSY;}
#ifdef POP_TYPED_USB_CANDIDATE
    if(origin)return population_usb_herald_commit(origin,e,p,note);
#endif
    PopAdmission result=pop_herald_submit(&context,e,p,note,1,enqueue,&origin);
    if(result==POP_QUEUED||result==POP_SUPPRESSED){
        PopCanonicalReceipt receipt;
        if(pop_canonical_read(&context,e->source,&receipt))canonical_receipts[e->source]=receipt;
    }
    return result;
}
#else
#ifdef POP_TYPED_USB_CANDIDATE
static int population_usb_guarded_enqueue(void *opaque,const vf_plan *p,CvControls controls,uint8_t note,ShEvent event_context){
    uint32_t lock;
    if(!population_usb_commit_begin(&lock))return 0;
    int queued=enqueue(opaque,p,controls,note,event_context);
    irq_restore(lock);return queued;
}
#endif
static PopAdmission population_submit_chimera(uint32_t origin,const vf_plan *p,CvControls c,uint8_t note){
    if(!pop_origin_matches(companion_origin.live,origin)||(origin&&(note<36||note>84)))return POP_REFUSED;
    if(!space()){overflow++;return POP_BUSY;}
#ifdef POP_TYPED_USB_CANDIDATE
    if(origin)return pop_chimera_submit(p,c,note,1,population_usb_guarded_enqueue,&origin);
#endif
    return pop_chimera_submit(p,c,note,1,enqueue,&origin);
}
#endif
/* Transport-facing admission must not accept standalone origin zero or
 * narrow an unvalidated wider note. Keep internal standalone trigger separate. */
#ifdef POP_HERALD
static PopAdmission population_companion_submit_herald(uint32_t token,const ShEvent *e,const ShPolicy *p,unsigned note){
    if(!token||token!=companion_origin.live||note<36u||note>84u||!e||!p)return POP_REFUSED;
    if(e->version!=SH_VERSION||e->source>=SH_SOURCES||e->kind>=SH_KIND_COUNT||
       e->urgency>3u||e->certainty>3u||!e->revision||
       p->style>=SH_STYLE_COUNT||p->pitch<36u||p->pitch>84u||p->rate<50u||p->rate>200u)return POP_REFUSED;
    int needs_reference=e->kind==SH_ACK||e->kind==SH_CANCEL||e->kind==SH_CHANGE;
    if(needs_reference?(!e->reference||e->reference>=e->revision):e->reference!=0)return POP_REFUSED;
    return population_submit_herald(token,e,p,(uint8_t)note);
}
/* Length-delimited policy ingress for a future registered transport. The
 * typed event is copied by the existing queue; no policy pointer is retained. */
static PopAdmission population_companion_submit_policy(uint32_t token,const ShEvent *e,
        unsigned style,unsigned pitch,unsigned rate,unsigned note,unsigned mode,
        const char *bytes,size_t length){
    if(!token||token!=companion_origin.live||!e||note<36u||note>84u)return POP_REFUSED;
    char scratch[VF_TEXT_MAX+1u];
    ShPolicy policy;
    if(!pop_herald_policy_bytes(&policy,scratch,style,pitch,rate,mode,bytes,length))return POP_REFUSED;
    return population_companion_submit_herald(token,e,&policy,note);
}
#else
static PopAdmission population_companion_submit_chimera(uint32_t token,const vf_plan *p,CvControls c,unsigned note){
    if(!token||token!=companion_origin.live||note<36u||note>84u||!p)return POP_REFUSED;
    if(c.pitch<36u||c.pitch>84u||c.rate<50u||c.rate>200u||p->truncated)return POP_REFUSED;
    /* The normal queue path validates the plan when there is space. If full,
     * validate here before reporting BUSY/overflow; audio can only free space. */
    if(!space()&&!vf_plan_valid(p))return POP_REFUSED;
    return population_submit_chimera(token,p,c,(uint8_t)note);
}
/* Foreground text-commit seam: explicit byte count, current native controls,
 * note as pitch/owner. No wire framing or profile registration here. */
static PopAdmission population_companion_submit_text(uint32_t token,unsigned mode,
        const char *bytes,size_t length,unsigned note){
    if(!token||token!=companion_origin.live||note<36u||note>84u)return POP_REFUSED;
    vf_plan plan;
    if(!pop_chimera_plan_bytes(&plan,mode,bytes,length))return POP_REFUSED;
    CvControls c=wanted.controls;c.pitch=(uint8_t)note;
    return population_companion_submit_chimera(token,&plan,c,note);
}
/* Local staging for existing text chunk/commit semantics. Not a wire codec.
 * No audio command or FIFO debt is created until successful admission. */
static int population_companion_text_chunk(uint32_t token,unsigned mode,size_t offset,
        const char *bytes,size_t length){
    if(!token||token!=companion_origin.live||mode>POP_TEXT_PHONEMES||!bytes||
       !length||length>43u||offset>VF_TEXT_MAX||length>VF_TEXT_MAX-offset)return 0;
    if(offset&&(mode!=staged_mode||offset!=staged_length))return 0;
    for(size_t i=0;i<length;i++){
        unsigned char b=(unsigned char)bytes[i];if(b<32u||b>126u)return 0;
    }
    if(!offset){staged_mode=mode;staged_length=0;}
    for(size_t i=0;i<length;i++)staged_text[offset+i]=bytes[i];
    staged_length=offset+length;return 1;
}
static PopAdmission population_companion_text_commit(uint32_t token,unsigned mode,size_t total,unsigned note){
    if(!token||token!=companion_origin.live||!total||total!=staged_length||mode!=staged_mode)return POP_REFUSED;
    PopAdmission result=population_companion_submit_text(token,mode,staged_text,total,note);
    if(result==POP_QUEUED)clear_staged_text();
    return result;
}
/* Foreground binding for a commit frame without a note field. Sample desired
 * pitch on every attempt, including explicit retry after BUSY. */
static PopAdmission population_companion_text_commit_current(uint32_t token,unsigned mode,size_t total){
    return population_companion_text_commit(token,mode,total,wanted.controls.pitch);
}
#endif
static PopAdmission trigger(unsigned note){
    CvControls c=wanted.controls;
    c.pitch=(uint8_t)(note<36?36:note>84?84:note);
    if(!space()){overflow++;return POP_BUSY;}
#ifdef POP_HERALD
    ShEvent old=context.last[source];
    if(old.revision==65535u)return POP_REFUSED;
    ShEvent e={SH_VERSION,(uint8_t)source,(uint8_t)kind,(uint8_t)urgency,(uint8_t)certainty,(uint16_t)(old.revision+1u),0};
    if(kind==SH_CHANGE||kind==SH_ACK||kind==SH_CANCEL)e.reference=old.revision;
    ShPolicy p={(uint8_t)style,c.pitch,c.rate,0,0};
    return population_submit_herald(0,&e,&p,(uint8_t)note);
#else
    vf_plan plan;
    int result=(bank&1u)?vf_plan_phonemes(&plan,banks[bank]):vf_plan_text(&plan,banks[bank]);
    if(result!=0)return POP_REFUSED;
    return population_submit_chimera(0,&plan,c,(uint8_t)note);
#endif
}
static int16_t next(void *p){return cv_next((Chimera *)p);}
static void app_audio(int32_t *out,uint32_t n){
    uint32_t started=fm1_ticks();Command c=slots[slot];
#ifdef POP_TYPED_USB_CANDIDATE
    if(c.companion_epoch&&!population_usb_audio_current(c.companion_epoch))c.companion_epoch=0;
#endif
    if(!engine.carrier.sample_rate){cv_init(&engine,0x531247u);vw_rate_clear(&rate);}
    if(seen_serial!=c.serial){
        cv_panic(&engine);vw_rate_clear(&rate);seen_serial=c.serial;audio_origin=0;owner=0;active=0;
        if((uint32_t)(c.cutoff-rd)<0x80000000u)rd=c.cutoff;
        applied_serial=c.serial;
    }
    if(c.mute){
        cv_panic(&engine);vw_rate_clear(&rate);owner=0;active=0;audio_origin=0;
        /* A muted command receipt must describe actual engine controls. */
        (void)cv_controls(&engine,c.controls);control_version=c.version;applied=c.version;goto metrics;
    }
    if(!pop_origin_matches(c.companion_epoch,audio_origin)){
        cv_panic(&engine);vw_rate_clear(&rate);owner=0;active=0;audio_origin=0;
    }
    /* Retire stale companion events at the head; local and new-generation
     * events keep their FIFO order. At most CAP entries are inspected. */
    for(unsigned i=0;i<CAP&&rd!=wr;i++){
        RING_PUBLISH();
        if(pop_origin_matches(c.companion_epoch,fifo[rd%CAP].origin))break;
        rd++;
    }
    if(rd!=wr){
        RING_PUBLISH();Event e=fifo[rd%CAP];rd++;
        cv_panic(&engine);vw_rate_clear(&rate);
        (void)cv_controls(&engine,e.controls);
        if(cv_start(&engine,&e.plan)){
            owner=e.note;control_version=e.version;applied_event=e.id;audio_origin=e.origin;audio_state.event_origin=e.origin;
            pop_receipt_started(&audio_state,e.context,e.id,e.version);
#ifdef POP_HERALD
            applied_context_source=e.context.source;applied_context_kind=e.context.kind;
            applied_context_revision=e.context.revision;applied_context_reference=e.context.reference;
#endif
        }
    }
    /* Do not let a later queued note overwrite the earlier event's identity or pitch. */
    if(rd==wr&&c.version!=control_version&&(uint32_t)(c.version-control_version)<0x80000000u){
        (void)cv_controls(&engine,c.controls);control_version=c.version;
    }
    for(uint32_t i=0;i<n;i++){int32_t v=vw_rate_step(&rate,next,&engine);out[2u*i]+=v;out[2u*i+1u]+=v;}
    active=(uint8_t)cv_busy(&engine);if(!active){owner=0;audio_origin=0;}
    if(rd==wr)applied=control_version;
metrics:;
    audio_state.controls=engine.controls;audio_state.command_version=applied;
    audio_state.panic_serial=applied_serial;audio_state.pending=wr-rd;
    audio_state.active=active;audio_state.owner=owner;audio_state.muted=c.mute;audio_state.active_origin=audio_origin;
    audio_state.companion_epoch=c.companion_epoch;
    audio_receipt=audio_state;RING_PUBLISH();audio_generation++;
    uint32_t elapsed=fm1_ticks()-started;
    if(elapsed>target_audio_max_ticks)target_audio_max_ticks=elapsed;
    target_audio_blocks++;
}
static int read_audio_receipt(PopAppliedReceipt *out){
    uint32_t before=audio_generation;
    if(!before)return 0;
    RING_PUBLISH();PopAppliedReceipt snapshot=audio_receipt;RING_PUBLISH();
    if(before!=audio_generation)return 0;
    *out=snapshot;return 1;
}
/* Native transport read seam. No wire layout or transport authentication implied. */
static int population_companion_read_audio(uint32_t token,PopAppliedReceipt *out){
    if(!out||!token||token!=companion_origin.live)return 0;
    PopAppliedReceipt trial;
    if(!read_audio_receipt(&trial)||trial.companion_epoch!=token)return 0;
    *out=trial;return 1;
}
#ifdef POP_HERALD
static int population_companion_read_canonical(uint32_t token,unsigned source_id,PopCanonicalReceipt *out){
    if(!out||!token||token!=companion_origin.live||source_id>=SH_SOURCES||!context.seen[source_id])return 0;
    *out=canonical_receipts[source_id];return 1;
}
#endif
/* Candidate payload dispatch after a validated frame/session/sequence.
 * Caller supplies the actual live native lease and space for 48 reply bytes.
 * Immediate correlated response; no coalesced mutation acknowledgement.
 * Return existing CY1 error code (0 = success). Never activate IDs here. */
static int population_wire_dispatch(uint32_t token,unsigned op,const uint8_t *p,size_t n,
        uint8_t *reply_op,uint8_t out[POP_WIRE_MAX],size_t *out_n){
    if(!reply_op||!out||!out_n)return 1;
    *out_n=0;
    if(!token||token!=companion_origin.live)return 3;
    if(n>POP_WIRE_MAX||(!p&&n))return 1;
    for(size_t i=0;i<n;i++)if(p[i]>127u)return 1;
    unsigned admission=3;
    PopAdmission result;
    switch(op){
    case POP_WIRE_PANIC:
        if(n)return 1;
        if(!population_companion_panic(token))return 4;
        break;
#ifndef POP_HERALD
    case POP_WIRE_PARAMETER:
        if(n!=2u)return 1;
        if(p[0]>POP_PITCH)return 5;
        if(!population_companion_parameter7(token,p[0],p[1]))return 4;
        break;
    case POP_WIRE_CHUNK:
        if(n<5u||p[0]>POP_TEXT_PHONEMES||!p[3]||p[3]>43u||n!=4u+p[3])return 1;
        if(!population_companion_text_chunk(token,p[0],(unsigned)p[1]|((unsigned)p[2]<<7),
                                             (const char *)(p+4),p[3]))return 4;
        break;
    case POP_WIRE_COMMIT:
        if(n!=3u||p[0]>POP_TEXT_PHONEMES)return 1;
        result=population_companion_text_commit_current(token,p[0],(unsigned)p[1]|((unsigned)p[2]<<7));
        if(result==POP_BUSY)return 7;
        if(result!=POP_QUEUED)return 4;
        admission=1;
        break;
#else
    case POP_WIRE_HERALD:{
        ShEvent e;ShPolicy policy;uint8_t note;
        if(n!=POP_DEFAULT_BYTES)return 1;
        if(!pop_wire_default_decode(p,n,&e,&policy,&note))return 4;
        result=population_companion_submit_herald(token,&e,&policy,note);
        if(result==POP_BUSY)return 7;
        if(result==POP_REFUSED)return 4;
        admission=result==POP_SUPPRESSED?2u:1u;
        break;
    }
    case POP_WIRE_CANONICAL_QUERY:{
        PopCanonicalReceipt r;
        if(n!=1u)return 1;
        if(p[0]>=SH_SOURCES)return 5;
        if(population_companion_read_canonical(token,p[0],&r)){
            if(!pop_wire_canonical_encode(out,POP_CANONICAL_BYTES,&r.event,r.active))return 4;
            *out_n=POP_CANONICAL_BYTES;
        }
        *reply_op=POP_WIRE_CANONICAL_REPLY;return 0;
    }
#endif
    case POP_WIRE_APPLIED_QUERY:{
        PopAppliedReceipt r;
        if(n!=1u)return 1;
        if(p[0]>1u)return 5;
        int ready=population_companion_read_audio(token,&r);
        *out_n=pop_wire_applied_encode(out,p[0],token,ready?&r:0);
        if(!*out_n)return 4;
        *reply_op=POP_WIRE_APPLIED_REPLY;return 0;
    }
    default:return 4;
    }
    out[0]=(uint8_t)admission;*out_n=1;*reply_op=POP_WIRE_ADMISSION;return 0;
}
#ifdef POP_TYPED_FRAME_CANDIDATE
#ifdef POP_HERALD
enum { POP_CANDIDATE_PROFILE=7 };
#else
enum { POP_CANDIDATE_PROFILE=6 };
#endif
typedef struct { uint32_t session, token; PopSessionHistory used; } PopFrameLease;
static int population_frame_open(void *context,uint32_t session){
    PopFrameLease *lease=context;
    if(lease->token||!pop_session_claim(&lease->used,session,0))return 0;
#ifdef POP_TYPED_USB_CANDIDATE
    uint32_t lock;
    if(!population_usb_commit_begin(&lock))return 0;
#endif
    uint32_t token=population_companion_begin();
    if(!token){
#ifdef POP_TYPED_USB_CANDIDATE
        irq_restore(lock);
#endif
        return 0;
    }
    /* Single foreground writer: no change to the ledger between preflight
     * and commit. Active same-ID discovery retries bypass this open hook. */
    (void)pop_session_claim(&lease->used,session,1);
    lease->session=session;lease->token=token;
#ifdef POP_TYPED_USB_CANDIDATE
    population_usb_bind_audio(token);irq_restore(lock);
#endif
    return 1;
}
static void population_frame_close(void *context,uint32_t session){
    PopFrameLease *lease=context;
    if(!lease->token||session!=lease->session)return;
    (void)population_companion_end(lease->token);
    lease->token=0;lease->session=0;
}
static int population_frame_dispatch(void *context,uint8_t op,const uint8_t *p,size_t n,
        uint8_t *reply_op,uint8_t *out,size_t *out_n){
    PopFrameLease *lease=context;
#ifdef POP_TYPED_USB_CANDIDATE
#ifdef POP_HERALD
    if(op==POP_WIRE_HERALD)
#else
    if(op==POP_WIRE_COMMIT)
#endif
        return population_wire_dispatch(lease->token,op,p,n,reply_op,out,out_n);
    uint32_t lock;
    if(!population_usb_commit_begin(&lock))return 3;
    int result=population_wire_dispatch(lease->token,op,p,n,reply_op,out,out_n);
    irq_restore(lock);return result;
#else
    return population_wire_dispatch(lease->token,op,p,n,reply_op,out,out_n);
#endif
}
static int population_frame_init(CydEndpoint *endpoint,PopFrameLease *lease,uint8_t source){
    return cyd_endpoint_init_typed_candidate(endpoint,POP_CANDIDATE_PROFILE,source,lease,
        population_frame_open,population_frame_close,population_frame_dispatch);
}
#endif
/* The FM-1 panel presents audio-owned facts, not desired controls or historical
 * event identity. Only changes to visible fields can trigger an LCD redraw. */
typedef struct {
    uint32_t pending;
    uint8_t mode,owner,pitch,rate,full_seen;
} PopPanelAudio;
static PopPanelAudio population_panel_view(const PopAppliedReceipt *r,uint32_t lost){
    uint8_t mode=r->muted?0u:!r->active?1u:r->active_origin?3u:2u;
    return (PopPanelAudio){r->pending,mode,mode>=2u?r->owner:0u,
        r->controls.pitch,r->controls.rate,lost!=0u};
}
static int population_panel_equal(PopPanelAudio a,PopPanelAudio b){
    return a.pending==b.pending&&a.mode==b.mode&&a.owner==b.owner&&
        a.pitch==b.pitch&&a.rate==b.rate&&a.full_seen==b.full_seen;
}
static void population_panel_copy(char dst[16],const char *src){
    for(unsigned i=0;i<15u;i++){dst[i]=src[i];if(!dst[i])return;}
    dst[15]=0;
}
static void population_panel_digits(char *out,unsigned n){
    out[0]=(char)('0'+n/100u);out[1]=(char)('0'+n/10u%10u);out[2]=(char)('0'+n%10u);
}
static void population_panel_lines(PopPanelAudio v,char status[16],char metrics[16]){
    population_panel_copy(status,v.mode==0u?"AUDIO MUTED":v.mode==1u?"AUDIO IDLE":
        v.mode==2u?"FM1 NOTE 000":"EXT NOTE 000");
    if(v.mode>=2u)population_panel_digits(status+9,v.owner);
    population_panel_copy(metrics,"P000 R000% Q0/4");
    population_panel_digits(metrics+1,v.pitch);population_panel_digits(metrics+6,v.rate);
    metrics[12]=v.pending<=CAP?(char)('0'+v.pending):'?';
}
#ifdef POP_HERALD
/* Foreground panel PLAY admission is not an audio-start receipt. */
enum { POP_PLAY_NONE=4 };
static const char *population_panel_play_line(unsigned result){
    switch(result){
    case POP_QUEUED:return "PLAY: QUEUED";
    case POP_SUPPRESSED:return "PLAY: SUPPRESSED";
    case POP_BUSY:return "PLAY: BUSY";
    case POP_REFUSED:return "PLAY: REFUSED";
    default:return "";
    }
}
#endif
static unsigned adjust(unsigned x,int32_t d,unsigned hi){
    int32_t n=(int32_t)x+d;return n<0?0u:n>(int32_t)hi?hi:(unsigned)n;
}
#ifdef POP_TYPED_USB_CANDIDATE
/* Reuse the reviewed first-pair foreground USB packet route. This opt-in
 * evaluator has no physical source tag or production registry activation. */
static CydEndpoint population_usb_endpoint;
static PopFrameLease population_usb_lease;
static uint8_t population_usb_reply[CYD_ENDPOINT_MAX_FRAME];
static size_t population_usb_reply_size;
static int population_usb_send(const uint8_t *data,size_t length){
    uint32_t packets=(uint32_t)((length+2u)/3u),at=0;
    uint32_t lock=irq_save();
    if(!pop_tx_current()||sx_open||so_w-so_r+packets>SXQ){
        irq_restore(lock);return 0;
    }
    uint32_t write=so_w;
    sx_busy=1;
    while(at<length){
        uint32_t k=(uint32_t)length-at;if(k>3u)k=3u;
        uint32_t cin=k==3u&&at+3u<length?4u:k==3u?7u:4u+k;
        sx_out_q[write%SXQ]=cin|((uint32_t)data[at]<<8)|
            (k>1u?(uint32_t)data[at+1]<<16:0u)|(k>2u?(uint32_t)data[at+2]<<24:0u);
        write++;at+=k;
    }
    RING_PUBLISH();so_w=write;
    sx_busy=0;irq_restore(lock);return 1;
}
/* Foreground only; never invoke endpoint callbacks from a locked region.
 * A new reset after the snapshot cannot authorize old replies: send checks
 * the sampled generation again under IRQ exclusion. */
static int population_usb_sync(void){
    uint32_t lock=irq_save();
    uint32_t reset=*(volatile uint32_t *)&usb.resets, config=cyd_config_epoch;
    int changed=reset!=pop_tx_reset_epoch||config!=pop_tx_config_epoch||!usb.config;
    pop_tx_reset_epoch=reset;pop_tx_config_epoch=config;
    irq_restore(lock);
    if(changed){cyd_endpoint_disconnect(&population_usb_endpoint);population_usb_reply_size=0;}
    return pop_tx_current();
}
static void population_usb_service(void){
    const uint8_t *body;uint32_t length;
    uint8_t message[CYD_ENDPOINT_MAX_FRAME];size_t message_size=0;
    if(!population_usb_sync())return;
    uint32_t session=population_usb_endpoint.session;
    cyd_endpoint_tick(&population_usb_endpoint,fm1_ms);
    if(session&&!population_usb_endpoint.session)population_usb_reply_size=0;
    if(population_usb_reply_size){
        if(!population_usb_send(population_usb_reply,population_usb_reply_size))return;
        population_usb_reply_size=0;
    }
    uint32_t lock=irq_save();
    if(ota_frame_get(&body,&length)&&length>=3u&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y'){
        if(!legacy_rx_current())ota_frame_done();
        else if(pop_tx_current()){
            if(length<=CYD_ENDPOINT_MAX_FRAME-2u){
                message[0]=0xf0;
                for(uint32_t i=0;i<length;i++)message[i+1]=body[i];
                message[length+1]=0xf7;message_size=length+2u;
            }else population_usb_endpoint.rejected++;
            ota_frame_done();
        }
        /* Current-generation frame received after our snapshot remains
         * owned by the assembler for next service; foreign OTA untouched. */
    }
    irq_restore(lock);
    if(message_size&&pop_tx_current())
        cyd_endpoint_receive(&population_usb_endpoint,message,message_size,fm1_ms,
            population_usb_reply,&population_usb_reply_size);
    if(!population_usb_sync())return;
    if(population_usb_reply_size&&population_usb_send(population_usb_reply,population_usb_reply_size))
        population_usb_reply_size=0;
}
#endif
static void app_main(void){
    uint32_t prior=0,shown_selection=~0u;slots[0]=wanted;slots[1]=wanted;
    PopPanelAudio shown_audio={0};int have_audio=0;
#ifdef POP_HERALD
    sh_init(&context);
    unsigned play_result=POP_PLAY_NONE,shown_play=POP_PLAY_NONE;
#endif
#ifdef POP_TYPED_USB_CANDIDATE
    (void)population_frame_init(&population_usb_endpoint,&population_usb_lease,2);
#endif
    for(;;){
#ifdef POP_TYPED_USB_CANDIDATE
        population_usb_service();
#endif
        platform_poll();uint32_t released,buttons=fm1_input_edges(&released),keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();prior=keys;
        for(unsigned k=0;k<27;k++)if(down&(1u<<k)){
#ifdef POP_HERALD
            source=k%SH_SOURCES;kind=(k/SH_SOURCES)%SH_KIND_COUNT;
#endif
            trigger(48u+k);
        }
        uint8_t st,d1,d2;
        while(midi_get(&st,&d1,&d2)){
            unsigned t=st&0xf0u;
            if(t==0x90u&&d2){
#ifdef POP_HERALD
                source=d1%SH_SOURCES;kind=(d1/SH_SOURCES)%SH_KIND_COUNT;
#endif
                trigger(d1);
            }else if(t==0xb0u&&(d1==120||d1==123))panic_now();
            else if(t==0xb0u&&d1>=16&&d1<=22){
                if(d2>127u)continue;
#ifdef POP_HERALD
                if(d1==22u)certainty=d2%4u;
                else
#endif
                {
                    /* Keep the legacy MIDI CC assignment separate from
                     * candidate companion profile registration. */
                    static const unsigned ids[]={POP_IDENTITY,POP_FORMANT,POP_RATE,POP_BREATH,POP_EFFORT,POP_ROUGHNESS,POP_PITCH};
                    unsigned id=ids[d1-16u],native;
                    if(!pop_chimera_midi7_value(id,d2,&native)||
                       !pop_chimera_parameter(&wanted.controls,id,native))continue;
                }
                wanted.version++;publish();
            }else if(t==0xc0u){
#ifdef POP_HERALD
                style=d1%SH_STYLE_COUNT;
#else
                bank=d1%4u;
#endif
            }
        }
        int32_t a=fm1_enc_take(ENC_KNOB1),b=fm1_enc_take(ENC_KNOB2),c=fm1_enc_take(ENC_KNOB3);
#ifdef POP_HERALD
        if(a)urgency=adjust(urgency,a,3);
        if(b)certainty=adjust(certainty,b,3);
        if(c){wanted.controls.rate=(uint8_t)(50u+adjust(wanted.controls.rate-50u,c,150));wanted.version++;publish();}
        if(buttons&(1u<<BTN_SEL))source=(source+1u)%SH_SOURCES;
        if(buttons&(1u<<BTN_GLO))style=(style+1u)%SH_STYLE_COUNT;
#else
        if(a||b||c){wanted.controls.identity=(uint8_t)adjust(wanted.controls.identity,a*2,255);wanted.controls.formant=(uint8_t)adjust(wanted.controls.formant,b*2,255);wanted.controls.rate=(uint8_t)(50u+adjust(wanted.controls.rate-50u,c,150));wanted.version++;publish();}
        if(buttons&(1u<<BTN_SEL))bank=(bank+1u)%4u;
        if(buttons&(1u<<BTN_GLO)){wanted.controls.breath=(uint8_t)(wanted.controls.breath>100?0:220);wanted.controls.roughness=(uint8_t)(wanted.controls.breath?90:0);wanted.version++;publish();}
#endif
        if(buttons&(1u<<BTN_PLAY)){
#ifdef POP_HERALD
            play_result=trigger(wanted.controls.pitch);
#else
            (void)trigger(wanted.controls.pitch);
#endif
        }
        if(buttons&(1u<<BTN_HOME)){
            panic_now();
#ifdef POP_HERALD
            play_result=POP_PLAY_NONE;
#endif
        }
        PopAppliedReceipt observation;
        if(!read_audio_receipt(&observation))continue;
        PopPanelAudio view=population_panel_view(&observation,overflow);
#ifdef POP_HERALD
        uint32_t selection=source|(kind<<2)|(urgency<<5)|(certainty<<7)|(style<<9);
#else
        uint32_t selection=bank;
#endif
        if(!have_audio){
            draw_text_box(0,8,240,&FONT_L,APP_NAME,C_WHITE,1);
#ifdef POP_HERALD
            draw_text_box(0,165,240,&FONT_S,"K1 URG K2 CERT K3 RATE",C_WHITE,1);
#else
            draw_text_box(0,165,240,&FONT_S,"K1 MORPH K2 FORMANT K3 RATE",C_WHITE,1);
#endif
        }
        if(selection!=shown_selection){
#ifdef POP_HERALD
            static const char *const sources[]={"ATLAS","EMBER","ECHO","IRIS"};
            static const char *const kinds[]={"SIGNAL","CHANGE","CONFLICT","ACK","CANCEL"};
            static const char *const styles[]={"SPEAK","SING","RHYTHM","WHISPER","ABSTRACT"};
            static const char *const cert[]={"UNKNOWN","UNCERTAIN","PROBABLE","CONFIRMED"};
            char certainty_line[16]={'U',(char)('0'+urgency),' '};
            for(unsigned i=0;i<12u&&cert[certainty][i];i++)certainty_line[i+3u]=cert[certainty][i];
            draw_text_box(0,45,240,&FONT_S,sources[source],C_WHITE,1);
            draw_text_box(0,70,240,&FONT_S,kinds[kind],C_WHITE,1);
            draw_text_box(0,95,240,&FONT_S,styles[style],C_WHITE,1);
            draw_text_box(0,120,240,&FONT_S,certainty_line,C_WHITE,1);
#else
            draw_text_box(0,45,240,&FONT_S,population_panel_bank_line(bank,0),C_WHITE,1);
            /* The phoneme bank needs two complete rows; erase the second
             * row when leaving it, without changing the spoken phrase. */
            if(bank==1u||shown_selection==1u)
                draw_text_box(0,65,240,&FONT_S,population_panel_bank_line(bank,1),C_WHITE,1);
            draw_text_box(0,95,240,&FONT_S,"CARRIER < IDENTITY > HARMONIC",C_WHITE,1);
#endif
            shown_selection=selection;
        }
        if(!have_audio||!population_panel_equal(view,shown_audio)){
            char status[16],metrics[16];
            population_panel_lines(view,status,metrics);
            if(!have_audio||view.mode!=shown_audio.mode||view.owner!=shown_audio.owner)
                draw_text_box(0,140,240,&FONT_S,status,C_WHITE,1);
            if(!have_audio||view.pitch!=shown_audio.pitch||view.rate!=shown_audio.rate||view.pending!=shown_audio.pending)
                draw_text_box(0,185,240,&FONT_S,metrics,C_WHITE,1);
            if(!have_audio||view.full_seen!=shown_audio.full_seen)
                draw_text_box(0,205,240,&FONT_S,view.full_seen?"FULL SEEN / HOME":"PLAY / HOME PANIC",C_WHITE,1);
            shown_audio=view;have_audio=1;
        }
#ifdef POP_HERALD
        if(play_result!=shown_play){
            draw_text_box(0,222,240,&FONT_S,population_panel_play_line(play_result),C_WHITE,1);
            shown_play=play_result;
        }
#endif
    }
}
