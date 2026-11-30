/* Original VIBEWARE owner-assessment hardware reference.
 * No settings, MIDI synthesis, companion or external input needed. */
#define APP_NAME "FM-1 REFERENCE"
#include "platform.c"
#include "reference_runtime.h"
#if BOARD_SMK37 || FS != 44100u || FM1_TICKS_PER_US != 24u
#error Wrong reference board or timebase
#endif
#if !VIBEWARE_MFLASHER_ONLY
#error Assessment reference requires VIBEWARE_MFLASHER_ONLY=1
#endif
static RefRuntime tone;
static volatile uint32_t reference_command;
static volatile uint32_t reference_last_ticks, reference_worst_ticks, reference_overruns;
#define REFERENCE_BUDGET_TICKS ((uint32_t)((UINT64_C(1000000) * FM1_TICKS_PER_US * HALF_FRAMES) / FS))
static void app_audio(int32_t *out, uint32_t n) {
    uint32_t started = fm1_ticks();
    ref_audio(&tone, reference_command, out, n);
    uint32_t elapsed = fm1_ticks() - started;
    reference_last_ticks = elapsed;
    if (elapsed > reference_worst_ticks) reference_worst_ticks = elapsed;
    if (elapsed > REFERENCE_BUDGET_TICKS && reference_overruns != UINT32_MAX) ++reference_overruns;
}
static void reference_hex(char *dst, uint32_t value, unsigned count) {
    for (unsigned i = 0; i < count; ++i) dst[count - i - 1u] = "0123456789ABCDEF"[(value >> (4u * i)) & 15u];
}
static void reference_decimal(char *dst, uint32_t value, unsigned count) {
    for (unsigned i = 0; i < count; ++i) { dst[count - i - 1u] = (char)('0' + value % 10u); value /= 10u; }
}
static int32_t reference_encoder(int32_t value, int32_t delta) {
    if (delta > 999 - value) return 999;
    if (delta < -999 - value) return -999;
    return value + delta;
}
static void reference_signed(char *dst, int32_t value) {
    dst[0] = value < 0 ? '-' : '+';
    reference_decimal(dst + 1, (uint32_t)(value < 0 ? -value : value), 3);
}
static void app_main(void) {
    uint32_t command = REF_PANIC, shown_ms = UINT32_MAX - 100u;
    int32_t knobs[3] = {0, 0, 0};
    reference_command = command;
    for (;;) {
        platform_poll();
        uint32_t released, buttons = fm1_input_edges(&released);
        if (buttons & (1u << BTN_PLAY)) command = (command & REF_PLAY) ? 0u : REF_PLAY;
        if (buttons & (1u << BTN_HOME)) command = REF_PANIC;
        reference_command = command; /* one aligned word, audio consumer only */
        knobs[0] = reference_encoder(knobs[0], fm1_enc_take(ENC_KNOB1));
        knobs[1] = reference_encoder(knobs[1], fm1_enc_take(ENC_KNOB2));
        knobs[2] = reference_encoder(knobs[2], fm1_enc_take(ENC_KNOB3));
        if ((uint32_t)(fm1_ms - shown_ms) < 100u) continue;
        shown_ms = fm1_ms;
        uint32_t lock = irq_save();
        uint32_t keys = fm1_in.notes, panel_buttons = fm1_in.buttons;
        uint32_t last = reference_last_ticks / FM1_TICKS_PER_US;
        uint32_t worst = reference_worst_ticks / FM1_TICKS_PER_US, over = reference_overruns;
        irq_restore(lock);
        char panel[] = "N:0000000 B:0000";
        char controls[] = "K1 +000 K2 +000";
        char control3[] = "K3 +000 / RAM ONLY";
        char timing[] = "DSP US 000000 / 000000";
        char overruns[] = "DSP OVER BUDGET 000000";
        reference_hex(panel + 2, keys, 7); reference_hex(panel + 12, panel_buttons, 4);
        reference_signed(controls + 3, knobs[0]); reference_signed(controls + 11, knobs[1]);
        reference_signed(control3 + 3, knobs[2]);
        reference_decimal(timing + 7, last > 999999u ? 999999u : last, 6);
        reference_decimal(timing + 16, worst > 999999u ? 999999u : worst, 6);
        reference_decimal(overruns + 16, over > 999999u ? 999999u : over, 6);
        draw_text_box(0, 8, 240, &FONT_L, "FM-1 REFERENCE", C_WHITE, 1);
        draw_text_box(0, 48, 240, &FONT_S, command & REF_PLAY ? "440 HZ / LOW LEVEL" : "SILENT / PLAY FOR TONE", C_WHITE, 1);
        draw_text_box(0, 74, 240, &FONT_S, panel, C_WHITE, 1);
        draw_text_box(0, 98, 240, &FONT_S, controls, C_WHITE, 1);
        draw_text_box(0, 122, 240, &FONT_S, control3, C_WHITE, 1);
        draw_text_box(0, 146, 240, &FONT_S, timing, C_WHITE, 1);
        draw_text_box(0, 170, 240, &FONT_S, overruns, C_WHITE, 1);
        draw_text_box(0, 194, 240, &FONT_S, "PLAY TONE / HOME MUTE", C_WHITE, 1);
        draw_text_box(0, 218, 240, &FONT_S, "OCT- BOOT: USB RESCUE", C_WHITE, 1);
    }
}
