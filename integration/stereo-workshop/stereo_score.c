/* Integration #34: offline score delivery adapter for pinned Stereo Lattice.
 * No change to the donor panel or synthesis engine. C11 host only. */
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int panel_init(uint32_t seed, int count);
int panel_command(int op, int slot, int a, int b, int c);
int16_t *panel_stereo(unsigned n);

enum { RATE=24000, MAX_MS=120000, MAX_EVENTS=100000 };
/* Reject long lines and embedded NUL, even in comments. */
static int line(FILE *f, char *buf, size_t cap) {
    size_t n=0; int c;
    while ((c=fgetc(f))!=EOF && c!='\n') {
        if (c==0 || n+1>=cap) return -1;
        buf[n++]=(char)c;
    }
    if (ferror(f)) return -1;
    buf[n]=0;
    return c==EOF && !n ? 0 : 1;
}
/* Exact signed decimal fields, no permissive truncation or extra tokens. */
static int fields(const char *p, int *v, unsigned n) {
    while (isspace((unsigned char)*p)) ++p;
    if (!*p || *p=='#') return 0;
    for (unsigned i=0;i<n;i++) {
        char *end; errno=0; long x=strtol(p,&end,10);
        if (end==p || errno || x < -2147483647L || x > 2147483647L) return -1;
        v[i]=(int)x; p=end;
        if (*p && !isspace((unsigned char)*p) && *p!='#') return -1;
        while (isspace((unsigned char)*p)) ++p;
    }
    return !*p || *p=='#' ? 1 : -1;
}
static int put16(FILE *f, unsigned v) { return fputc((int)(v&255u),f)!=EOF && fputc((int)((v>>8)&255u),f)!=EOF; }
static int put32(FILE *f, uint32_t v) { return put16(f,v&65535u)&&put16(f,v>>16); }
static int tag(FILE *f,const char *s) { return fwrite(s,1,4,f)==4; }
static int header(FILE *f, unsigned frames) {
    return tag(f,"RIFF")&&put32(f,36u+frames*4u)&&tag(f,"WAVE")&&tag(f,"fmt ")&&put32(f,16)&&
        put16(f,1)&&put16(f,2)&&put32(f,RATE)&&put32(f,RATE*4)&&put16(f,4)&&put16(f,16)&&
        tag(f,"data")&&put32(f,frames*4u);
}
static int render(FILE *f, unsigned *pos, unsigned end, unsigned block) {
    while (*pos<end) {
        unsigned n=end-*pos; if(n>block)n=block;
        int16_t *p=panel_stereo(n); if(!p)return 0;
        for(unsigned i=0;i<2*n;i++) if(!put16(f,(uint16_t)p[i]))return 0;
        *pos+=n;
    }
    return 1;
}
int main(int argc,char **argv) {
    int b[1], h[3], v[6], rc, ok=0, created=0; unsigned pos=0, count=0, lineno=0;
    char buf[256]; FILE *in=NULL,*out=NULL;
    if(argc!=4 || fields(argc==4?argv[3]:"",b,1)!=1 || b[0]<1 || b[0]>256) {
        fprintf(stderr,"usage: stereo-score SCORE.txt NEW.wav BLOCK(1..256)\n"); return 2;
    }
    in=fopen(argv[1],"rb"); if(!in){perror(argv[1]);return 1;}
    do {rc=line(in,buf,sizeof buf); ++lineno; if(rc<=0)goto done; rc=fields(buf,h,3);}while(!rc);
    if(rc<0 || h[0]<1 || h[0]>MAX_MS || h[1]<0 || h[2]<1 || h[2]>4 || !panel_init((uint32_t)h[1],h[2]))goto done;
    out=fopen(argv[2],"wbx"); if(!out){perror(argv[2]);goto done;}
    created=1;
    if(!header(out,(unsigned)h[0]*24u))goto done;
    while((rc=line(in,buf,sizeof buf))>0) {
        ++lineno; rc=fields(buf,v,6); if(!rc)continue;
        if(rc<0 || ++count>MAX_EVENTS || v[0]<0 || v[0]>h[0] || (unsigned)v[0]*24u<pos || v[1]<0 || v[1]>10)goto done;
        if(!render(out,&pos,(unsigned)v[0]*24u,(unsigned)b[0]) || !panel_command(v[1],v[2],v[3],v[4],v[5]))goto done;
    }
    if(rc<0 || !render(out,&pos,(unsigned)h[0]*24u,(unsigned)b[0]))goto done;
    ok=1;
done:
    if(out && fclose(out))ok=0;
    if(in && fclose(in))ok=0;
    if(!ok) {
        if(created && remove(argv[2]))perror("failed to remove incomplete WAV");
        fprintf(stderr,"render refused at line %u\n",lineno);return 1;
    }
    printf("frames=%u events=%u stereo=16-bit/24000Hz\n",pos,count);return 0;
}
