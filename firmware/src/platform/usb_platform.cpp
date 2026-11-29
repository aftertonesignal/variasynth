#include "platform/usb_platform.hpp"

#include <cstdint>
#include <limits>

#include "stm32h7xx_hal.h"
#include "tusb.h"

namespace
{

constexpr uint8_t kAudioStreamingInterface = 1;
constexpr uint16_t kBytesPerAudioFrame      = 8;
constexpr uint16_t kFortySevenFrameBytes    = 47 * kBytesPerAudioFrame;
constexpr uint16_t kFortyEightFrameBytes    = 48 * kBytesPerAudioFrame;
constexpr uint16_t kFortyNineFrameBytes     = 49 * kBytesPerAudioFrame;

volatile bool audio_streaming = false;
volatile bool ignore_priming_zero_packet = false;

volatile uint32_t zero_packet_count       = 0;
volatile uint32_t forty_seven_frame_count = 0;
volatile uint32_t forty_eight_frame_count = 0;
volatile uint32_t forty_nine_frame_count  = 0;
volatile uint32_t unexpected_packet_count = 0;
volatile uint32_t rejected_write_count    = 0;
volatile uint16_t minimum_fifo_frames
    = std::numeric_limits<uint16_t>::max();
volatile uint16_t maximum_fifo_frames = 0;
volatile uint16_t current_fifo_frames = 0;

void ResetAudioDiagnostics()
{
    zero_packet_count       = 0;
    forty_seven_frame_count = 0;
    forty_eight_frame_count = 0;
    forty_nine_frame_count  = 0;
    unexpected_packet_count = 0;
    rejected_write_count    = 0;
    minimum_fifo_frames     = std::numeric_limits<uint16_t>::max();
    maximum_fifo_frames     = 0;
    current_fifo_frames     = 0;
}

void ObserveFifoLevel()
{
    tu_fifo_t* fifo = tud_audio_get_ep_in_ff();
    if(fifo == nullptr)
        return;

    const uint16_t frames
        = static_cast<uint16_t>(tu_fifo_count(fifo) / kBytesPerAudioFrame);
    current_fifo_frames = frames;
    if(frames < minimum_fifo_frames)
        minimum_fifo_frames = frames;
    if(frames > maximum_fifo_frames)
        maximum_fifo_frames = frames;
}

} // namespace

namespace variasynth
{
namespace platform
{

bool InitUsbDevice()
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {};
    gpio.Pin               = GPIO_PIN_11 | GPIO_PIN_12;
    gpio.Mode              = GPIO_MODE_AF_PP;
    gpio.Pull              = GPIO_NOPULL;
    gpio.Speed             = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate         = GPIO_AF10_OTG2_FS;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    HAL_PWREx_EnableUSBVoltageDetector();
    __HAL_RCC_USB_OTG_FS_CLK_ENABLE();

    HAL_NVIC_SetPriority(OTG_FS_IRQn, 4, 0);

    tud_configure_dwc2_t controller_configuration
        = CFG_TUD_CONFIGURE_DWC2_DEFAULT;
    controller_configuration.vbus_sensing = true;
    if(!tud_configure(
           BOARD_TUD_RHPORT, TUD_CFGID_DWC2, &controller_configuration))
        return false;

