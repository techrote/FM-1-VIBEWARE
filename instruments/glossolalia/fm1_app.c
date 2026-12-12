/* TTS-INSTRUMENTS-002: GLOSSOLALIA actual grammar on FM-1 target + CY1.
 * Planning occurs in main/control time; the audio callback only owns rendering. */
#define APP_NAME "GLOSSOLALIA"
#define CYD_ENDPOINT_SERVICE 1
#include "platform.c"
#include "../voxform/voxform.h"
#include "gloss.h"
#include "rate.h"
#include "cyd_endpoint.h"
#if BOARD_SMK37 || FS != 44100u || VF_RATE != 24000u
#error Wrong target audio contract
#endif

enum { GLOSS_EVENT_CAP=4 };
typedef struct {
    uint32_t version,panic_serial,panic_cutoff;
    uint8_t syllables,complexity,mutation,density,bpm,scale,seed,inventory,preset,root,panic;
} GlossCommand;
typedef struct { vf_plan plan; } GlossEvent;

static vf_synth voice;
static VwRate rate_state;
static GlossCommand desired={0,0,0,48,80,20,80,51,0,17,0,0,52,1};
static GlossCommand commands[2]={
    {0,0,0,48,80,20,80,51,0,17,0,0,52,1},
    {0,0,0,48,80,20,80,51,0,17,0,0,52,1}
};
static volatile uint32_t command_slot,applied_version;
static GlossEvent events[GLOSS_EVENT_CAP];
static volatile uint32_t event_read,event_write,event_overflow;
static uint32_t seen_panic_serial;
static CydState observations[2];
static volatile uint32_t observation_slot,observation_generation,telemetry_consumed;
static uint32_t telemetry_ack;
static CydEndpoint endpoint;
static uint8_t queued_reply[CYD_ENDPOINT_MAX_FRAME];
static size_t queued_size;
static volatile uint32_t target_audio_blocks,target_audio_max_ticks,target_reply_deferrals;
static char staged[VF_TEXT_MAX+1u];
static uint16_t staged_len;
static uint8_t staged_mode;

static gl_settings settings(const GlossCommand *c){
    gl_settings g;
    g.seed=0x6d2b79f5u*(uint32_t)(c->seed+1u);
    g.bpm=(uint16_t)(40u+((uint32_t)c->bpm*200u+63u)/127u);
    g.syllables=(uint8_t)(1u+((uint32_t)c->syllables*31u+63u)/127u);
    g.root_midi=c->root;g.mutation=(uint8_t)(c->mutation*2u);g.density=(uint8_t)(c->density*2u);
    g.complexity=(uint8_t)(c->complexity*2u);g.scale=(uint8_t)(((uint32_t)c->scale*3u+63u)/127u);
    g.inventory=(uint8_t)(((uint32_t)c->inventory*3u+63u)/127u);
    return g;
}
static void publish(void){unsigned next=(command_slot^1u)&1u;commands[next]=desired;RING_PUBLISH();command_slot=next;}
static uint32_t event_base(void){uint32_t r=event_read,f=desired.panic_cutoff;if((uint32_t)(f-r)<0x80000000u)r=f;return r;}
static int event_space(void){return event_write-event_base()<GLOSS_EVENT_CAP;}
static int event_push(const vf_plan *plan){
    uint32_t w=event_write,r=event_base();if(!vf_plan_valid(plan))return 0;
    if(w-r>=GLOSS_EVENT_CAP){event_overflow++;return 0;}events[w%GLOSS_EVENT_CAP].plan=*plan;RING_PUBLISH();event_write=w+1u;return 1;
}
static int plan_for(const GlossCommand *c,vf_plan *plan){
    gl_settings g=settings(c);
    if(c->preset==0u)return gl_generate(plan,&g)&&vf_plan_valid(plan);
    if(c->preset==1u)return gl_from_text(plan,"hello artificial language",&g)&&vf_plan_valid(plan);
    if(c->preset==2u)return gl_from_phonemes(plan,"M AE1 SH IY N SIL V OW K AH L",&g)&&vf_plan_valid(plan);
    return 0;
}
static void wake(void){desired.panic=0;desired.version++;publish();}
/* The foreground is the sole event producer; the audio consumer only frees slots. */
static int plan_local(GlossCommand next){
    vf_plan plan;if(!event_space()){event_overflow++;return 0;}
    if(!plan_for(&next,&plan))return 0;
    desired=next;wake();return event_push(&plan);
}
static void panic_now(void){staged_len=0;staged[0]=0;desired.panic_cutoff=event_write;desired.panic=1;desired.panic_serial++;desired.version++;publish();}
static void retire_prepanic(uint32_t floor){uint32_t r=event_read;if((uint32_t)(floor-r)<0x80000000u)event_read=floor;}

