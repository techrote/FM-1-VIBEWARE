/* Strict native audition, numerical regression and common corpus reuse. */
#define main first_wave_corpus_main
#include "tts_common_corpus.c"
#undef main
#include "../instruments/tts_population/population.h"
#include <stdlib.h>
#include <time.h>
static void le(FILE *f,uint32_t x,unsigned n){for(unsigned i=0;i<n;i++){assert(fputc((int)(x&255u),f)!=EOF);x>>=8;}}
static uint64_t render(const vf_plan *plan,CvControls c,unsigned trajectory,const char *path){
    Chimera v;cv_init(&v,12345u);assert(cv_controls(&v,c));assert(cv_start(&v,plan));
    FILE *f=path?fopen(path,"wb"):0;if(path){assert(f);assert(fwrite("RIFF",1,4,f)==4);le(f,0,4);assert(fwrite("WAVEfmt ",1,8,f)==8);le(f,16,4);le(f,1,2);le(f,1,2);le(f,VF_RATE,4);le(f,VF_RATE*2,4);le(f,2,2);le(f,16,2);assert(fwrite("data",1,4,f)==4);le(f,0,4);}
    uint64_t hash=1469598103934665603ull;unsigned frames=0,nonzero=0,peak=0;int64_t sum=0;
    while(cv_busy(&v)){
        assert(frames<VF_RATE*400u);
        if(trajectory&&frames%128u==0){c.identity=(uint8_t)((frames/128u)%256u);assert(cv_controls(&v,c));}
        assert(v.carrier.segment_index==v.harmonic.segment_index);
        assert(v.carrier.segment_pos==v.harmonic.segment_pos);
        int16_t x=cv_next(&v);unsigned mag=(unsigned)(x<0?-x:x);assert(mag<=16000);if(mag>peak)peak=mag;
        nonzero+=(x!=0);sum+=x;hash^=(uint16_t)x;hash*=1099511628211ull;frames++;
        if(f)le(f,(uint16_t)x,2);
    }
    assert(nonzero>64&&peak>100&&llabs(sum)/(int64_t)frames<1500);
    cv_panic(&v);for(unsigned i=0;i<VF_RATE/2u;i++)assert(cv_next(&v)==0);
    if(f){assert(fseek(f,4,SEEK_SET)==0);le(f,36+frames*2,4);assert(fseek(f,40,SEEK_SET)==0);le(f,frames*2,4);assert(fclose(f)==0);}
    printf("frames=%u peak=%u nonzero=%u hash=%016llx\n",frames,peak,nonzero,(unsigned long long)hash);
    return hash;
}
static ShPolicy policy(unsigned style){return (ShPolicy){(uint8_t)style,57,100,0,0};}
int main(int argc,char **argv){
    assert(argc==1||argc==2);
    const char *dir=argc==2?argv[1]:0;
    char path[512];vf_plan plan;Chimera v;cv_init(&v,42);CvControls c={57,100,128,0,0,180,0};
    assert(vf_plan_text(&plan,"")==2);assert(!cv_start(&v,&plan));assert(vf_plan_text(&plan,"bad 9")!=0);
    char longtext[VF_TEXT_MAX+2];memset(longtext,'a',sizeof longtext-1);longtext[sizeof longtext-1]=0;assert(vf_plan_text(&plan,longtext)!=0);
    assert(!cv_controls(&v,(CvControls){35,100,128,0,0,180,0}));
    assert(vf_plan_text(&plan,"the voice changes shape")==0);assert(cv_start(&v,&plan));assert(!cv_start(&v,&plan));
    for(unsigned i=0;i<1000;i++)(void)cv_next(&v);
    unsigned idx=v.carrier.segment_index,pos=v.carrier.segment_pos;c.identity=255;assert(cv_controls(&v,c));assert(v.carrier.segment_index==idx&&v.carrier.segment_pos==pos);
    cv_panic(&v);assert(!cv_busy(&v)&&cv_next(&v)==0);
    assert(cv_start(&v,&plan));cv_panic(&v);
    clock_t start=clock();
    for(unsigned i=0;i<17;i++){
        const corpus_item *item=&corpus[i];
        assert((item->mode==CORPUS_TEXT?vf_plan_text(&plan,item->payload):vf_plan_phonemes(&plan,item->payload))==0);
        c=(CvControls){(uint8_t)(57+item->pitch_delta),(uint8_t)item->rate,128,128,35,180,50};
        render_receipt baseline=render_plan(&plan,c.pitch,c.rate,12345u);
        uint64_t a=render(&plan,c,1,0),b=render(&plan,c,1,0);assert(a==b);printf("COMMON %s voxform_frames=%llu voxform_hash=%016llx chimera_hash=%016llx\n",item->id,(unsigned long long)baseline.frames,(unsigned long long)baseline.hash,(unsigned long long)a);
    }
    printf("HOST_CORPUS_CPU_SECONDS=%g\n",(double)(clock()-start)/CLOCKS_PER_SEC);
    assert(vf_plan_phonemes(&plan,"M AE1 SH IY2 N SIL V OW1 K AH L")==0);
    uint64_t distinct[4];
    for(unsigned i=0;i<4;i++){
        c=(CvControls){57,100,128,(uint8_t)(i*85u),(uint8_t)(i*50u),190,(uint8_t)(i*45u)};
        if(dir)assert(snprintf(path,sizeof path,"%s/chimera-%u.wav",dir,i)>0);
        distinct[i]=render(&plan,c,i==2,dir?path:0);
        for(unsigned j=0;j<i;j++)assert(distinct[i]!=distinct[j]);
    }
    ShContext context;sh_init(&context);ShPolicy p=policy(SH_SPOKEN);
    ShEvent e={SH_VERSION,0,SH_ACK,0,0,1,1};
    assert(sh_plan(&context,&e,&p,&plan,&c)==SH_REFUSED&&!context.seen[0]);
    e=(ShEvent){SH_VERSION,0,SH_SIGNAL,0,0,1,0};
    assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED);
    vf_plan expected;assert(vf_plan_text(&expected,"atlas reports signal. urgency unknown. certainty unknown.")==0);
    assert(plan.count==expected.count);
    for(unsigned i=0;i<plan.count;i++)assert(plan.segments[i].phoneme==expected.segments[i].phoneme);
    assert(sh_plan(&context,&e,&p,&plan,&c)==SH_REFUSED);e.revision=2;assert(sh_plan(&context,&e,&p,&plan,&c)==SH_SUPPRESSED);
    e=(ShEvent){SH_VERSION,0,SH_CHANGE,2,1,3,1};assert(sh_plan(&context,&e,&p,&plan,&c)==SH_REFUSED);
    e.reference=2;assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED);
    e=(ShEvent){SH_VERSION,0,SH_ACK,2,1,4,3};assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED);
    e=(ShEvent){SH_VERSION,0,SH_CANCEL,0,0,5,4};assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED&&!context.active[0]);
    e.revision=6;e.reference=5;assert(sh_plan(&context,&e,&p,&plan,&c)==SH_REFUSED);
    e=(ShEvent){SH_VERSION,1,SH_CONFLICT,3,1,1,0};p.rule="$x";assert(sh_plan(&context,&e,&p,&plan,&c)==SH_REFUSED&&!context.seen[1]);
    p.rule="$s $e. $c.";assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED);
    uint64_t style_hash[SH_STYLE_COUNT];
    for(unsigned i=0;i<SH_STYLE_COUNT;i++){
        sh_init(&context);p=policy(i);
        assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED);
        if(dir)assert(snprintf(path,sizeof path,"%s/herald-%u.wav",dir,i)>0);
        uint64_t a=render(&plan,c,0,dir?path:0),b=render(&plan,c,0,0);assert(a==b);
        style_hash[i]=a;for(unsigned j=0;j<i;j++)assert(style_hash[j]!=a);
    }
    sh_init(&context);p=policy(SH_WHISPER);p.phonemes="AA0 SH IY2";assert(sh_plan(&context,&e,&p,&plan,&c)==SH_PLANNED);assert(plan.segments[0].stress==0);
    printf("POPULATION_NATIVE_PASS common=17 chimera=4 herald=5 sizeof_chimera=%zu sizeof_context=%zu sizeof_plan=%zu\n",sizeof(Chimera),sizeof(ShContext),sizeof(vf_plan));
    return 0;
}
