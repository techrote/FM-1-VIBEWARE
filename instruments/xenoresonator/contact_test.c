#include "sustained_contact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static uint32_t run(unsigned drive){
    XenoContact p; xeno_contact_reset(&p,42,2);
    xeno_controls(&p.prepared.core,127,0,127);
    assert(xeno_contact_set(&p,0,drive)&&xeno_contact_set(&p,1,drive));
    xeno_prepared_strike(&p.prepared,36,127);
    int16_t a[240];uint32_t sum=0;unsigned peak=0;
    for(unsigned i=0;i<6000;i++){
        if(i%500==0){assert(xeno_prepared_material(&p.prepared,(i/500)%4));assert(xeno_prepared_interval(&p.prepared,(int)(i/500)%25-12));xeno_prepared_strike(&p.prepared,36+i/500*4,127);}
        xeno_contact_render(&p,a,240);
        for(unsigned j=0;j<240;j++){unsigned mag=(unsigned)(a[j]<0?-a[j]:a[j]);if(mag>peak)peak=mag;sum+=mag;}
        for(unsigned m=0;m<XENO_MODES;m++){assert(p.prepared.core.re[m]>=-65535&&p.prepared.core.re[m]<=65535);assert(p.prepared.core.im[m]>=-65535&&p.prepared.core.im[m]<=65535);}
    }
    printf("drive=%u peak=%u checksum=%u\n",drive,peak,sum);return sum;
}
int main(void){
    XenoContact a,b;int16_t x[240],y[240];
    for(unsigned m=0;m<4;m++){
        xeno_contact_reset(&a,42,m);assert(xeno_contact_set(&a,1,127));assert(!xeno_contact_set(&a,2,127));assert(!xeno_contact_set(&a,0,128));
        xeno_controls(&a.prepared.core,84,0,0);xeno_contact_render(&a,x,240);for(unsigned i=0;i<240;i++)assert(!x[i]);
        xeno_prepared_strike(&a.prepared,48,100);xeno_contact_render(&a,x,240);
        assert(xeno_mode_level(&a.prepared.core,3)>0); /* direct secondary drive, coupling disabled */
        b=a;xeno_release(&a.prepared.core);xeno_release(&b.prepared.core);assert(xeno_contact_set(&b,1,0));
        for(unsigned i=0;i<50;i++){xeno_contact_render(&a,x,240);xeno_contact_render(&b,y,240);assert(!memcmp(x,y,sizeof x));}
        xeno_panic(&a.prepared.core);xeno_contact_render(&a,x,240);for(unsigned i=0;i<240;i++)assert(!x[i]);
    }
    clock_t t=clock();run(0);double dry=(double)(clock()-t)/CLOCKS_PER_SEC;t=clock();run(127);double wet=(double)(clock()-t)/CLOCKS_PER_SEC;
    printf("sizeof_contact=%zu sizeof_prepared=%zu dry_cpu_seconds=%.6f wet_cpu_seconds=%.6f\n",sizeof(XenoContact),sizeof(XenoPrepared),dry,wet);
    return 0;
}
