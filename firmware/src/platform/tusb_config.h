#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef BOARD_TUD_RHPORT
#define BOARD_TUD_RHPORT 0
#endif

#ifndef BOARD_TUD_MAX_SPEED
#define BOARD_TUD_MAX_SPEED OPT_MODE_FULL_SPEED
#endif

#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU must be defined by the firmware build
#endif

#define CFG_TUSB_OS OPT_OS_NONE
#define CFG_TUSB_DEBUG 0

#define CFG_TUD_ENABLED 1
#define CFG_TUD_MAX_SPEED BOARD_TUD_MAX_SPEED
#define CFG_TUD_VBUS_DETECT_HW 1

#define CFG_TUD_ENDPOINT0_SIZE 64

#ifndef VARIASYNTH_USB_AUDIO
#define VARIASYNTH_USB_AUDIO 1
#endif

#define CFG_TUD_AUDIO VARIASYNTH_USB_AUDIO
#define CFG_TUD_CDC 0
#define CFG_TUD_HID 0
#define CFG_TUD_MIDI 1
#define CFG_TUD_MSC 0
#define CFG_TUD_VENDOR 0

#if CFG_TUD_AUDIO
#define CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE 48000
#define CFG_TUD_AUDIO_ENABLE_EP_IN 1
#define CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX 4
#define CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX 2
#define CFG_TUD_AUDIO_EP_SZ_IN                                           \
    TUD_AUDIO_EP_SIZE(false,                                             \
                      CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE,                   \
                      CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX,         \
                      CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX)
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX CFG_TUD_AUDIO_EP_SZ_IN
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ (4 * CFG_TUD_AUDIO_EP_SZ_IN)
#define CFG_TUD_AUDIO_EP_IN_FLOW_CONTROL 1
#endif

#define CFG_TUD_MIDI_RX_BUFSIZE 64
#define CFG_TUD_MIDI_TX_BUFSIZE 64
#define CFG_TUD_MIDI_RX_EPSIZE 64
#define CFG_TUD_MIDI_TX_EPSIZE 64

#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))

#ifdef __cplusplus
}
#endif