    const tusb_rhport_init_t device_configuration = {
        TUSB_ROLE_DEVICE,
        TUSB_SPEED_FULL,
    };
    return tusb_init(BOARD_TUD_RHPORT, &device_configuration);
}

bool IsAudioStreaming()
{
    return audio_streaming;
}

uint16_t QueuedAudioFrames()
{
    tu_fifo_t* fifo = tud_audio_get_ep_in_ff();
    if(fifo == nullptr)
        return 0;
    return static_cast<uint16_t>(
        tu_fifo_count(fifo) / kBytesPerAudioFrame);
}

uint16_t WritableAudioFrames()
{
    tu_fifo_t* fifo = tud_audio_get_ep_in_ff();
    if(fifo == nullptr)
        return 0;
    return static_cast<uint16_t>(
        tu_fifo_remaining(fifo) / kBytesPerAudioFrame);
}

bool QueueAudioFrames(const int32_t* interleaved_samples,
                      uint16_t       frame_count)
{
    tu_fifo_t* fifo = tud_audio_get_ep_in_ff();
    if(fifo == nullptr || interleaved_samples == nullptr)
    {
        ++rejected_write_count;
        return false;
    }
    if(frame_count
       > std::numeric_limits<uint16_t>::max() / kBytesPerAudioFrame)
    {
        ++rejected_write_count;
        return false;
    }

    const uint16_t bytes
        = static_cast<uint16_t>(frame_count * kBytesPerAudioFrame);
    if(tu_fifo_remaining(fifo) < bytes)
    {
        ++rejected_write_count;
        return false;
    }

    const bool written
        = tud_audio_write(interleaved_samples, bytes) == bytes;
    if(!written)
        ++rejected_write_count;
    ObserveFifoLevel();
    return written;
}

UsbAudioDiagnostics AudioDiagnostics()
{
    UsbAudioDiagnostics result;
    result.zero_packet_count       = zero_packet_count;
    result.forty_seven_frame_count = forty_seven_frame_count;
    result.forty_eight_frame_count = forty_eight_frame_count;
    result.forty_nine_frame_count  = forty_nine_frame_count;
    result.unexpected_packet_count = unexpected_packet_count;
    result.rejected_write_count    = rejected_write_count;
    result.minimum_fifo_frames
        = minimum_fifo_frames == std::numeric_limits<uint16_t>::max()
              ? 0
              : minimum_fifo_frames;
    result.maximum_fifo_frames = maximum_fifo_frames;
    result.current_fifo_frames = current_fifo_frames;
    return result;
}

} // namespace platform
} // namespace variasynth

extern "C"
{

void OTG_FS_IRQHandler(void)
{
    tusb_int_handler(BOARD_TUD_RHPORT, true);
}

bool tud_audio_set_itf_cb(uint8_t                      rhport,
                          tusb_control_request_t const* request)
{
    (void)rhport;
    if(TU_U16_LOW(request->wIndex) == kAudioStreamingInterface)
    {
        const bool starting = TU_U16_LOW(request->wValue) != 0U;
        if(starting)
        {
            tud_audio_clear_ep_in_ff();
            tu_fifo_t* fifo = tud_audio_get_ep_in_ff();
            if(fifo != nullptr)
                tu_fifo_set_overwritable(fifo, false);
            ResetAudioDiagnostics();
            ignore_priming_zero_packet = true;
        }
        audio_streaming = starting;
    }
    return true;
}

bool tud_audio_set_itf_close_ep_cb(
    uint8_t rhport, tusb_control_request_t const* request)
{
    (void)rhport;
    if(TU_U16_LOW(request->wIndex) == kAudioStreamingInterface)
        audio_streaming = false;
    return true;
}

bool tud_audio_tx_done_isr(uint8_t  rhport,
                           uint16_t n_bytes_sent,
                           uint8_t  function_id,
                           uint8_t  endpoint,
                           uint8_t  alternate_setting)
{
    (void)rhport;
    (void)function_id;
    (void)endpoint;
    (void)alternate_setting;

    if(n_bytes_sent == 0)
    {
        if(ignore_priming_zero_packet)
            ignore_priming_zero_packet = false;
        else
            ++zero_packet_count;
    }
    else if(n_bytes_sent == kFortySevenFrameBytes)
        ++forty_seven_frame_count;
    else if(n_bytes_sent == kFortyEightFrameBytes)
        ++forty_eight_frame_count;
    else if(n_bytes_sent == kFortyNineFrameBytes)
        ++forty_nine_frame_count;
    else
        ++unexpected_packet_count;

    ObserveFifoLevel();
    return true;
}

uint32_t tusb_time_millis_api(void)
{
    return HAL_GetTick();
}

}