static int apply(void *ctx,uint8_t op,const uint8_t *p){
    (void)ctx;
    if(op==CYD_SET_PARAMETER){
        GlossCommand next=desired;vf_plan plan;int evolve=0;
        switch(p[0]){
        case 0:next.syllables=p[1];break;case 1:next.complexity=p[1];break;
        case 2:next.mutation=p[1];break;case 3:next.density=p[1];break;
        case 4:next.bpm=p[1];break;case 5:next.scale=p[1];break;
        case 6:next.seed=p[1];break;case 7:next.inventory=p[1];break;
        default:return 0;
        }
        if(p[0]==6u&&next.preset==0u&&!next.panic){
            if(!event_space()){event_overflow++;return 2;}
            if(!plan_for(&next,&plan))return 0;
            evolve=1;
        }
        desired=next;desired.version++;publish();
        if(evolve)return event_push(&plan)?1:2;
        return 1;
    }
    if(op==CYD_SET_PRESET){
        GlossCommand next=desired;vf_plan plan;if(p[0]>=3u)return 0;next.preset=p[0];
        if(!plan_for(&next,&plan))return 0;if(!event_space()){event_overflow++;return 2;}
        desired=next;wake();return event_push(&plan)?1:2;
    }
    if(op==CYD_NOTE){
        GlossCommand next=desired;vf_plan plan;next.root=p[0];
        if(p[1]){if(!plan_for(&next,&plan))return 0;if(!event_space()){event_overflow++;return 2;}}
        desired=next;desired.version++;publish();if(!p[1])return 1;
        desired.panic=0;desired.version++;publish();return event_push(&plan)?1:2;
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
        uint16_t total=(uint16_t)(p[1]|((uint16_t)p[2]<<7));gl_settings g=settings(&desired);vf_plan plan;int ok;
        if(p[0]!=staged_mode||total!=staged_len||!total)return 0;
        ok=staged_mode?gl_from_phonemes(&plan,staged,&g):gl_from_text(&plan,staged,&g);
        if(!ok||!vf_plan_valid(&plan))return 0;if(!event_space()){event_overflow++;return 2;}
        desired.preset=(uint8_t)(staged_mode?2u:1u);wake();
        if(!event_push(&plan))return 2;staged_len=0;staged[0]=0;return 1;
    }
    return 0;
}
static int read_state(void *ctx,CydState *out){
    (void)ctx;if(applied_version!=desired.version||event_read!=event_write)return 0;uint32_t before=observation_generation;RING_PUBLISH();unsigned slot=observation_slot;
    *out=observations[slot];RING_PUBLISH();uint32_t after=observation_generation;if(before!=after)return 0;telemetry_consumed=after;return 1;
}
static int16_t next_sample(void *ctx){int16_t v;vf_render((vf_synth *)ctx,&v,1);return v;}
static uint8_t meter(unsigned value,unsigned maximum){return (uint8_t)(value>=maximum?127u:value*127u/maximum);}

static void app_audio(int32_t *out,uint32_t n){
    uint32_t started=fm1_ticks();GlossCommand c=commands[command_slot];uint32_t peak=0;gl_settings g=settings(&c);
    if(telemetry_ack!=telemetry_consumed)telemetry_ack=telemetry_consumed;
    if(!voice.sample_rate){vf_init(&voice,VF_RATE,0x2468aceu);vw_rate_clear(&rate_state);}
    (void)vf_set_controls(&voice,g.root_midi,100,24u,128u,190u,220u);
    if(c.panic){vf_cancel(&voice);vw_rate_clear(&rate_state);seen_panic_serial=c.panic_serial;retire_prepanic(c.panic_cutoff);}
    else {if(seen_panic_serial!=c.panic_serial){vf_cancel(&voice);vw_rate_clear(&rate_state);seen_panic_serial=c.panic_serial;retire_prepanic(c.panic_cutoff);}
        if(event_read!=event_write){RING_PUBLISH();GlossEvent e=events[event_read%GLOSS_EVENT_CAP];event_read++;vf_cancel(&voice);vw_rate_clear(&rate_state);(void)vf_start(&voice,&e.plan);}}
    if(!c.panic)for(uint32_t i=0;i<n;i++){int32_t v=vw_rate_step(&rate_state,next_sample,&voice),m=v<0?-v:v;if((uint32_t)m>peak)peak=(uint32_t)m;out[2u*i]+=v;out[2u*i+1u]+=v;}
    CydState s={{0},c.preset,c.root,(uint8_t)(vf_busy(&voice)?1u:0u),{0},0,0};
    s.values[0]=c.syllables;s.values[1]=c.complexity;s.values[2]=c.mutation;s.values[3]=c.density;
    s.values[4]=c.bpm;s.values[5]=c.scale;s.values[6]=c.seed;s.values[7]=c.inventory;
    s.meters[0]=meter(voice.segment_index,VF_MAX_SEGMENTS);s.meters[1]=(uint8_t)(event_overflow>127u?127u:event_overflow);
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
    const uint8_t *body;uint32_t length,session=endpoint.session;if(!usb.config){cyd_endpoint_disconnect(&endpoint);queued_size=0;return;}
    cyd_endpoint_tick(&endpoint,fm1_ms);if(session&&!endpoint.session)queued_size=0;
    if(queued_size){if(!try_reply(queued_reply,queued_size)){target_reply_deferrals++;return;}queued_size=0;}
    if(ota_frame_get(&body,&length)&&length>=3&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y'){
        if(length<=CYD_ENDPOINT_MAX_FRAME-2u){uint8_t message[CYD_ENDPOINT_MAX_FRAME];message[0]=0xf0;for(uint32_t i=0;i<length;i++)message[i+1]=body[i];message[length+1]=0xf7;
            cyd_endpoint_receive(&endpoint,message,length+2u,fm1_ms,queued_reply,&queued_size);}else endpoint.rejected++;ota_frame_done();}
    if(!queued_size)queued_size=cyd_endpoint_reply(&endpoint,queued_reply);
    if(queued_size&&try_reply(queued_reply,queued_size))queued_size=0;else if(queued_size)target_reply_deferrals++;
}

