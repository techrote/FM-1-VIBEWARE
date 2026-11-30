/* Host-only fake panel/IRQ/display plumbing; no target claims. */
#include <stdint.h>
#include <assert.h>
#include <string.h>
#define BOARD_SMK37 0
#define FS 44100u
#define C_WHITE 1
static int FONT_L,FONT_S;
enum {BTN_SEL,BTN_EDIT,BTN_PLAY,BTN_SEQ,BTN_HOME};
enum {ENC_KNOB1,ENC_KNOB2,ENC_KNOB3};
static struct {uint32_t notes;} fm1_in;
static uint32_t buttons_mock,edge_mock;
static int32_t encoder_mock[3];
static unsigned encoder_reads[3],locked;
static void platform_poll(void);
static uint32_t fm1_input_edges(uint32_t *r){*r=0;return buttons_mock;}
static uint32_t fm1_input_note_edges(void){return edge_mock;}
static int32_t fm1_enc_take(unsigned k){assert(!locked);encoder_reads[k]++;int32_t d=encoder_mock[k];encoder_mock[k]=0;return d;}
static uint32_t irq_save(void){assert(!locked);locked=1;return 0;}
static void irq_restore(uint32_t r){assert(r==0&&locked);locked=0;}
static char lcd96[64],lcd158[64],lcd210[64];
static void draw_text_box(int a,int b,int c,const int *d,const char *s,int e,int f){(void)a;(void)c;(void)d;(void)e;(void)f;assert(!locked);assert(strlen(s)<64);if(b==96)strcpy(lcd96,s);if(b==158)strcpy(lcd158,s);if(b==210)strcpy(lcd210,s);}
