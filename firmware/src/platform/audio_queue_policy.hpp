#pragma once

#include <cstdint>

namespace variasynth
{
namespace platform
{

struct AudioQueuePolicy
{
    static constexpr uint16_t kFramesPerPacket   = 48;
    static constexpr uint16_t kTargetQueueFrames = 144;
    static constexpr uint8_t  kMaximumTopUpPackets = 3;

    static uint8_t TopUpPacketCount(bool     streaming,
                                    uint16_t queued_frames,
                                    uint16_t writable_frames)
    {
        if(!streaming || queued_frames >= kTargetQueueFrames
           || writable_frames < kFramesPerPacket)
            return 0;

        const uint16_t missing_frames
            = static_cast<uint16_t>(kTargetQueueFrames - queued_frames);
        uint16_t packets = static_cast<uint16_t>(
            (missing_frames + kFramesPerPacket - 1U) / kFramesPerPacket);
        const uint16_t writable_packets
            = static_cast<uint16_t>(writable_frames / kFramesPerPacket);
        if(packets > writable_packets)
            packets = writable_packets;
        if(packets > kMaximumTopUpPackets)
            packets = kMaximumTopUpPackets;
        return static_cast<uint8_t>(packets);
    }
};

} // namespace platform
} // namespace variasynth
