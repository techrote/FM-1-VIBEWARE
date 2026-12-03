/* SPDX-License-Identifier: MIT */
#include "cyd_endpoint.h"

typedef struct { uint8_t mask,presets,note_min,note_max,meters,text; uint16_t caps; } Profile;
static const Profile xeno_profile={15,4,36,84,6,0,31}, grimoire_profile={3,3,36,59,2,0,31};
static const Profile voxform_profile={31,4,36,84,2,1,159}, gloss_profile={255,3,36,84,2,1,159};
static const Profile *profile(uint8_t instrument) {
    if(instrument==CYD_XENORESONATOR)return &xeno_profile;
    if(instrument==CYD_GRIMOIRE)return &grimoire_profile;
    if(instrument==CYD_VOXFORM)return &voxform_profile;
    if(instrument==CYD_GLOSSOLALIA)return &gloss_profile;
    return 0;
}

static void put14(uint8_t *p, uint16_t v) { p[0]=(uint8_t)(v&127u);p[1]=(uint8_t)((v>>7)&127u); }
static uint16_t get14(const uint8_t *p) { return (uint16_t)(p[0]|((uint16_t)p[1]<<7)); }
static size_t frame(uint8_t *out,uint8_t op,uint32_t session,uint16_t sequence,uint8_t size) {
    unsigned i;
    out[0]=0xf0;out[1]=0x7d;out[2]='C';out[3]='Y';out[4]=1;out[5]=0;out[6]=op;
    for(i=0;i<4;i++)out[7+i]=(uint8_t)((session>>(7u*i))&127u);
    put14(out+11,sequence);out[13]=size;out[14+size]=0xf7;
    return 15u+size;
}
static size_t error(uint8_t *out,uint32_t session,uint16_t sequence,uint8_t code) {
    size_t n=frame(out,CYD_ERROR,session,sequence,1);out[14]=code;return n;
}
void cyd_endpoint_init(CydEndpoint *s,uint8_t source,void *context,CydApply apply,CydRead read) {
    (void)cyd_endpoint_init_profile(s,CYD_XENORESONATOR,source,context,apply,read);
}
int cyd_endpoint_init_profile(CydEndpoint *s,uint8_t instrument,uint8_t source,void *context,CydApply apply,CydRead read) {
    return cyd_endpoint_init_lifecycle(s,instrument,source,context,apply,read,0,0);
}
int cyd_endpoint_init_lifecycle(CydEndpoint *s,uint8_t instrument,uint8_t source,void *context,
                                CydApply apply,CydRead read,CydSessionOpen open,CydSessionClose close) {
    *s=(CydEndpoint){0};
    if(!profile(instrument)||(!open!=!close))return 0;
    s->instrument=instrument;s->source=source;s->context=context;s->apply=apply;s->read=read;s->open=open;s->close=close;
    return 1;
}
int cyd_endpoint_init_typed_candidate(CydEndpoint *s,uint8_t instrument,uint8_t source,void *context,
                                      CydSessionOpen open,CydSessionClose close,CydTypedDispatch typed) {
    *s=(CydEndpoint){0};
    if(!open||!close||!typed||source<1u||source>3u||(instrument!=6u&&instrument!=7u))return 0;
    s->instrument=instrument;s->source=source;s->context=context;
    s->open=open;s->close=close;s->typed=typed;
    s->typed_caps=(uint16_t)(instrument==6u?386u:768u);
    return 1;
}
int cyd_endpoint_receive(CydEndpoint *s,const uint8_t *d,size_t n,uint32_t now,uint8_t out[CYD_ENDPOINT_MAX_FRAME],size_t *out_n) {
    uint32_t session=0;
    uint16_t sequence,delta;
    uint8_t op,bytes,code=0;
    unsigned i;
    const Profile *p=profile(s->instrument);
    *out_n=0;
    /* Opt-in leases expire before dispatch even if the poll tick is late.
     * Legacy callers retain their established receive/tick ordering. */
    if(s->close)cyd_endpoint_tick(s,now);
    if(!d||n<4||d[0]!=0xf0||d[1]!=0x7d||d[2]!='C'||d[3]!='Y')return 0;
    if(n<15||n>CYD_ENDPOINT_MAX_FRAME||d[n-1]!=0xf7||n!=15u+d[13]){s->rejected++;return 1;}
    for(i=1;i+1<n;i++)if(d[i]>127){s->rejected++;return 1;}
    for(i=0;i<4;i++)session|=(uint32_t)d[7+i]<<(7u*i);
    if(!session){s->rejected++;return 1;}
    sequence=(uint16_t)(d[11]|((uint16_t)d[12]<<7));op=d[6];bytes=d[13];
    if(d[4]!=1||d[5]!=0)code=2;
    else if(op==CYD_DISCOVER) {
        if((!p&&!s->typed)||bytes!=1||d[14]!=s->instrument)code=4;
        else if(s->session && s->session!=session)code=3;
        else if(s->source<1||s->source>3)code=4;
        else if(!s->session && s->open && !s->open(s->context,session))code=3;
        else {
            if(!s->session){s->session=session;s->sequence=sequence;s->last_ms=now;}
            /* Discovery retry can recover a lost Identity, but an old
             * handshake must not keep notes alive by renewing the lease. */
            s->accepted++;
            *out_n=frame(out,CYD_IDENTITY,session,sequence,6);
            uint16_t caps=s->typed?s->typed_caps:p->caps;
            out[14]=s->instrument;out[15]=1;out[16]=0;out[17]=(uint8_t)(caps&127u);out[18]=(uint8_t)((caps>>7)&127u);out[19]=s->source;
            return 1;
        }
    } else if((!p&&!s->typed)||!s->session||session!=s->session)code=3;
    else {
        delta=(uint16_t)((sequence-s->sequence)&0x3fffu);
        if(!delta||delta>=0x2000u)code=6;
        else {
            /* A refused mutation consumes its sequence too, matching the
             * native endpoint. It cannot later become a valid replay. */
            s->sequence=sequence;s->reply_pending=0;
            if(s->typed) {
                uint8_t response=0;
                size_t count=0;
                int result=s->typed(s->context,op,d+14,bytes,&response,out+14,&count);
                if(result)code=(uint8_t)(result>=1&&result<=7?result:4);
                else {
                    if(count>48u||(response!=13u&&response!=15u&&response!=17u))code=4;
                    else for(i=0;i<count;i++)if(out[14+i]>127u){code=4;break;}
                    if(!code){
                        *out_n=frame(out,response,session,sequence,(uint8_t)count);
                        s->last_ms=now;s->accepted++;return 1;
                    }
                }
                s->rejected++;*out_n=error(out,session,sequence,code);return 1;
            }
            switch(op) {
            case CYD_GET_STATE:case CYD_PANIC:if(bytes)code=1;break;
            case CYD_SET_PARAMETER:if(bytes!=2)code=1;else if(d[14]>=8||!(p->mask&(1u<<d[14])))code=5;break;
            case CYD_SET_PRESET:if(bytes!=1)code=1;else if(d[14]>=p->presets)code=5;break;
            case CYD_NOTE:if(bytes!=2)code=1;else if(d[14]<p->note_min||d[14]>p->note_max)code=5;break;
            case CYD_TEXT_CHUNK:
                if(!p->text)code=4;
                else if(bytes<5||bytes>48||d[14]>1u||d[17]==0||d[17]>43||
                        bytes!=(uint8_t)(4u+d[17])||get14(d+15)>384u||
                        get14(d+15)+(uint16_t)d[17]>384u)code=1;
                else for(i=0;i<d[17];i++)if(d[18+i]<32u||d[18+i]>126u){code=1;break;}
                break;
            case CYD_TEXT_COMMIT:
                if(!p->text)code=4;
                else if(bytes!=3||d[14]>1u||!get14(d+15)||get14(d+15)>384u)code=1;
                break;
            default:code=4;break;
            }
            if(!code && op!=CYD_GET_STATE){int applied=s->apply?s->apply(s->context,op,d+14):0;if(!applied)code=4;else if(applied==2)code=7;}
            if(!code) {
                s->reply_sequence=sequence;s->reply_pending=1;
                s->last_ms=now;s->accepted++;return 1;
            }
        }
    }
    s->rejected++;*out_n=error(out,session,sequence,code);return 1;
}
size_t cyd_endpoint_reply(CydEndpoint *s,uint8_t out[CYD_ENDPOINT_MAX_FRAME]) {
    CydState state;
    unsigned i;
    size_t n;
    const Profile *p=profile(s->instrument);
    if(!p||!s->session||!s->reply_pending||!s->read||!s->read(s->context,&state))return 0;
    if(state.preset>=p->presets||state.note<p->note_min||state.note>p->note_max||state.gate>1||state.output_peak>127||state.revision>16383)return 0;
    for(i=0;i<8;i++)if(state.values[i]>127)return 0;
    for(i=0;i<6;i++)if(state.meters[i]>127)return 0;
    n=frame(out,CYD_STATE,s->session,s->reply_sequence,23);
    out[14]=(uint8_t)(p->mask&127u);out[15]=(uint8_t)((p->mask>>7)&127u);
    for(i=0;i<8;i++)out[16+i]=(p->mask&(1u<<i))?state.values[i]:0;
    out[24]=state.preset;out[25]=state.note;out[26]=state.gate;out[27]=p->meters;
    for(i=0;i<6;i++)out[28+i]=i<p->meters?state.meters[i]:0;
    out[34]=state.output_peak;put14(out+35,state.revision);
    s->reply_pending=0;return n;
}
void cyd_endpoint_disconnect(CydEndpoint *s) {
    const uint8_t empty[2]={0,0};
    if(s->session){
        if(s->close)s->close(s->context,s->session);
        else if(s->apply)(void)s->apply(s->context,CYD_PANIC,empty);
    }
    s->session=0;s->reply_pending=0;
}
void cyd_endpoint_tick(CydEndpoint *s,uint32_t now) {
    if(s->session && (uint32_t)(now-s->last_ms)>=CYD_ENDPOINT_LEASE_MS) {
        cyd_endpoint_disconnect(s);s->expired++;
    }
}
