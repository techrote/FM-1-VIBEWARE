/* Original VIBEWARE local semantic endpoint, version 1. NOT a CY1 wire codec.
 * Single foreground producer; audio consumer may only free queue capacity.
 * Admission is not an audio-applied receipt. No instrument IDs/opcodes assigned. */
#ifndef VW_POPULATION_ENDPOINT_H
#define VW_POPULATION_ENDPOINT_H
#include "../../instruments/tts_population/population.h"

enum { POP_ENDPOINT_VERSION=1 };
typedef enum { POP_REFUSED=0, POP_QUEUED, POP_SUPPRESSED, POP_BUSY } PopAdmission;
typedef int (*PopQueue)(void *, const vf_plan *, CvControls, uint8_t, ShEvent);

/* Native units, not MIDI 7-bit values. Failed updates leave controls unchanged. */
enum { POP_IDENTITY, POP_FORMANT, POP_RATE, POP_BREATH, POP_EFFORT, POP_ROUGHNESS, POP_PITCH };
static inline int pop_chimera_parameter(CvControls *c, unsigned id, unsigned value) {
    if(!c||value>255u)return 0;
    switch(id){
    case POP_IDENTITY:c->identity=(uint8_t)value;break;
    case POP_FORMANT:c->formant=(uint8_t)value;break;
    case POP_RATE:if(value<50u||value>200u)return 0;c->rate=(uint8_t)value;break;
    case POP_BREATH:c->breath=(uint8_t)value;break;
    case POP_EFFORT:c->effort=(uint8_t)value;break;
    case POP_ROUGHNESS:c->roughness=(uint8_t)value;break;
    case POP_PITCH:if(value<36u||value>84u)return 0;c->pitch=(uint8_t)value;break;
    default:return 0;
    }
    return 1;
}

/* Reuse legacy MIDI scaling for a candidate 7-bit companion binding. Native
 * parameter selectors are NOT registered wire IDs. A 7-bit control spans
 * 0..254 for byte controls; exact native 255 remains available separately. */
static inline int pop_chimera_midi7_value(unsigned id,unsigned value,unsigned *native){
    if(!native||value>127u)return 0;
    unsigned mapped;
    switch(id){
    case POP_IDENTITY:case POP_FORMANT:case POP_BREATH:case POP_EFFORT:case POP_ROUGHNESS:
        mapped=value*2u;break;
    case POP_RATE:mapped=50u+value*150u/127u;break;
    case POP_PITCH:mapped=36u+value*48u/127u;break;
    default:return 0;
    }
    *native=mapped;return 1;
}

/* Foreground-only length-delimited text planning. The output is scratch storage
 * and may be modified on parser refusal; never publish it unless this returns 1.
 * Modes are local selectors, not wire IDs. Reject NUL and non-printable ASCII
 * before calling the existing NUL-terminated parsers. */
enum { POP_TEXT_ASCII, POP_TEXT_PHONEMES };
static inline int pop_chimera_plan_bytes(vf_plan *out,unsigned mode,
        const char *bytes,size_t length){
    if(!out||!bytes||!length||length>VF_TEXT_MAX||mode>POP_TEXT_PHONEMES)return 0;
    char input[VF_TEXT_MAX+1u];
    for(size_t i=0;i<length;i++){
        unsigned char b=(unsigned char)bytes[i];
        if(b<32u||b>126u)return 0;
        input[i]=(char)b;
    }
    input[length]=0;
    int result=mode==POP_TEXT_ASCII?vf_plan_text(out,input):vf_plan_phonemes(out,input);
    return result==0&&!out->truncated&&vf_plan_valid(out);
}

/* Explicit-length foreground policy construction. Local selectors, not wire
 * IDs. The caller owns scratch until synchronous admission returns. */
enum { POP_HERALD_DEFAULT, POP_HERALD_RULE, POP_HERALD_PHONEMES };
static inline int pop_herald_policy_bytes(ShPolicy *out,char scratch[VF_TEXT_MAX+1u],
        unsigned style,unsigned pitch,unsigned rate,unsigned mode,
        const char *bytes,size_t length){
    if(!out||!scratch||style>=SH_STYLE_COUNT||pitch<36u||pitch>84u||
       rate<50u||rate>200u||mode>POP_HERALD_PHONEMES)return 0;
    ShPolicy trial={(uint8_t)style,(uint8_t)pitch,(uint8_t)rate,0,0};
    if(mode==POP_HERALD_DEFAULT){
        if(length)return 0;
    }else{
        if(!bytes||!length||length>VF_TEXT_MAX)return 0;
        /* The core's rule scan includes its terminating NUL. Abstract style
         * does not consume rules; reject that unused input explicitly. */
        if(mode==POP_HERALD_RULE&&(length>=SH_RULE_MAX||style==SH_ABSTRACT))return 0;
        for(size_t i=0;i<length;i++){
            unsigned char b=(unsigned char)bytes[i];
            if(b<32u||b>126u)return 0;
            scratch[i]=(char)b;
        }
        scratch[length]=0;
        if(mode==POP_HERALD_RULE){
            for(size_t i=0;i<length;i++)if(scratch[i]=='$'){
                if(++i==length)return 0;
                char c=scratch[i];
                if(c!='s'&&c!='e'&&c!='u'&&c!='c')return 0;
            }
            trial.rule=scratch;
        }else{
            vf_plan plan;
            if(vf_plan_phonemes(&plan,scratch)!=0||plan.truncated||!vf_plan_valid(&plan))return 0;
            trial.phonemes=scratch;
        }
    }
    *out=trial;return 1;
}

