/* SPDX-License-Identifier: MIT */
#ifndef VW_SPEECH_PLAN_EPOCH_H
#define VW_SPEECH_PLAN_EPOCH_H
/* Speech apply callbacks run inside the service's foreground IRQ exclusion.
 * No command/event/endpoint mutation may occur during the unlocked interval.
 * Local MIDI/panel commands have no transport epoch or held lock.
 * The pinned Dinghy IRQ helpers are deliberately non-nestable. */
typedef struct { uint32_t reset, config; int remote; } SpeechPlanEpoch;
static SpeechPlanEpoch speech_plan_begin(int remote) {
    SpeechPlanEpoch epoch={0,0,remote};
    if(!remote)return epoch;
    epoch.reset=*(volatile uint32_t *)&usb.resets;epoch.config=cyd_config_epoch;
    irq_restore(0u);
    return epoch;
}
static int speech_plan_end(SpeechPlanEpoch epoch) {
    if(!epoch.remote)return 1;
    (void)irq_save();
    return *(volatile uint8_t *)&usb.config &&
        epoch.reset==*(volatile uint32_t *)&usb.resets && epoch.config==cyd_config_epoch;
}
#endif
