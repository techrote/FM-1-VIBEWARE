#include "../platform/companion/population_origin.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    PopSessionHistory h={0},before;
    assert(!pop_session_claim(&h,0,1));assert(!pop_session_claim(&h,0x10000000u,1));
    before=h;assert(pop_session_claim(&h,42,0));assert(!memcmp(&before,&h,sizeof h));
    assert(pop_session_claim(&h,42,1));before=h;
    assert(!pop_session_claim(&h,42,0));assert(!pop_session_claim(&h,42,1));assert(!memcmp(&before,&h,sizeof h));
    assert(pop_session_claim(&h,44,1));assert(h.count==2);assert(pop_session_claim(&h,43,1));assert(h.count==1);
    for(uint32_t i=42;i<=44;i++)assert(!pop_session_claim(&h,i,1));
    for(uint32_t i=45;i<100000;i++)assert(pop_session_claim(&h,i,1));
    assert(h.count==1&&h.ranges[0].lo==42&&h.ranges[0].hi==99999);
    for(uint32_t i=42;i<100000;i++)assert(!pop_session_claim(&h,i,1));
    assert(pop_session_claim(&h,0x0fffffffu,1));assert(pop_session_claim(&h,1,1));assert(h.count==3);
    assert(!pop_session_claim(&h,0x0fffffffu,1));assert(!pop_session_claim(&h,1,1));
    memset(&h,0,sizeof h);
    for(unsigned i=0;i<POP_SESSION_RANGES;i++)assert(pop_session_claim(&h,10u+4u*i,1));
    before=h;assert(!pop_session_claim(&h,2000,0));assert(!pop_session_claim(&h,2000,1));assert(!memcmp(&before,&h,sizeof h));
    assert(pop_session_claim(&h,11,1));assert(pop_session_claim(&h,12,1));assert(pop_session_claim(&h,13,1));assert(h.count==POP_SESSION_RANGES-1);
    assert(pop_session_claim(&h,2000,1));assert(h.count==POP_SESSION_RANGES);
    for(unsigned i=0;i<POP_SESSION_RANGES;i++)assert(!pop_session_claim(&h,10u+4u*i,1));
    assert(!pop_session_claim(&h,2000,1));
    printf("POP_SESSION_HISTORY_PASS sequential=99958 ranges=%u size=%zu\n",POP_SESSION_RANGES,sizeof h);
    return 0;
}