/* A successful callback has copied the complete event before returning.
 * Caller must not invoke from audio/ISR. One-shot release remains a no-op;
 * panic/cutoff belongs to the existing target queue owner. */
static inline PopAdmission pop_chimera_submit(const vf_plan *plan, CvControls c,
        uint8_t note, int space, PopQueue queue, void *opaque) {
    if(!plan||!queue||!vf_plan_valid(plan)||plan->truncated||
       c.pitch<36u||c.pitch>84u||c.rate<50u||c.rate>200u)return POP_REFUSED;
    if(!space)return POP_BUSY;
    return queue(opaque,plan,c,note,(ShEvent){0})?POP_QUEUED:POP_BUSY;
}

/* Full-width canonical revision/reference survive admission; only commit the
 * planner's trial context once a planned event is actually copied to the FIFO.
 * Suppression changes canonical context but must not publish an audio event.
 * A full FIFO refuses even suppression, preserving standalone ordering. */
static inline PopAdmission pop_herald_submit(ShContext *context, const ShEvent *e,
        const ShPolicy *policy, uint8_t note, int space, PopQueue queue, void *opaque) {
    if(!context||!e||!policy||!queue)return POP_REFUSED;
    if(!space)return POP_BUSY;
    ShContext trial=*context;
    vf_plan plan;
    CvControls c;
    int result=sh_plan(&trial,e,policy,&plan,&c);
    if(result==SH_SUPPRESSED){*context=trial;return POP_SUPPRESSED;}
    if(result!=SH_PLANNED)return POP_REFUSED;
    if(!queue(opaque,&plan,c,note,*e))return POP_BUSY;
    *context=trial;
    return POP_QUEUED;
}

/* Candidate Herald payloads for joint CYDAUX review; no opcode allocation.
 * Only seven-bit data bytes, explicit lengths, no native struct wire ABI. */
enum { POP_EVENT_BYTES=11, POP_DEFAULT_BYTES=16, POP_CANONICAL_BYTES=12 };
static inline void pop_wire_put16(uint8_t *p,uint16_t v){
    p[0]=(uint8_t)(v&127u);p[1]=(uint8_t)((v>>7)&127u);p[2]=(uint8_t)(v>>14);
}
static inline int pop_wire_get16(const uint8_t *p,uint16_t *out){
    if(!p||!out||p[0]>127u||p[1]>127u||p[2]>3u)return 0;
    *out=(uint16_t)((uint32_t)p[0]|((uint32_t)p[1]<<7)|((uint32_t)p[2]<<14));return 1;
}
static inline int pop_wire_event_valid(const ShEvent *e){
    if(!e||e->version!=SH_VERSION||e->source>=SH_SOURCES||e->kind>=SH_KIND_COUNT||
       e->urgency>3u||e->certainty>3u||!e->revision)return 0;
    int ref=e->kind==SH_ACK||e->kind==SH_CANCEL||e->kind==SH_CHANGE;
    return ref?(e->reference&&e->reference<e->revision):!e->reference;
}
static inline int pop_wire_event_decode(const uint8_t *p,size_t n,ShEvent *out){
    if(!p||!out||n!=POP_EVENT_BYTES)return 0;
    ShEvent e={p[0],p[1],p[2],p[3],p[4],0,0};
    if(!pop_wire_get16(p+5,&e.revision)||!pop_wire_get16(p+8,&e.reference)||!pop_wire_event_valid(&e))return 0;
    *out=e;return 1;
}
static inline int pop_wire_event_encode(uint8_t *p,size_t n,const ShEvent *e){
    if(!p||n!=POP_EVENT_BYTES||!pop_wire_event_valid(e))return 0;
    p[0]=e->version;p[1]=e->source;p[2]=e->kind;p[3]=e->urgency;p[4]=e->certainty;
    pop_wire_put16(p+5,e->revision);pop_wire_put16(p+8,e->reference);return 1;
}
/* Default policy only: event(11), style, pitch, rate(2), owner note.
 * Rate is exact native percent, not the quantized MIDI7 control. */
static inline int pop_wire_default_decode(const uint8_t *p,size_t n,ShEvent *event,ShPolicy *policy,uint8_t *note){
    if(!p||!event||!policy||!note||n!=POP_DEFAULT_BYTES)return 0;
    ShEvent e;unsigned rate=(unsigned)p[13]|((unsigned)p[14]<<7);
    if(!pop_wire_event_decode(p,POP_EVENT_BYTES,&e)||p[11]>=SH_STYLE_COUNT||p[12]<36u||p[12]>84u||
       p[13]>127u||p[14]>1u||rate<50u||rate>200u||p[15]<36u||p[15]>84u)return 0;
    *event=e;*policy=(ShPolicy){p[11],p[12],(uint8_t)rate,0,0};*note=p[15];return 1;
}
/* Canonical observation is not audio-started/current-active evidence. */
static inline int pop_wire_canonical_encode(uint8_t *p,size_t n,const ShEvent *e,unsigned active){
    if(!p||n!=POP_CANONICAL_BYTES||active>1u||!pop_wire_event_encode(p,POP_EVENT_BYTES,e))return 0;
    p[11]=(uint8_t)active;return 1;
}
#endif
