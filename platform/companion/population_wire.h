/* Candidate CY1 speech payloads, pending joint registry finalization.
 * No profile registration, session authentication or frame handling here. */
#ifndef VW_POPULATION_WIRE_H
#define VW_POPULATION_WIRE_H
#include "population_endpoint.h"
#include "population_receipt.h"

enum { POP_WIRE_PANIC=8, POP_WIRE_PARAMETER=5, POP_WIRE_CHUNK=10,
       POP_WIRE_COMMIT=11, POP_WIRE_HERALD=12, POP_WIRE_ADMISSION=13,
       POP_WIRE_CANONICAL_QUERY=14, POP_WIRE_CANONICAL_REPLY=15,
       POP_WIRE_APPLIED_QUERY=16, POP_WIRE_APPLIED_REPLY=17 };
enum { POP_WIRE_CURRENT_BYTES=29, POP_WIRE_HISTORY_BYTES=24, POP_WIRE_MAX=48 };
static inline void pop_wire_put32(uint8_t *p,uint32_t v){
    for(unsigned i=0;i<5;i++)p[i]=(uint8_t)((v>>(7u*i))&127u);
}
static inline void pop_wire_put_byte(uint8_t *p,uint8_t v){
    p[0]=(uint8_t)(v&127u);p[1]=(uint8_t)(v>>7);
}
static inline unsigned pop_wire_origin(unsigned present,uint32_t origin,uint32_t lease){
    return !present?0u:!origin?1u:origin==lease?2u:3u;
}
/* Only an audio-owned snapshot observing this lease may be serialized.
 * One-byte selector echo is not-ready; never serialize guessed controls.
 * Return zero on malformed input, leaving output unchanged. */
static inline size_t pop_wire_applied_encode(uint8_t *out,unsigned selector,
        uint32_t lease,const PopAppliedReceipt *r){
    if(!out||selector>1u||!lease)return 0;
    if(!r||r->companion_epoch!=lease){out[0]=(uint8_t)selector;return 1;}
    uint8_t p[POP_WIRE_CURRENT_BYTES]={0};
    p[0]=(uint8_t)selector;
    size_t n;
    if(!selector){
        const CvControls c=r->controls;
        if(c.pitch<36u||c.pitch>84u||c.rate<50u||c.rate>200u||
           r->active>1u||r->muted>1u||r->owner>127u||r->pending>127u)return 0;
        pop_wire_put_byte(p+1,c.identity);pop_wire_put_byte(p+3,c.formant);
        pop_wire_put_byte(p+5,c.rate);pop_wire_put_byte(p+7,c.breath);
        pop_wire_put_byte(p+9,c.effort);pop_wire_put_byte(p+11,c.roughness);
        p[13]=c.pitch;p[14]=r->active;p[15]=r->owner;
        p[16]=r->muted;p[17]=(uint8_t)r->pending;
        pop_wire_put32(p+18,r->command_version);pop_wire_put32(p+23,r->panic_serial);
        p[28]=(uint8_t)pop_wire_origin(r->active,r->active_origin,lease);
        n=POP_WIRE_CURRENT_BYTES;
    }else{
        if(r->event_valid>1u)return 0;
        p[1]=r->event_valid;
        if(r->event_valid){
            if(r->event.version&&!pop_wire_event_encode(p+2,POP_EVENT_BYTES,&r->event))return 0;
            pop_wire_put32(p+13,r->event_id);pop_wire_put32(p+18,r->event_version);
            p[23]=(uint8_t)pop_wire_origin(1,r->event_origin,lease);
        }
        n=POP_WIRE_HISTORY_BYTES;
    }
    for(size_t i=0;i<n;i++)out[i]=p[i];
    return n;
}
#endif
