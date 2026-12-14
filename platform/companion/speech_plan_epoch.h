/* SPDX-License-Identifier: MIT */
#ifndef VW_SPEECH_PLAN_EPOCH_H
#define VW_SPEECH_PLAN_EPOCH_H
/* Speech apply callbacks run inside the service's foreground IRQ exclusion.
 * No command/event/endpoint mutation may occur during the unlocked interval.
 * The pinned Dinghy IRQ helpers are deliberately non-nestable. */
typedef struct { uint32_t reset, config; } SpeechPlanEpoch;
static SpeechPlanEpoch speech_plan_begin(void) {
    SpeechPlanEpoch epoch={*(volatile uint32_t *)&usb.resets,cyd_config_epoch};
    irq_restore(0u);
    return epoch;
}
static int speech_plan_end(SpeechPlanEpoch epoch) {
    (void)irq_save();
    return *(volatile uint8_t *)&usb.config &&
        epoch.reset==*(volatile uint32_t *)&usb.resets && epoch.config==cyd_config_epoch;
}
#endif
