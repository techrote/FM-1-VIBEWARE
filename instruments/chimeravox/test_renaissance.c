#include "renaissance.h"
#include "../tts_population/population.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static uint32_t random32(uint32_t *s){uint32_t x=*s;x^=x<<13;x^=x>>17;x^=x<<5;return *s=x;}
static void bounds(const VfMouth *m){
    for(unsigned j=0;j<4u;++j)assert(m->smooth[j]>=0&&m->smooth[j]<=255*256);
    for(unsigned j=0;j<3u;++j)assert(m->formant_inc[j]<=10000u*(UINT32_MAX/VF_RATE));
    for(unsigned j=0;j<8u;++j)assert(m->harmonic_q8[j]>=0&&m->harmonic_q8[j]<=255*256);
}
static void mouth_test(void){
    vf_plan p;VfMouth a,b;int16_t x[257],y[257];
    assert(vf_plan_phonemes(&p,"M AA2 IY1 UW1 SIL SH EH1 L OW2")==0);
    vm_init(&a,7);vm_init(&b,7);assert(vm_start(&a,&p)&&vm_start(&b,&p));
    unsigned activity=0;
    while(vm_busy(&a)){
        vm_render(&a,x,257);vm_render(&b,y,1);vm_render(&b,y+1,73);vm_render(&b,y+74,183);
        assert(!memcmp(x,y,sizeof x));bounds(&a);bounds(&b);
        for(unsigned i=0;i<257u;++i){assert(abs(x[i])<=18000);activity+=x[i]!=0;}
    }
    assert(activity>1000u&&!vm_busy(&b));
    vm_panic(&a);vm_render(&a,x,257);for(unsigned i=0;i<257u;++i)assert(x[i]==0);
    VmControls bad=a.controls;bad.pitch=35;VfMouth before=a;
    assert(!vm_controls(&a,bad));assert(!memcmp(&before,&a,sizeof a));
    assert(!vm_mode(&a,2)&&!vm_repeat(&a,2));
    vf_plan_clear(&p);assert(vf_plan_append(&p,VF_PH_AA,2000,0,1));
    vm_init(&a,31);vm_init(&b,31);assert(vm_start(&a,&p)&&vm_start(&b,&p));
    vm_render(&a,x,257);vm_render(&b,y,257);assert(!memcmp(x,y,sizeof x));
    VmControls c=a.controls;c.mouth=255;c.breath=96;c.pitch=72;assert(vm_controls(&a,c));
    unsigned contrast=0;int32_t previous=a.smooth[0];
    for(unsigned k=0;k<20u;++k){
        vm_render(&a,x,257);vm_render(&b,y,257);
        assert(a.smooth[0]>=previous);previous=a.smooth[0];bounds(&a);
        for(unsigned i=0;i<257u;++i)contrast+=x[i]!=y[i];
    }
    assert(a.voice.segment_index==0u&&contrast>1000u);
    assert(a.pitch_inc>a.pitch_target-10000u);
    for(unsigned mode=0;mode<2u;++mode)for(unsigned extreme=0;extreme<2u;++extreme){
        vf_plan_clear(&p);
        for(unsigned ph=0;ph<VF_PH_COUNT;++ph)assert(vf_plan_append(&p,(vf_phoneme)ph,25,extreme?24:-24,2));
        vm_init(&a,123);VmControls v={extreme?84:36,extreme?200:50,
            extreme?255:0,extreme?255:0,extreme?255:0,extreme?255:0};
        assert(vm_controls(&a,v)&&vm_mode(&a,mode)&&vm_start(&a,&p));
        while(vm_busy(&a)){vm_render(&a,x,257);bounds(&a);for(unsigned j=0;j<257u;++j)assert(abs(x[j])<=18000);}
    }
    printf("MOUTH PASS partition/live vowel controls/extremes/panic; state=%zu bytes\n",sizeof a);
}
static void chimera_test(void){
    vf_plan p;CvRenaissance a,b;int16_t x[257],y[257];
    assert(vf_plan_phonemes(&p,"M AA2 IY1 UW1 OW2 SIL SH EH1 L OW2")==0);
    uint32_t hashes[CVR_SCENES]={0};
    for(unsigned scene=0;scene<CVR_SCENES;++scene){
        cvr_init(&a,7);cvr_init(&b,7);assert(cvr_scene(&a,scene)&&cvr_scene(&b,scene));
        assert(cvr_start(&a,&p)&&cvr_start(&b,&p));unsigned activity=0;
        while(cvr_busy(&a)){
            cvr_render(&a,x,257);cvr_render(&b,y,113);cvr_render(&b,y+113,144);
            assert(!memcmp(x,y,sizeof x));
            assert(a.lead.voice.segment_pos==a.shadow.voice.segment_pos);
            assert(a.lead.voice.segment_index==a.shadow.voice.segment_index);
            for(unsigned i=0;i<257u;++i){assert(abs(x[i])<=16000);activity+=x[i]!=0;hashes[scene]=hashes[scene]*16777619u^(uint16_t)x[i];}
        }
        assert(activity>1000u);
        if(scene==CVR_ANTIPHON)assert(a.exchange_count>=6u);
        cvr_panic(&a);cvr_render(&a,x,257);for(unsigned i=0;i<257u;++i)assert(x[i]==0);
    }
    for(unsigned i=0;i<CVR_SCENES;++i)for(unsigned j=i+1u;j<CVR_SCENES;++j)assert(hashes[i]!=hashes[j]);
    cvr_init(&a,8);assert(cvr_scene(&a,CVR_ANTIPHON)&&cvr_freeze(&a,1)&&cvr_repeat(&a,1)&&cvr_start(&a,&p));
    for(unsigned i=0;i<1000u;++i)cvr_render(&a,x,257);
    assert(a.exchange_count==0u&&a.syllable==0u&&a.posture==128u);
    cvr_perturb(&a);assert(a.role==1&&a.gestures==1u);
    assert(cvr_freeze(&a,0));for(unsigned i=0;i<100u;++i)cvr_render(&a,x,257);assert(a.exchange_count>0u);
    cvr_panic(&a);CvRenaissance before=a;CvrControls bad=a.controls;bad.rate=0;
    assert(!cvr_controls(&a,bad)&&!cvr_scene(&a,CVR_SCENES)&&!cvr_freeze(&a,2));
    assert(!memcmp(&before,&a,sizeof a));
    uint32_t rng=0x12345678u;unsigned peak=0;
    cvr_init(&a,9);cvr_repeat(&a,1);assert(cvr_start(&a,&p));
    for(unsigned block=0;block<120u*VF_RATE/257u;++block){
        uint32_t r=random32(&rng);
        CvrControls c={(uint8_t)(36u+r%49u),(uint8_t)(50u+(r>>8)%151u),
            (uint8_t)r,(uint8_t)(r>>8),(uint8_t)(r>>16),(uint8_t)(r>>24),(uint8_t)(r>>12)};
        assert(cvr_controls(&a,c)&&cvr_scene(&a,(r>>4)%CVR_SCENES));
        if(!(block%37u))cvr_perturb(&a);
        if(!(block%61u))cvr_freeze(&a,(r>>30)&1u);
        if(!(block%113u)){cvr_panic(&a);assert(cvr_next(&a)==0);assert(cvr_start(&a,&p));}
        cvr_render(&a,x,257);bounds(&a.lead);bounds(&a.shadow);
        assert(a.lead.voice.segment_pos==a.shadow.voice.segment_pos);
        for(unsigned i=0;i<257u;++i){unsigned v=(unsigned)abs(x[i]);assert(v<=16000);if(v>peak)peak=v;}
    }
    cvr_panic(&a);for(unsigned i=0;i<VF_RATE;++i)assert(cvr_next(&a)==0);
    printf("CHIMERAVOX PASS partition/scene contrast/freeze/perturb/120s burst stress/panic; state=%zu peak=%u\n",sizeof a,peak);
}
static void le(FILE *f,uint32_t x,unsigned n){while(n--){fputc((int)(x&255u),f);x>>=8;}}
static FILE *wav(const char *path,unsigned frames){
    FILE *f=fopen(path,"wb");assert(f);
    fwrite("RIFF",1,4,f);le(f,36u+frames*2u,4);fwrite("WAVEfmt ",1,8,f);le(f,16,4);le(f,1,2);le(f,1,2);
    le(f,VF_RATE,4);le(f,VF_RATE*2u,4);le(f,2,2);le(f,16,2);fwrite("data",1,4,f);le(f,frames*2u,4);return f;
}
static void render(const char *dir){
    const unsigned frames=VF_RATE*8u;vf_plan p;
    assert(vf_plan_phonemes(&p,"M AA2 IY1 UW1 OW2 SIL SH EH1 L OW2")==0);
    char path[1024];
    for(unsigned version=0;version<2u;++version){
        snprintf(path,sizeof path,"%s/voxform-%s.wav",dir,version?"mouth":"donor");FILE *f=wav(path,frames);
        VfMouth mouth;vf_synth old;vm_init(&mouth,123);vf_init(&old,VF_RATE,123);
        VmControls c={57,100,128,12,170,160};vm_controls(&mouth,c);vm_repeat(&mouth,1);vm_start(&mouth,&p);
        vf_set_controls(&old,57,100,12,128,170,160);vf_set_repeat(&old,1);vf_start(&old,&p);
        for(unsigned n=0;n<frames;++n){
            if(n==2u*VF_RATE||n==4u*VF_RATE){
                c.mouth=(uint8_t)(n==2u*VF_RATE?240:16);c.breath=(uint8_t)(n==2u*VF_RATE?20:180);
                vm_controls(&mouth,c);vf_set_controls(&old,57,100,c.breath,c.mouth,170,160);
            }
            if(n==7u*VF_RATE){vm_panic(&mouth);vf_cancel(&old);}
            int16_t sample=0;if(version)sample=vm_next(&mouth);else vf_render(&old,&sample,1);le(f,(uint16_t)sample,2);
        }
        assert(!ferror(f));assert(!fclose(f));
    }
    for(unsigned scene=0;scene<CVR_SCENES+1u;++scene){
        snprintf(path,sizeof path,"%s/chimeravox-%s.wav",dir,scene==CVR_SCENES?"donor":cvr_scene_name(scene));FILE *f=wav(path,frames);
        CvRenaissance v;Chimera old;cvr_init(&v,123);cv_init(&old,123);
        CvrControls c={57,100,128,128,200,12,190};CvControls oc={57,100,128,128,12,190,0};
        cvr_controls(&v,c);cvr_scene(&v,scene%CVR_SCENES);cvr_repeat(&v,1);cvr_start(&v,&p);
        cv_controls(&old,oc);vf_set_repeat(&old.carrier,1);vf_set_repeat(&old.harmonic,1);cv_start(&old,&p);
        for(unsigned n=0;n<frames;++n){
            if(n==2u*VF_RATE){c.mouth=240;oc.formant=240;cvr_controls(&v,c);cv_controls(&old,oc);}
            if(n==4u*VF_RATE){cvr_freeze(&v,1);c.mouth=16;oc.formant=16;cvr_controls(&v,c);cv_controls(&old,oc);}
            if(n==5u*VF_RATE)cvr_perturb(&v);
            if(n==6u*VF_RATE)cvr_freeze(&v,0);
            if(n==7u*VF_RATE){cvr_panic(&v);cv_panic(&old);}
            int16_t sample=scene==CVR_SCENES?cv_next(&old):cvr_next(&v);le(f,(uint16_t)sample,2);
        }
        assert(!ferror(f));assert(!fclose(f));
    }
}
int main(int argc,char **argv){
    clock_t started=clock();mouth_test();chimera_test();
    printf("host CPU seconds %.6f; no target timing claim\n",(double)(clock()-started)/CLOCKS_PER_SEC);
    if(argc==2)render(argv[1]);else if(argc>2)return 2;
    return 0;
}
