/*
 * The stereo UAC2 descriptor is composed from TinyUSB's public descriptor
 * macros and follows the structure of its MIT-licensed microphone examples.
 *
 * TinyUSB copyright (c) 2012-2026, hathach (tinyusb.org), and contributors.
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "stm32h7xx.h"
#include "tusb.h"

#ifndef VARIASYNTH_USB_AUDIO
#define VARIASYNTH_USB_AUDIO 1
#endif
#ifndef VARIASYNTH_MACHINE2_EXPERIMENT
#define VARIASYNTH_MACHINE2_EXPERIMENT 0
#endif

#define USB_VID 0xCAFE
#if VARIASYNTH_MACHINE2_EXPERIMENT
#define USB_PID 0x401A
#elif VARIASYNTH_USB_AUDIO
#define USB_PID 0x4018
#else
#define USB_PID 0x4019
#endif

#if VARIASYNTH_USB_AUDIO
#define AUDIO_CLOCK_ENTITY 0x04
#define AUDIO_INPUT_TERMINAL 0x01
#define AUDIO_OUTPUT_TERMINAL 0x03
#endif

static tusb_desc_device_t const device_descriptor = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,
    .bDeviceClass       = TUSB_CLASS_MISC,
    .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol    = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = USB_VID,
    .idProduct          = USB_PID,
    .bcdDevice          = 0x0001,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01,
};

uint8_t const* tud_descriptor_device_cb(void)
{
    return (uint8_t const*)&device_descriptor;
}

enum
{
#if VARIASYNTH_USB_AUDIO
    ITF_NUM_AUDIO_CONTROL = 0,
    ITF_NUM_AUDIO_STREAMING,
    ITF_NUM_MIDI,
    ITF_NUM_MIDI_STREAMING,
#else
    ITF_NUM_MIDI = 0,
    ITF_NUM_MIDI_STREAMING,
#endif
    ITF_NUM_TOTAL,
};

enum
{
    STRID_LANGID = 0,
    STRID_MANUFACTURER,
    STRID_PRODUCT,
    STRID_SERIAL,
#if VARIASYNTH_USB_AUDIO
    STRID_AUDIO,
#endif
    STRID_MIDI,
};

#if VARIASYNTH_USB_AUDIO
#define AUDIO_STEREO_DESC_LEN                                           \
    (TUD_AUDIO20_DESC_IAD_LEN + TUD_AUDIO20_DESC_STD_AC_LEN             \
     + TUD_AUDIO20_DESC_CS_AC_LEN + TUD_AUDIO20_DESC_CLK_SRC_LEN        \
     + TUD_AUDIO20_DESC_INPUT_TERM_LEN                                  \
     + TUD_AUDIO20_DESC_OUTPUT_TERM_LEN + 2 * TUD_AUDIO20_DESC_STD_AS_LEN \
     + TUD_AUDIO20_DESC_CS_AS_INT_LEN                                   \
     + TUD_AUDIO20_DESC_TYPE_I_FORMAT_LEN                               \
     + TUD_AUDIO20_DESC_STD_AS_ISO_EP_LEN                               \
     + TUD_AUDIO20_DESC_CS_AS_ISO_EP_LEN)

#define AUDIO_STEREO_DESCRIPTOR(_itfnum, _stridx, _epin, _epsize)       \
    TUD_AUDIO20_DESC_IAD(_itfnum, 0x02, _stridx),                       \
        TUD_AUDIO20_DESC_STD_AC(_itfnum, 0x00, _stridx),                \
        TUD_AUDIO20_DESC_CS_AC(                                         \
            0x0200,                                                      \
            AUDIO20_FUNC_MUSICAL_INSTRUMENT,                             \
            TUD_AUDIO20_DESC_CLK_SRC_LEN                                \
                + TUD_AUDIO20_DESC_INPUT_TERM_LEN                       \
                + TUD_AUDIO20_DESC_OUTPUT_TERM_LEN,                     \
            AUDIO20_CTRL_NONE),                                         \
        TUD_AUDIO20_DESC_CLK_SRC(                                       \
            AUDIO_CLOCK_ENTITY,                                         \
            AUDIO20_CLOCK_SOURCE_ATT_INT_FIX_CLK,                       \
            (AUDIO20_CTRL_RW << AUDIO20_CLOCK_SOURCE_CTRL_CLK_FRQ_POS)  \
                | (AUDIO20_CTRL_R                                       \
                   << AUDIO20_CLOCK_SOURCE_CTRL_CLK_VAL_POS),           \
            AUDIO_INPUT_TERMINAL,                                       \
            0x00),                                                       \
        TUD_AUDIO20_DESC_INPUT_TERM(                                    \
            AUDIO_INPUT_TERMINAL,                                       \
            AUDIO_TERM_TYPE_IN_UNDEFINED,                               \
            0x00,                                                        \
            AUDIO_CLOCK_ENTITY,                                         \
            0x02,                                                        \
            AUDIO20_CHANNEL_CONFIG_FRONT_LEFT                           \
                | AUDIO20_CHANNEL_CONFIG_FRONT_RIGHT,                   \
            0x00,                                                        \
            AUDIO20_CTRL_NONE,                                          \
            0x00),                                                       \
        TUD_AUDIO20_DESC_OUTPUT_TERM(                                   \
            AUDIO_OUTPUT_TERMINAL,                                      \
            AUDIO_TERM_TYPE_USB_STREAMING,                              \
            0x00,                                                        \
            AUDIO_INPUT_TERMINAL,                                       \
            AUDIO_CLOCK_ENTITY,                                         \
            AUDIO20_CTRL_NONE,                                          \
            0x00),                                                       \
        TUD_AUDIO20_DESC_STD_AS_INT(                                    \
            (uint8_t)((_itfnum) + 1), 0x00, 0x00, _stridx),             \
        TUD_AUDIO20_DESC_STD_AS_INT(                                    \
            (uint8_t)((_itfnum) + 1), 0x01, 0x01, _stridx),             \
        TUD_AUDIO20_DESC_CS_AS_INT(                                     \
            AUDIO_OUTPUT_TERMINAL,                                      \
            AUDIO20_CTRL_NONE,                                          \
            AUDIO20_FORMAT_TYPE_I,                                      \
            AUDIO20_DATA_FORMAT_TYPE_I_PCM,                             \
            0x02,                                                        \
            AUDIO20_CHANNEL_CONFIG_FRONT_LEFT                           \
                | AUDIO20_CHANNEL_CONFIG_FRONT_RIGHT,                   \
            0x00),                                                       \
        TUD_AUDIO20_DESC_TYPE_I_FORMAT(                                 \
            CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_TX, 24),            \
        TUD_AUDIO20_DESC_STD_AS_ISO_EP(                                 \
            _epin,                                                       \
            (uint8_t)((uint8_t)TUSB_XFER_ISOCHRONOUS                    \
                      | (uint8_t)TUSB_ISO_EP_ATT_ASYNCHRONOUS           \
                      | (uint8_t)TUSB_ISO_EP_ATT_DATA),                 \
            _epsize,                                                     \
            0x01),                                                       \
        TUD_AUDIO20_DESC_CS_AS_ISO_EP(                                  \
            AUDIO20_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK,           \
            AUDIO20_CTRL_NONE,                                          \
            AUDIO20_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED,        \
            0x0000)
#endif

#if VARIASYNTH_USB_AUDIO
#define CONFIG_TOTAL_LEN                                                \
    (TUD_CONFIG_DESC_LEN + AUDIO_STEREO_DESC_LEN + TUD_MIDI_DESC_LEN)
#else
#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_MIDI_DESC_LEN)
#endif

static uint8_t const configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(
        1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 500),

#if VARIASYNTH_USB_AUDIO
    AUDIO_STEREO_DESCRIPTOR(ITF_NUM_AUDIO_CONTROL,
                            STRID_AUDIO,
                            0x81,
                            CFG_TUD_AUDIO_EP_SZ_IN),
#endif

    TUD_MIDI_DESCRIPTOR(
        ITF_NUM_MIDI, STRID_MIDI, 0x02, 0x82, 64),
};

uint8_t const* tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return configuration_descriptor;
}

static char const* const string_descriptors[] = {
    (char const[]){0x09, 0x04},
    "Variasynth Prototype",
#if VARIASYNTH_MACHINE2_EXPERIMENT
    "Variasynth M2 Alpha",
    NULL,
    "M2 Alpha Stereo",
    "M2 Alpha MIDI",
#elif VARIASYNTH_USB_AUDIO
    "Variasynth USB",
    NULL,
    "Variasynth Stereo",
    "Variasynth MIDI",
#else
    "Variasynth Analog",
    NULL,
    "Variasynth Analog MIDI",
#endif
};

static uint16_t string_descriptor[33];

static char HexDigit(uint8_t value)
{
    value &= 0x0f;
    return (char)(value < 10 ? ('0' + value) : ('A' + value - 10));
}

uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t language_id)
{
    (void)language_id;
    size_t character_count = 0;

    if(index == STRID_LANGID)
    {
        memcpy(&string_descriptor[1], string_descriptors[0], 2);
        character_count = 1;
    }
    else if(index == STRID_SERIAL)
    {
        uint32_t const* uid = (uint32_t const*)0x1FF1E800UL;
        for(size_t word = 0; word < 3; ++word)
        {
            for(size_t nibble = 0; nibble < 8; ++nibble)
            {
                const uint8_t shift = (uint8_t)((7U - nibble) * 4U);
                string_descriptor[1 + character_count++]
                    = (uint16_t)HexDigit((uint8_t)(uid[word] >> shift));
            }
        }
    }
    else
    {
        if(index >= TU_ARRAY_SIZE(string_descriptors))
            return NULL;

        char const* text = string_descriptors[index];
        character_count = strlen(text);
        if(character_count > TU_ARRAY_SIZE(string_descriptor) - 1U)
            character_count = TU_ARRAY_SIZE(string_descriptor) - 1U;

        for(size_t character = 0; character < character_count; ++character)
            string_descriptor[1 + character] = (uint16_t)text[character];
    }

    string_descriptor[0]
        = (uint16_t)((TUSB_DESC_STRING << 8)
                     | (2U * character_count + 2U));
    return string_descriptor;
}

#if VARIASYNTH_USB_AUDIO
static uint32_t sample_rate = CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE;
static uint8_t  clock_valid = 1;

bool tud_audio_set_req_entity_cb(uint8_t                      rhport,
                                 tusb_control_request_t const* request,
                                 uint8_t*                     buffer)
{
    (void)rhport;
    const uint8_t entity_id = TU_U16_HIGH(request->wIndex);
    const uint8_t control   = TU_U16_HIGH(request->wValue);

    if(entity_id != AUDIO_CLOCK_ENTITY
       || control != AUDIO20_CS_CTRL_SAM_FREQ
       || request->bRequest != AUDIO20_CS_REQ_CUR
       || request->wLength != sizeof(audio20_control_cur_4_t))
        return false;

    const uint32_t requested
        = (uint32_t)((audio20_control_cur_4_t const*)buffer)->bCur;
    if(requested != CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE)
        return false;

    sample_rate = requested;
    return true;
}

bool tud_audio_get_req_entity_cb(uint8_t                      rhport,
                                 tusb_control_request_t const* request)
{
    const uint8_t entity_id = TU_U16_HIGH(request->wIndex);
    const uint8_t control   = TU_U16_HIGH(request->wValue);

    if(entity_id != AUDIO_CLOCK_ENTITY)
        return false;

    if(control == AUDIO20_CS_CTRL_SAM_FREQ)
    {
        if(request->bRequest == AUDIO20_CS_REQ_CUR)
        {
            return tud_audio_buffer_and_schedule_control_xfer(
                rhport, request, &sample_rate, sizeof(sample_rate));
        }

        if(request->bRequest == AUDIO20_CS_REQ_RANGE)
        {
            audio20_control_range_4_n_t(1) range;
            range.wNumSubRanges       = 1;
            range.subrange[0].bMin    = CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE;
            range.subrange[0].bMax    = CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE;
            range.subrange[0].bRes    = 0;
            return tud_audio_buffer_and_schedule_control_xfer(
                rhport, request, &range, sizeof(range));
        }
    }
    else if(control == AUDIO20_CS_CTRL_CLK_VALID
            && request->bRequest == AUDIO20_CS_REQ_CUR)
    {
        return tud_control_xfer(
            rhport, request, &clock_valid, sizeof(clock_valid));
    }

    return false;
}
#endif
