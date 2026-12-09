/* Cross-language controller payload to exact C endpoint / actual synthesis oracle. */
#include <cassert>
#include <cstdio>
#include <cinttypes>
#include "include/fm1/population_payload.hpp"
extern "C" {
void qa_init(); void qa_reset();
int qa_submit(const uint8_t*,size_t,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,uint8_t*);
void qa_malformed(const uint8_t*,size_t);
void qa_totals(uint64_t*,unsigned*,unsigned*,unsigned*,unsigned*);
}
using namespace fm1::population;
static bool eq(const Event& a,const Event& b){return a.version==b.version&&a.source==b.source&&a.kind==b.kind&&a.urgency==b.urgency&&a.certainty==b.certainty&&a.revision==b.revision&&a.reference==b.reference;}
int main(){
    qa_init();
    const unsigned kinds[]={0,0,1,4,2,3};const unsigned revs[]={127,128,16383,16384,65534,65535};const unsigned refs[]={0,0,128,16383,0,65534};
    unsigned cases=0;
    for(unsigned src=0;src<4;src++)for(unsigned style=0;style<5;style++)for(unsigned arm=0;arm<2;arm++){
        qa_reset();unsigned pitch=arm?84:36,rate=arm?50:200,owner=arm?36:84;
        for(unsigned step=0;step<6;step++){
            Event e{1,uint8_t(src),uint8_t(kinds[step]),2,1,uint16_t(revs[step]),uint16_t(refs[step])};
            DefaultPayload req{};assert(encodeDefault(e,style,pitch,rate,owner,req));
            for(unsigned i=0;i<req.size();i++){auto bad=req;bad[i]=255;qa_malformed(bad.data(),bad.size());}
            qa_malformed(req.data(),req.size()-1);qa_malformed(req.data(),req.size()+1);
            uint8_t reply[12]={};
            int got=qa_submit(req.data(),req.size(),src,e.kind,e.urgency,e.certainty,e.revision,e.reference,style,pitch,rate,owner,reply);
            assert(got==(step==1?2:1));
            Canonical result{};assert(decodeCanonical(reply,12,src,result)==CanonicalResult::Present&&eq(result.event,e)&&result.active==(step!=3));
            auto old=result;assert(decodeCanonical(reply,12,(src+1)%4,result)==CanonicalResult::Invalid&&eq(result.event,old.event)&&result.active==old.active);
            assert(decodeCanonical(reply,0,src,result)==CanonicalResult::Unseen&&eq(result.event,old.event)&&result.active==old.active);
            assert(qa_submit(req.data(),req.size(),src,e.kind,e.urgency,e.certainty,e.revision,e.reference,style,pitch,rate,owner,reply)==0);
            cases++;
        }
    }
    uint64_t d;unsigned r,s,x,n;qa_totals(&d,&r,&s,&x,&n);
    assert(cases==240&&r==200&&s==40&&x==240);
    std::printf("payload transitions=%u actual PCM renders=%u suppressions=%u replay refusals=%u samples=%u aggregate FNV64=%016" PRIx64 "\n",cases,r,s,x,n,d);
}
