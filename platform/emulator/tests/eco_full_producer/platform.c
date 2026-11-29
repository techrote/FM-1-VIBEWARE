/* Host-only mock of hardware I/O; actual app and DSP are included by test. */
#include <stdint.h>
#define BOARD_SMK37 0
#define FS 44100u
enum { BTN_SEL, BTN_EDIT, BTN_PLAY, BTN_SEQ, BTN_HOME };
enum { ENC_KNOB1, ENC_KNOB2, ENC_KNOB3 };
static struct { uint32_t notes; } fm1_in;
static uint32_t mock_buttons,mock_edges;
static const int FONT_L=0,FONT_S=0,C_WHITE=0;
static void platform_poll(void);
static uint32_t fm1_input_edges(uint32_t *released) { *released=0; return mock_buttons; }
static uint32_t fm1_input_note_edges(void) { return mock_edges; }
static int32_t fm1_enc_take(unsigned k) { (void)k; return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t v) { (void)v; }
static void draw_text_box(int x,int y,int w,const int *font,const char *s,int color,int align) {
    (void)x;(void)y;(void)w;(void)font;(void)s;(void)color;(void)align;
}
