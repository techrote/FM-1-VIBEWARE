// SPDX-License-Identifier: MIT
// Cross-repository CY1 speech contract: FM-1-CYDaux client <-> VIBEWARE endpoint.
#include "fm1/companion.hpp"
#include "cyd_endpoint.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>

using namespace fm1;

struct Fixture {
    CydState state{};
    char staged[385]{};
    uint16_t stagedLength=0;
    uint8_t stagedMode=0;
    bool refuseCommit=false;
};

static int apply(void* opaque,uint8_t op,const uint8_t* p){
    auto& f=*static_cast<Fixture*>(opaque);
    if(op==CYD_SET_PARAMETER){f.state.values[p[0]]=p[1];}
    else if(op==CYD_SET_PRESET){f.state.preset=p[0];}
    else if(op==CYD_NOTE){f.state.note=p[0];f.state.gate=p[1]?1:0;}
    else if(op==CYD_PANIC){f.state.gate=0;f.state.output_peak=0;}
    else if(op==CYD_TEXT_CHUNK){
        const uint16_t offset=uint16_t(p[1]|(uint16_t(p[2])<<7));
        const unsigned count=p[3];
        if(p[0]>1||!count||count>43||offset+count>384)return 0;
        if(offset==0){f.stagedLength=0;f.stagedMode=p[0];}
        if(p[0]!=f.stagedMode||offset!=f.stagedLength)return 0;
        for(unsigned i=0;i<count;++i){if(p[4+i]<32||p[4+i]>126)return 0;f.staged[f.stagedLength++]=char(p[4+i]);}
        f.staged[f.stagedLength]=0;
        return 1;
    }else if(op==CYD_TEXT_COMMIT){
        const uint16_t total=uint16_t(p[1]|(uint16_t(p[2])<<7));
        if(p[0]!=f.stagedMode||total!=f.stagedLength||!total)return 0;
        if(f.refuseCommit)return 2;
        f.state.gate=1;f.state.preset=p[0]?2:1;f.stagedLength=0;f.staged[0]=0;
    }else return 0;
    f.state.revision=(f.state.revision+1)&0x3fff;
    return 1;
}
static int readState(void* opaque,CydState* out){*out=static_cast<Fixture*>(opaque)->state;return 1;}

static MidiMessage exchange(CydEndpoint& endpoint,const MidiMessage& message,uint32_t now){
    MidiMessage reply;size_t size=0;
    assert(message.size);
    assert(cyd_endpoint_receive(&endpoint,message.data.data(),message.size,now,reply.data.data(),&size));
    if(!size)size=cyd_endpoint_reply(&endpoint,reply.data.data());
    reply.size=static_cast<uint16_t>(size);return reply;
}
static CompanionPacket decoded(const MidiMessage& message){
    CompanionPacket packet;assert(message.size&&decodeCompanion(message.data.data(),message.size,packet));return packet;
}
static void accepted(CompanionSession& client,CydEndpoint& endpoint,const MidiMessage& message,uint32_t now){
    client.sent(message,now);const auto reply=exchange(endpoint,message,now);
    assert(reply.size&&client.receive(reply.data.data(),reply.size,now));
}
static void speechProfile(CompanionInstrument instrument,uint8_t endpointInstrument,uint8_t expectedMask){
    const auto* profile=companionProfileFor(instrument);
    assert(profile&&profile->capabilities&CompanionText&&profile->parameterMask==expectedMask);
    Fixture f;f.state.note=60;CydEndpoint endpoint;
    assert(cyd_endpoint_init_profile(&endpoint,endpointInstrument,2,&f,apply,readState));
    CompanionSession client;client.begin(instrument,42,0);
    auto discovery=client.discover(0);client.sent(discovery,0);
    auto identity=exchange(endpoint,discovery,0);
    assert(identity.size&&client.receive(identity.data.data(),identity.size,0));
    assert(client.ready()&&client.identity().instrument==instrument&&
           (client.identity().capabilities&CompanionText));
    accepted(client,endpoint,client.requestState(1),1);
    assert(client.snapshot().validMask==expectedMask);

    const char* phrase=instrument==CompanionInstrument::Voxform?
        "HELLO MACHINE VOICE":"HELLO ARTIFICIAL LANGUAGE";
    const auto length=uint16_t(std::strlen(phrase));
    unsigned offset=0;uint32_t now=2;
    while(offset<length){
        const auto count=uint8_t(std::min<unsigned>(kCompanionTextChunk,length-offset));
        accepted(client,endpoint,client.textChunk(0,uint16_t(offset),phrase+offset,count),now++);
        offset+=count;
    }
    accepted(client,endpoint,client.textCommit(0,length),now++);
    assert(client.snapshot().gate&&client.snapshot().validMask==expectedMask);

    accepted(client,endpoint,client.panic(),now++);
    assert(!client.snapshot().gate);
    const char* phon="M AE0 SH IY2 N";
    accepted(client,endpoint,client.textChunk(1,0,phon,uint8_t(std::strlen(phon))),now++);
    accepted(client,endpoint,client.textCommit(1,uint16_t(std::strlen(phon))),now++);
    assert(client.snapshot().gate&&f.stagedMode==1);

    accepted(client,endpoint,client.panic(),now++);
    accepted(client,endpoint,client.textChunk(0,0,"QUEUE",5),now++);
    f.refuseCommit=true;
    auto commit=client.textCommit(0,5);client.sent(commit,now);
    auto error=exchange(endpoint,commit,now++);
    const auto packet=decoded(error);
    assert(packet.op==CompanionOp::Error&&packet.payload[0]==static_cast<uint8_t>(CompanionError::QueueFull));
    assert(!client.receive(error.data.data(),error.size,now)&&client.ready());
    assert(!client.snapshot().gate&&f.stagedLength==5);
}
int main(){
    speechProfile(CompanionInstrument::Voxform,CYD_VOXFORM,31);
    speechProfile(CompanionInstrument::Glossolalia,CYD_GLOSSOLALIA,255);
    std::cout<<"PASS: exact pinned FM-1-CYDaux client interoperates with VIBEWARE VOXFORM/GLOSSOLALIA CY1 speech endpoints, 8-bit mask and queue-full semantics\n";
}