static void app_main(void){
    uint32_t prior=0,shown=~0u;(void)cyd_endpoint_init_profile(&endpoint,CYD_GLOSSOLALIA,2,0,apply,read_state);desired.version++;publish();
    for(;;){
        companion_service();platform_poll();uint32_t released,buttons=fm1_input_edges(&released),keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();prior=keys;
        for(unsigned k=0;k<27;k++)if(down&(1u<<k)){GlossCommand next=desired;next.root=(uint8_t)(42u+k);(void)plan_local(next);}
        uint8_t mst,md1,md2;while(midi_get(&mst,&md1,&md2)){unsigned type=mst&0xf0u;
            if(type==0x90u&&md2){GlossCommand next=desired;next.root=md1<36u?36u:md1>84u?84u:md1;(void)plan_local(next);}
            else if(type==0xb0u&&(md1==120u||md1==123u))panic_now();
            else if(type==0xb0u&&md1>=16u&&md1<=23u){const uint8_t p[2]={(uint8_t)(md1-16u),md2};(void)apply(0,CYD_SET_PARAMETER,p);}
            else if(type==0xc0u){const uint8_t p[2]={(uint8_t)(md1%3u),0};(void)apply(0,CYD_SET_PRESET,p);}
        }
        int32_t d=fm1_enc_take(ENC_KNOB1);if(d){int32_t x=(int32_t)desired.mutation+d;desired.mutation=(uint8_t)(x<0?0:x>127?127:x);desired.version++;publish();}
        d=fm1_enc_take(ENC_KNOB2);if(d){int32_t x=(int32_t)desired.complexity+d;desired.complexity=(uint8_t)(x<0?0:x>127?127:x);desired.version++;publish();}
        d=fm1_enc_take(ENC_KNOB3);if(d){int32_t x=(int32_t)desired.seed+d;const uint8_t p[2]={6,(uint8_t)(x<0?0:x>127?127:x)};(void)apply(0,CYD_SET_PARAMETER,p);}
        if(buttons&(1u<<BTN_SEL)){desired.preset=(uint8_t)((desired.preset+1u)%3u);desired.version++;publish();}
        if(buttons&(1u<<BTN_GLO)){static const uint8_t inv_code[4]={0,42,85,127};unsigned inv=((uint32_t)desired.inventory*3u+63u)/127u;GlossCommand next=desired;next.inventory=inv_code[(inv+1u)&3u];(void)plan_local(next);}
        if(buttons&(1u<<BTN_PLAY)){(void)plan_local(desired);}
        if(buttons&(1u<<BTN_HOME))panic_now();
        uint32_t display=desired.preset|((uint32_t)desired.panic<<4)|((event_overflow&127u)<<8);
        if(display!=shown){draw_text_box(0,10,240,&FONT_L,"GLOSSOLALIA",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,desired.preset==0?"GENERATIVE":desired.preset==1?"TEXT-DERIVED":"PHONETIC",C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,desired.panic?"MUTED":"GRAMMAR ACTIVE",C_WHITE,1);draw_text_box(0,144,240,&FONT_S,"NOTE ROOT / PLAY REGENERATE",C_WHITE,1);
            draw_text_box(0,178,240,&FONT_S,"K1 MUT K2 CPLX K3 SEED+EVOLVE",C_WHITE,1);draw_text_box(0,204,240,&FONT_S,event_overflow?"QUEUE FULL SEEN":"CY1 TEXT/PHONETIC READY",C_WHITE,1);shown=display;}
    }
}
