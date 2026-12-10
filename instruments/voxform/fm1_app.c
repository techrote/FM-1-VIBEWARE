/* TTS-INSTRUMENTS-002: VOXFORM bounded FM-1 target + CY1 speech endpoint.
 * Emulator-qualified target candidate only; not an installable firmware image. */
#define APP_NAME "VOXFORM"
#define CYD_ENDPOINT_SERVICE 1
#include "platform.c"
#include "voxform.h"
#include "rate.h"
#include "cyd_endpoint.h"
#if BOARD_SMK37 || FS != 44100u || VF_RATE != 24000u
#error Wrong target audio contract
#endif

enum { VOX_EVENT_CAP=4, EV_PHONEME=1, EV_PLAN=2 };
typedef struct {
    uint32_t version,panic_serial,panic_cutoff;
    uint8_t phoneme,midi,rate,morph,whisper,tilt,articulation,preset,panic,repeat;
} VoxCommand;
typedef struct { uint8_t type,phoneme,stress; vf_plan plan; } VoxEvent;

static vf_synth vox;
static VwRate rate_state;
static VoxCommand desired={0,0,0,VF_PH_AA,57,100,128,0,170,190,0,1,0};
static VoxCommand commands[2]={
    {0,0,0,VF_PH_AA,57,100,128,0,170,190,0,1,0},
    {0,0,0,VF_PH_AA,57,100,128,0,170,190,0,1,0}
};
static volatile uint32_t command_slot,applied_version;
static VoxEvent events[VOX_EVENT_CAP];
static volatile uint32_t event_read,event_write,event_overflow;
static uint32_t seen_panic_serial;
static CydState observations[2];
static volatile uint32_t observation_slot,observation_generation,telemetry_consumed;
static uint32_t telemetry_ack;
static uint8_t active_phrase_event;
static CydEndpoint endpoint;
static uint8_t queued_reply[CYD_ENDPOINT_MAX_FRAME];
static size_t queued_size;
static volatile uint32_t target_audio_blocks,target_audio_max_ticks,target_reply_deferrals;
static char staged[VF_TEXT_MAX+1u];
static uint16_t staged_len;
static uint8_t staged_mode;

static const char *const phrase_bank[4]={
    "hello machine voice",
    "formant vocal instrument",
    "artificial language signal",
    "cyber sand speech synth"
};

static void publish(void){
    unsigned next=(command_slot^1u)&1u;commands[next]=desired;
    RING_PUBLISH();command_slot=next;
}
static uint32_t event_base(void){uint32_t r=event_read,f=desired.panic_cutoff;if((uint32_t)(f-r)<0x80000000u)r=f;return r;}
static int event_space(void){return event_write-event_base()<VOX_EVENT_CAP;}
static int event_push(const VoxEvent *event){
    uint32_t w=event_write,r=event_base();
    if(w-r>=VOX_EVENT_CAP){event_overflow++;return 0;}
    events[w%VOX_EVENT_CAP]=*event;RING_PUBLISH();event_write=w+1u;return 1;
}
static int queue_phoneme(uint8_t phoneme,uint8_t stress){
    VoxEvent e; if(phoneme>=VF_PH_COUNT||stress>2u)return 0;
    e.type=EV_PHONEME;e.phoneme=phoneme;e.stress=stress;vf_plan_clear(&e.plan);
    return event_push(&e);
}
static int queue_plan(const vf_plan *plan){
    VoxEvent e;if(!vf_plan_valid(plan))return 0;
    e.type=EV_PLAN;e.phoneme=0;e.stress=0;e.plan=*plan;return event_push(&e);
}
static void wake(void){desired.panic=0;desired.version++;publish();}
static int play_bank(void){
    vf_plan plan;
    if(!event_space()){event_overflow++;return 0;}
    if(desired.preset>=4u||vf_plan_text(&plan,phrase_bank[desired.preset])!=0||!vf_plan_valid(&plan))return 0;
    wake();return queue_plan(&plan);
}
static void panic_now(void){staged_len=0;staged[0]=0;desired.panic_cutoff=event_write;desired.panic=1;desired.panic_serial++;desired.version++;publish();}
static void retire_prepanic(uint32_t floor){uint32_t r=event_read;if((uint32_t)(floor-r)<0x80000000u)event_read=floor;}

