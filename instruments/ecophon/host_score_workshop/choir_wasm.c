#include "patch_choir.h"
static EcoChoir state;
static int16_t audio[256];
void *memset(void *dst,int value,size_t n){unsigned char *p=dst;while(n--)*p++=(unsigned char)value;return dst;}
unsigned reset(unsigned seed,unsigned preset,unsigned f,unsigned s,unsigned p,unsigned target,unsigned strength,unsigned c){return choir_reset(&state,seed,preset,(EcoTendingRequest){f,s,p,target,strength,c},state.width);}
unsigned offer(unsigned f,unsigned s,unsigned p,unsigned target,unsigned strength,unsigned c){return et_offer(&state.tending,(EcoTendingRequest){f,s,p,target,strength,c});}
void mute(unsigned m){et_mute(&state.tending,m);}
int16_t *render(unsigned n){if(n>128)return 0;choir_render(&state,audio,n);return audio;}
unsigned metric(unsigned i){EcoTendingSnapshot v=et_snapshot(&state.tending);switch(i){case 0:return v.population;case 1:return v.resources;case 2:return v.fertility;case 3:return v.sharing;case 4:return v.pressure;case 5:return v.target;case 6:return v.strength;case 7:return v.contraction;case 8:return v.muted;case 9:return v.ticks;case 10:return v.births;case 11:return v.deaths;default:return 0;}}
unsigned width(unsigned w){return choir_width(&state,w);}
