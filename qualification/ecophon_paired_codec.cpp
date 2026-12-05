// SPDX-License-Identifier: MIT
// Qualification-only C ABI to the real, pinned CYDaux foreground codec.
#include "fm1/ecophon_framed_link.hpp"
#include <cstring>
static fm1::EcophonFramedLink link;
extern "C" {
int pair_open(uint32_t generation,uint32_t session,uint32_t now) {
    return link.open(generation,7,session,false,now);
}
void pair_close() { link.close(); }
int pair_begin(unsigned f,unsigned s,unsigned p,unsigned intent,uint32_t now) {
    return link.begin(f,s,p,intent,now);
}
int pair_pump(uint32_t now,uint8_t* out,size_t capacity) {
    if(!out||capacity<63)return -1;
    int size=0;
    if(!link.pump(now,[&](const fm1::MidiMessage& m){
        if(m.size>capacity)return false;
        std::memcpy(out,m.data.data(),m.size);size=m.size;return true;
    }))return -1;
    return size;
}
int pair_receive(uint32_t generation,const uint8_t* p,size_t n,uint32_t now) {
    return link.receive(generation,7,p,n,now);
}
unsigned pair_flags() {
    return (link.active()?1u:0u)|(link.ready()?2u:0u)|(link.idle()?4u:0u)|
        (link.receipt().acknowledged?8u:0u);
}
uint32_t pair_ticket() { return link.receipt().ticket; }
unsigned pair_outcome() { return link.receipt().outcome; }
}