static int apply(void *ctx,uint8_t op,const uint8_t *p){
    (void)ctx;
    if(op==CYD_SET_PARAMETER){
        switch(p[0]){
        case 0: desired.morph=(uint8_t)(p[1]*2u);break;
        case 1: desired.articulation=(uint8_t)(p[1]*2u);break;
        case 2: desired.rate=(uint8_t)(50u+((uint32_t)p[1]*150u+63u)/127u);break;
        case 3: desired.whisper=(uint8_t)(p[1]*2u);break;
        case 4: desired.tilt=(uint8_t)(p[1]*2u);break;
        default:return 0;
        }
        desired.version++;publish();return 1;
    }
    if(op==CYD_SET_PRESET){
        vf_plan plan;
        if(p[0]>=4u||vf_plan_text(&plan,phrase_bank[p[0]])<0||!vf_plan_valid(&plan))return 0;
        if(!event_space()){event_overflow++;return 2;}
        desired.preset=p[0];wake();return queue_plan(&plan)?1:2;
    }
    if(op==CYD_NOTE){
        uint8_t midi=p[0],phoneme=(uint8_t)((p[0]-36u)%VF_PH_COUNT);
        if(p[1]&&!event_space()){event_overflow++;return 2;}
        desired.midi=midi;desired.phoneme=phoneme;desired.version++;publish();
        if(!p[1])return 1;desired.panic=0;desired.version++;publish();
        return queue_phoneme(phoneme,1)?1:2;
    }
    if(op==CYD_PANIC){panic_now();return 1;}
    if(op==CYD_TEXT_CHUNK){
        uint16_t offset=(uint16_t)(p[1]|((uint16_t)p[2]<<7));unsigned count=p[3];
        if(p[0]>1u||!count||count>43u||offset>VF_TEXT_MAX||offset+count>VF_TEXT_MAX)return 0;
        for(unsigned i=0;i<count;i++){uint8_t ch=p[4+i];if(ch<32u||ch>126u)return 0;}
        if(offset==0u){staged_len=0;staged_mode=p[0];}
        if(p[0]!=staged_mode||offset!=staged_len)return 0;
        for(unsigned i=0;i<count;i++)staged[staged_len++]=(char)p[4+i];
        staged[staged_len]=0;return 1;
    }
    if(op==CYD_TEXT_COMMIT){
        uint16_t total=(uint16_t)(p[1]|((uint16_t)p[2]<<7));vf_plan plan;int status;
        if(p[0]!=staged_mode||total!=staged_len||!total)return 0;
        status=staged_mode?vf_plan_phonemes(&plan,staged):vf_plan_text(&plan,staged);
        if(status!=0||!vf_plan_valid(&plan))return 0;
        if(!event_space()){event_overflow++;return 2;}
        wake();if(!queue_plan(&plan))return 2;staged_len=0;staged[0]=0;return 1;
    }
    return 0;
}
static int read_state(void *ctx,CydState *out){
    (void)ctx;if(applied_version!=desired.version||event_read!=event_write)return 0;
    uint32_t before=observation_generation;RING_PUBLISH();unsigned slot=observation_slot;
    *out=observations[slot];RING_PUBLISH();uint32_t after=observation_generation;
    if(before!=after)return 0;telemetry_consumed=after;return 1;
}
static int16_t next_sample(void *ctx){int16_t v;vf_render((vf_synth *)ctx,&v,1);return v;}
static uint8_t meter(unsigned value,unsigned maximum){return (uint8_t)(value>=maximum?127u:value*127u/maximum);}

