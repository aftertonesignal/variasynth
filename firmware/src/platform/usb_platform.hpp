#pragma once

#include <cstdint>

namespace variasynth
{
namespace platform
{

struct UsbAudioDiagnostics
{
    uint32_t zero_packet_count       = 0;
    uint32_t forty_seven_frame_count = 0;
    uint32_t forty_eight_frame_count = 0;
    uint32_t forty_nine_frame_count  = 0;
    uint32_t unexpected_packet_count = 0;
    uint32_t rejected_write_count    = 0;
    uint16_t minimum_fifo_frames     = 0;
    uint16_t maximum_fifo_frames     = 0;
    uint16_t current_fifo_frames     = 0;
};

bool InitUsbDevice();
bool IsAudioStreaming();
uint16_t QueuedAudioFrames();
uint16_t WritableAudioFrames();
bool QueueAudioFrames(const int32_t* interleaved_samples,
                      uint16_t       frame_count);
UsbAudioDiagnostics AudioDiagnostics();

} // namespace platform
} // namespace variasynth
