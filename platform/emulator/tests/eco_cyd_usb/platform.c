/* Host I/O mock; not actual Dinghy, USB hardware or IRQ timing. */
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#define BOARD_SMK37 0
#define FS 44100u
#define SXQ 32u
#define RING_PUBLISH() mock_ring_publish()
enum { BTN_SEL, BTN_EDIT, BTN_PLAY, BTN_SEQ, BTN_HOME };
enum { ENC_KNOB1, ENC_KNOB2, ENC_KNOB3 };
static struct { uint32_t notes; } fm1_in;
static struct { uint8_t config; uint32_t resets; } usb;
static volatile uint32_t cyd_config_epoch;
static uint32_t mock_buttons,mock_edges,fm1_ms;
static uint32_t sx_open,sx_busy,so_w,so_r,sx_out_q[SXQ];
static const int FONT_L=0,FONT_S=0,C_WHITE=0;
static const uint8_t *mock_body;
static uint32_t mock_rx_reset_epoch,mock_rx_config_epoch;
static uint32_t mock_length,irq_depth,irq_entries;
static unsigned frames_done;
/* Deterministic model of the pinned Dinghy USB timer ISR bus-reset path. */
static unsigned reset_on_publish,reset_pending,reset_count,reset_on_get,reset_on_restore;
static void mock_usb_reset(void) {
    usb.config=0;usb.resets++;so_r=so_w;reset_count++;
}
static void mock_ring_publish(void) {
    if(!reset_on_publish)return;
    reset_on_publish=0;
    if(irq_depth)reset_pending=1;else mock_usb_reset();
}
static void platform_poll(void);
static uint32_t fm1_input_edges(uint32_t *released) { *released=0; return mock_buttons; }
static uint32_t fm1_input_note_edges(void) { return mock_edges; }
static int32_t fm1_enc_take(unsigned k) { (void)k; return 0; }
static uint32_t irq_save(void) { assert(!irq_depth);irq_depth=1;irq_entries++;return 0; }
static void irq_restore(uint32_t v) { assert(!v&&irq_depth==1);irq_depth=0; if(reset_on_restore){reset_on_restore=0;mock_usb_reset();} if(reset_pending){reset_pending=0;mock_usb_reset();} }
static int eco_usb_rx_current(void) {return usb.config&&mock_rx_reset_epoch==usb.resets&&mock_rx_config_epoch==cyd_config_epoch;}
static int ota_frame_get(const uint8_t **body,uint32_t *len) {assert(!irq_depth);*body=mock_body;*len=mock_length;if(reset_on_get&&mock_body){reset_on_get=0;mock_usb_reset();}return mock_body!=0;}
static void ota_frame_done(void) {assert(!irq_depth&&mock_body);mock_body=0;frames_done++;}
static void draw_text_box(int x,int y,int w,const int *font,const char *s,int color,int align) {
    (void)x;(void)y;(void)w;(void)font;(void)s;(void)color;(void)align;
}