static void app_audio(int32_t *out,uint32_t n){
    uint32_t started=fm1_ticks();VoxCommand c=commands[command_slot];uint32_t peak=0;
    if(telemetry_ack!=telemetry_consumed){telemetry_ack=telemetry_consumed;}
    if(!vox.sample_rate){vf_init(&vox,VF_RATE,0x13579bdu);vw_rate_clear(&rate_state);}
    (void)vf_set_controls(&vox,c.midi,c.rate,c.whisper,c.morph,c.tilt,c.articulation);
    (void)vf_set_repeat(&vox,active_phrase_event?c.repeat:0u);
    if(c.panic){
        active_phrase_event=0;vf_cancel(&vox);vw_rate_clear(&rate_state);seen_panic_serial=c.panic_serial;retire_prepanic(c.panic_cutoff);
    } else {
        if(seen_panic_serial!=c.panic_serial){vf_cancel(&vox);vw_rate_clear(&rate_state);seen_panic_serial=c.panic_serial;retire_prepanic(c.panic_cutoff);}
        if(event_read!=event_write){
        RING_PUBLISH();VoxEvent e=events[event_read%VOX_EVENT_CAP];event_read++;
        vf_cancel(&vox);vw_rate_clear(&rate_state);
        if(e.type==EV_PLAN){active_phrase_event=1;(void)vf_set_repeat(&vox,c.repeat);(void)vf_start(&vox,&e.plan);}
        else if(e.type==EV_PHONEME){active_phrase_event=0;(void)vf_set_repeat(&vox,0);(void)vf_trigger_phoneme(&vox,(vf_phoneme)e.phoneme,e.stress);}
        }
    }
    if(!c.panic)for(uint32_t i=0;i<n;i++){
        int32_t v=vw_rate_step(&rate_state,next_sample,&vox),m=v<0?-v:v;
        if((uint32_t)m>peak)peak=(uint32_t)m;out[2u*i]+=v;out[2u*i+1u]+=v;
    }
    CydState s={{0},c.preset,c.midi,(uint8_t)(vf_busy(&vox)?1u:0u),{0},0,0};
    s.values[0]=(uint8_t)(c.morph>>1);s.values[1]=(uint8_t)(c.articulation>>1);
    s.values[2]=(uint8_t)((((uint32_t)c.rate-50u)*127u+75u)/150u);s.values[3]=(uint8_t)(c.whisper>>1);s.values[4]=(uint8_t)(c.tilt>>1);
    s.meters[0]=meter(vox.segment_index,VF_MAX_SEGMENTS);s.meters[1]=(uint8_t)(event_overflow>127u?127u:event_overflow);
    s.output_peak=meter(peak,32768u);s.revision=(uint16_t)(c.version&16383u);
    unsigned next=(observation_slot^1u)&1u;observations[next]=s;RING_PUBLISH();observation_slot=next;observation_generation++;applied_version=c.version;
    uint32_t elapsed=fm1_ticks()-started;if(elapsed>target_audio_max_ticks)target_audio_max_ticks=elapsed;target_audio_blocks++;
}

static int try_reply(const uint8_t *data,size_t length){
    uint32_t packets=(uint32_t)((length+2u)/3u),at=0;if(!usb.config||sx_open||so_w-so_r+packets>SXQ)return 0;sx_busy=1;
    while(at<length){uint32_t k=(uint32_t)length-at;if(k>3u)k=3u;uint32_t cin=k==3u&&at+3u<length?4u:k==3u?7u:4u+k;
        sx_out_q[so_w%SXQ]=cin|((uint32_t)data[at]<<8)|(k>1u?(uint32_t)data[at+1]<<16:0u)|(k>2u?(uint32_t)data[at+2]<<24:0u);RING_PUBLISH();so_w++;at+=k;}
    sx_busy=0;return 1;
}
static void companion_service(void){
    const uint8_t *body;uint32_t length,session=endpoint.session;
    if(!usb.config){cyd_endpoint_disconnect(&endpoint);queued_size=0;return;}
    cyd_endpoint_tick(&endpoint,fm1_ms);if(session&&!endpoint.session)queued_size=0;
    if(queued_size){if(!try_reply(queued_reply,queued_size)){target_reply_deferrals++;return;}queued_size=0;}
    if(ota_frame_get(&body,&length)&&length>=3&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y'){
        if(length<=CYD_ENDPOINT_MAX_FRAME-2u){uint8_t message[CYD_ENDPOINT_MAX_FRAME];message[0]=0xf0;for(uint32_t i=0;i<length;i++)message[i+1]=body[i];message[length+1]=0xf7;
            cyd_endpoint_receive(&endpoint,message,length+2u,fm1_ms,queued_reply,&queued_size);}else endpoint.rejected++;ota_frame_done();}
    if(!queued_size)queued_size=cyd_endpoint_reply(&endpoint,queued_reply);
    if(queued_size&&try_reply(queued_reply,queued_size))queued_size=0;else if(queued_size)target_reply_deferrals++;
}

