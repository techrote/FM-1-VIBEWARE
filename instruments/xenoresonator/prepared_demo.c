/* Matched prepared-resonator score and local semantic regression. */
#include "prepared_performance.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STEP 120u
#define BLOCKS 1640u
static int16_t a[STEP*BLOCKS], b[STEP*BLOCKS], c[STEP*BLOCKS];
static void put16(FILE *f,unsigned v){fputc((int)(v&255u),f);fputc((int)((v>>8)&255u),f);}
static void put32(FILE *f,unsigned v){put16(f,v);put16(f,v>>16);}
static void wav(const char *path,const int16_t *p){
    FILE *f=fopen(path,"wbx");if(!f){perror(path);exit(1);}
    unsigned bytes=2u*STEP*BLOCKS;
    fwrite("RIFF",1,4,f);put32(f,36+bytes);fwrite("WAVEfmt ",1,8,f);put32(f,16);
    put16(f,1);put16(f,1);put32(f,XENO_RATE);put32(f,2*XENO_RATE);put16(f,2);put16(f,16);
    fwrite("data",1,4,f);put32(f,bytes);
    for(unsigned i=0;i<STEP*BLOCKS;i++)put16(f,(uint16_t)p[i]);
    int bad=ferror(f);if(fclose(f)||bad)exit(1);
}
static int64_t absq(int32_t w,int16_t f){int64_t q=(int64_t)w*256+f;return q<0?-q:q;}
static void controls(void){
    XenoPrepared p,q;Xeno ref;int16_t buf[127];
    xeno_prepared_reset(&p,42,0);xeno_reset(&ref,42,0);
    for(unsigned n=36;n<=84;n++){
        xeno_prepared_strike(&p,n,100);xeno_strike(&ref,n,100);
        assert(xeno_prepared_material(&p,n%4));xeno_material(&ref,n%4);
        assert(xeno_prepared_touch(&p,n%2,32768));
        xeno_render(&p.core,buf,127);xeno_render(&ref,buf,127);
        xeno_prepared_strike(&p,n,0);xeno_release(&ref);
        assert(!memcmp(&p.core,&ref,sizeof ref));
    }
    assert(xeno_prepared_interval(&p,7));xeno_panic(&p.core);assert(p.interval==7);
    xeno_prepared_reset(&p,42,0);assert(p.interval==0);
    for(unsigned m=0;m<4;m++)for(int k=-12;k<=12;k++){
        xeno_prepared_reset(&p,7,m);assert(xeno_prepared_interval(&p,k));
        for(unsigned n=36;n<=84;n+=12){
            xeno_prepared_strike(&p,n,100);ref=p.core;xeno_material(&ref,m);assert(xeno_sympathetic_interval(&ref,k));
            assert(!memcmp(&ref,&p.core,sizeof ref));
            assert(xeno_prepared_material(&p,(m+1)%4));ref=p.core;xeno_material(&ref,(m+1)%4);assert(xeno_sympathetic_interval(&ref,k));
            assert(!memcmp(&ref,&p.core,sizeof ref));assert(xeno_prepared_material(&p,m));
            xeno_render(&p.core,buf,127);
            for(unsigned body=0;body<2;body++)for(unsigned r=0;r<=32768;r+=8192){
                q=p;assert(xeno_prepared_touch(&q,body,r));
                for(unsigned i=body*3;i<body*3+3;i++){
                    assert(absq(q.core.re[i],q.core.re_frac[i])<=absq(p.core.re[i],p.core.re_frac[i]));
                    assert(absq(q.core.im[i],q.core.im_frac[i])<=absq(p.core.im[i],p.core.im_frac[i]));
                    if(!r)assert(!q.core.re[i]&&!q.core.im[i]&&!q.core.re_frac[i]&&!q.core.im_frac[i]);
                    q.core.re[i]=p.core.re[i];q.core.im[i]=p.core.im[i];q.core.re_frac[i]=p.core.re_frac[i];q.core.im_frac[i]=p.core.im_frac[i];
                }
                assert(!memcmp(&q.core,&p.core,sizeof p.core)&&q.interval==p.interval);
            }
            q=p;assert(!xeno_prepared_touch(&q,2,0)&&!xeno_prepared_touch(&q,0,32769));
            assert(!xeno_prepared_interval(&q,13)&&!xeno_prepared_material(&q,4));assert(!memcmp(&q.core,&p.core,sizeof p.core)&&q.interval==p.interval);
            xeno_prepared_strike(&p,n,0);assert(!p.core.held&&p.interval==k);
        }
    }
}
static XenoPrepared score(unsigned material,unsigned arm,unsigned chunk,int16_t *out){
    static const unsigned notes[]={48,55,60,53,46,58,51,48};
    XenoPrepared p; xeno_prepared_reset(&p,42,material);xeno_controls(&p.core,72,0,100);
    if(arm)assert(xeno_prepared_interval(&p,7));
    for(unsigned i=0;i<BLOCKS;i++){
        unsigned j=i/190,t=i%190;
        if(j<8){
            if(!t)xeno_prepared_strike(&p,notes[j],100+(j%3)*10);
            if(arm>=2&&t>=1&&t<=12)assert(xeno_prepared_touch(&p,arm-2,29491));
            if(t==130)xeno_release(&p.core);
        }
        if(i==1520)xeno_panic(&p.core);
        for(unsigned off=0;off<STEP;){unsigned n=STEP-off;if(n>chunk)n=chunk;xeno_render(&p.core,out+i*STEP+off,n);off+=n;}
    }
    for(unsigned i=1520*STEP;i<BLOCKS*STEP;i++)assert(!out[i]);
    return p;
}
int main(int argc,char **argv){
    if(argc>2)return 2;
    controls();puts("material,arm,peak,changed_vs_fifth,energy");
    for(unsigned m=0;m<4;m++){
        score(m,1,STEP,a);
        for(unsigned arm=0;arm<4;arm++){
            XenoPrepared p=score(m,arm,STEP,b),q=score(m,arm,37,c);
            assert(!memcmp(b,c,sizeof b)&&!memcmp(&p.core,&q.core,sizeof p.core)&&p.interval==q.interval);
            unsigned peak=0,changed=0;uint64_t energy=0;
            for(unsigned i=0;i<STEP*BLOCKS;i++){unsigned v=(unsigned)abs(b[i]);if(v>peak)peak=v;changed+=a[i]!=b[i];energy+=(uint64_t)v*v;}
            assert(peak>0&&peak<32767);assert(arm==1?changed==0:changed>0);
            if(arm>=2)assert(!memcmp(a,b,STEP*sizeof *a));
            printf("%u,%u,%u,%u,%llu\n",m,arm,peak,changed,(unsigned long long)energy);
            if(argc==2){char path[512];int n=snprintf(path,sizeof path,"%s/m%u-a%u.wav",argv[1],m,arm);if(n<0||(size_t)n>=sizeof path)return 2;wav(path,b);}
        }
    }
    return 0;
}
