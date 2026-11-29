/* Host-only input/IRQ/display mock; real adapter and DSP in test. */
#include <stdint.h>
#include <assert.h>
#define BOARD_SMK37 0
#define FS 44100u
enum { BTN_SEL, BTN_EDIT, BTN_PLAY, BTN_SEQ, BTN_HOME };
enum { ENC_KNOB1, ENC_KNOB2, ENC_KNOB3 };
static struct { uint32_t notes; } fm1_in;
static uint32_t mock_buttons,mock_edges;
static unsigned locked;
static const int FONT_L=0,FONT_S=0,C_WHITE=0;
static void platform_poll(void);
static uint32_t fm1_input_edges(uint32_t *released) { *released=0; return mock_buttons; }
static uint32_t fm1_input_note_edges(void) { return mock_edges; }
static int32_t fm1_enc_take(unsigned k) { (void)k; assert(!locked); return 0; }
static uint32_t irq_save(void) { assert(!locked); locked=1; return 0; }
static void irq_restore(uint32_t v) { assert(locked && !v); locked=0; }
static void draw_text_box(int x,int y,int w,const int *font,const char *s,int color,int align) {
    (void)x;(void)y;(void)w;(void)font;(void)s;(void)color;(void)align;assert(!locked);
}