static void app_main(void){
    static const uint8_t key_phoneme[27]={VF_PH_AA,VF_PH_AE,VF_PH_AH,VF_PH_EH,VF_PH_IH,VF_PH_IY,VF_PH_AO,VF_PH_UH,VF_PH_UW,VF_PH_OW,VF_PH_M,VF_PH_N,VF_PH_L,VF_PH_R,VF_PH_W,VF_PH_Y,VF_PH_V,VF_PH_Z,VF_PH_B,VF_PH_D,VF_PH_G,VF_PH_J,VF_PH_S,VF_PH_SH,VF_PH_F,VF_PH_TH,VF_PH_CH};
    uint32_t prior=0,shown=~0u;(void)cyd_endpoint_init_profile(&endpoint,CYD_VOXFORM,2,0,apply,read_state);desired.version++;publish();
    for(;;){
        companion_service();platform_poll();uint32_t released,buttons=fm1_input_edges(&released),keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();prior=keys;
        for(unsigned k=0;k<27;k++)if(down&(1u<<k)){if(!event_space()){event_overflow++;continue;}desired.phoneme=key_phoneme[k];desired.midi=(uint8_t)(48u+k);wake();(void)queue_phoneme(desired.phoneme,1);}
        uint8_t mst,md1,md2;while(midi_get(&mst,&md1,&md2)){unsigned type=mst&0xf0u;
            if(type==0x90u&&md2){if(!event_space()){event_overflow++;continue;}desired.midi=md1<36u?36u:md1>84u?84u:md1;desired.phoneme=(uint8_t)((desired.midi-36u)%VF_PH_COUNT);wake();(void)queue_phoneme(desired.phoneme,1);}
            else if(type==0xb0u&&(md1==120u||md1==123u))panic_now();
            else if(type==0xb0u&&md1>=16u&&md1<=20u){const uint8_t p[2]={(uint8_t)(md1-16u),md2};(void)apply(0,CYD_SET_PARAMETER,p);}
            else if(type==0xc0u){const uint8_t p[2]={(uint8_t)(md1%4u),0};(void)apply(0,CYD_SET_PRESET,p);}
        }
        int32_t d=fm1_enc_take(ENC_KNOB1);if(d){int32_t x=(int32_t)desired.morph+d*2;desired.morph=(uint8_t)(x<0?0:x>255?255:x);desired.version++;publish();}
        d=fm1_enc_take(ENC_KNOB2);if(d){int32_t x=(int32_t)desired.whisper+d*2;desired.whisper=(uint8_t)(x<0?0:x>255?255:x);desired.version++;publish();}
        d=fm1_enc_take(ENC_KNOB3);if(d){int32_t x=(int32_t)desired.rate+d;desired.rate=(uint8_t)(x<50?50:x>200?200:x);desired.version++;publish();}
        if(buttons&(1u<<BTN_SEL)){desired.preset=(uint8_t)((desired.preset+1u)%4u);desired.version++;publish();}
        if(buttons&(1u<<BTN_GLO)){desired.repeat^=1u;desired.version++;publish();}
        if(buttons&(1u<<BTN_PLAY))(void)play_bank();
        if(buttons&(1u<<BTN_HOME))panic_now();
        uint32_t display=desired.preset|((uint32_t)desired.panic<<4)|((uint32_t)desired.repeat<<5)|((event_overflow&127u)<<8);
        if(display!=shown){draw_text_box(0,10,240,&FONT_L,"VOXFORM",C_WHITE,1);draw_text_box(0,58,240,&FONT_S,phrase_bank[desired.preset],C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,desired.panic?"MUTED":"VOICE ACTIVE",C_WHITE,1);draw_text_box(0,144,240,&FONT_S,"KEY/MIDI PHONEMES - PLAY BANK",C_WHITE,1);
            draw_text_box(0,178,240,&FONT_S,"K1 MORPH K2 WHISPER K3 RATE",C_WHITE,1);draw_text_box(0,204,240,&FONT_S,event_overflow?"QUEUE FULL SEEN":desired.repeat?"GLO REPEAT ON / CY1 READY":"GLO REPEAT OFF / CY1 READY",C_WHITE,1);shown=display;}
    }
}
