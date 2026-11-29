#pragma once

#include "platform/spsc_queue.hpp"
#include "protocol/state_protocol.hpp"

#include <CoreMIDI/CoreMIDI.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

namespace variasynth
{
namespace controller
{

static constexpr std::size_t kCoreMidiPacketStorageBytes = 2048U;
static constexpr std::size_t kCoreMidiSysExChunkBytes = 255U;

bool BuildCoreMidiPacketList(const uint8_t* bytes,
                             std::size_t size,
                             uint8_t* storage,
                             std::size_t storage_size,
                             MIDIPacketList** output);

enum class CoreMidiOpenResult : uint8_t
{
    Ready,
    InvalidSelection,
    NoMatchingEndpoint,
    AmbiguousEndpoint,
    PortFailure,
};

struct CoreMidiEndpointInfo
{
    std::string source_name;
    std::string destination_name;
    uint32_t source_index = 0U;
    uint32_t destination_index = 0U;
};

/**
 * One CoreMIDI source/destination pair for the typed state protocol.
 *
 * This class is host-only and never render-reachable. Its fixed receive queue
 * has one CoreMIDI callback producer and one controller/probe consumer. SysEx
 * output is packetized at 255-byte boundaries so every packet ends on the
 * USB-MIDI transport's three-byte event boundary.
 */
class CoreMidiDuplex
{
  public:
    CoreMidiDuplex() = default;
    ~CoreMidiDuplex();

    CoreMidiOpenResult Open(const std::string& device_name,
                            uint32_t occurrence,
                            bool require_unique,
                            CoreMidiEndpointInfo* info = nullptr);
    void Close();

    bool IsOpen() const { return client_ != 0 && input_port_ != 0
                                 && output_port_ != 0 && source_ != 0
                                 && destination_ != 0; }
    bool EndpointsStillMatch(const std::string& device_name,
                             uint32_t occurrence,
                             bool require_unique) const;
    bool Send(const protocol::Frame& frame);
    bool SendBytes(const uint8_t* bytes, std::size_t size);
    bool PopFrame(protocol::Frame* output);
    bool WaitForFrame(
        protocol::Frame* output,
        const std::chrono::steady_clock::time_point& deadline);

    uint32_t RejectedTransfers() const
    {
        return rejected_.load(std::memory_order_acquire);
    }

  private:
    static void ReadCallback(const MIDIPacketList* packet_list,
                             void*,
                             void* source_context);

    MIDIClientRef client_ = 0;
    MIDIPortRef input_port_ = 0;
    MIDIPortRef output_port_ = 0;
    MIDIEndpointRef source_ = 0;
    MIDIEndpointRef destination_ = 0;
    protocol::SysExStreamDecoder decoder_;
    platform::SpscQueue<protocol::Frame, 4U> completed_;
    std::atomic<uint32_t> rejected_{0U};
    std::mutex wait_mutex_;
    std::condition_variable wake_;

    CoreMidiDuplex(const CoreMidiDuplex&) = delete;
    CoreMidiDuplex& operator=(const CoreMidiDuplex&) = delete;
};

} // namespace controller
} // namespace variasynth
