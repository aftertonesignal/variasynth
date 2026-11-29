#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace variasynth
{
namespace controller
{

/** One MIDI 1.0 channel-voice message with its block-relative position. */
struct ShortMidiMessage
{
    uint8_t  status        = 0U;
    uint8_t  data_one      = 0U;
    uint8_t  data_two      = 0U;
    uint8_t  size          = 0U;
    uint32_t sample_offset = 0U;
};

/**
 * The largest single routing operation is Panic: one CC 120 followed by four
 * compatibility CC 123 messages. The caller drains this batch after every
 * operation, so no audio-thread allocation is required by the routing model.
 */
class MidiBatch
{
  public:
    static constexpr std::size_t kCapacity = 5U;

    void Clear() { size_ = 0U; }
    bool Push(const ShortMidiMessage& message);

    std::size_t Size() const { return size_; }
    bool Empty() const { return size_ == 0U; }
    const ShortMidiMessage& operator[](std::size_t index) const
    {
        return messages_[index];
    }

  private:
    std::array<ShortMidiMessage, kCapacity> messages_ = {};
    std::size_t                             size_     = 0U;
};

/**
 * Fixed-storage MIDI ownership and Part-routing model shared by the JUCE
 * processor and host tests. The selected Part is an editing/target identity;
 * its zero-based receive channel comes from the current Performance map.
 */
class ControllerRouter
{
  public:
    static constexpr uint8_t kPartCount = 4U;
    static constexpr uint8_t kMaximumOutstandingInstancesPerNote = 8U;

    ControllerRouter() { Reset(0U, 0U); }

    void Reset(uint8_t route_part, uint8_t route_channel);
    uint8_t RoutePart() const { return route_part_; }
    uint8_t RouteChannel() const { return route_channel_; }

    /**
     * Releases controller-owned sound on the old Part before committing a new
     * route. A successful no-op route change emits no MIDI.
     */
    bool SetRoute(uint8_t route_part,
                  uint8_t route_channel,
                  MidiBatch& output,
                  uint32_t sample_offset = 0U);

    /** Routes one valid MIDI channel-voice message to its owned Part. */
    bool Process(const ShortMidiMessage& input, MidiBatch& output);

    /** Emits global All Sound Off plus four legacy Part cleanup messages. */
    bool Panic(MidiBatch& output, uint32_t sample_offset = 0U);

  private:
    static constexpr uint8_t kCanceledOwner = 0xfeU;
    static constexpr uint8_t kUnusedOwner   = 0xffU;

    bool IsValidChannelVoice(const ShortMidiMessage& message) const;
    bool HasActiveOwner(uint8_t part) const;
    void MarkPartCanceled(uint8_t part);
    void ClearOwners();
    void PushOwner(uint8_t note, uint8_t part);
    bool PeekOwner(uint8_t note, uint8_t& owner) const;
    void PopOwner(uint8_t note);

    uint8_t route_part_ = 0U;
    uint8_t route_channel_ = 0U;
    std::array<std::array<uint8_t,
                          kMaximumOutstandingInstancesPerNote>,
               128U>
        owners_ = {};
    std::array<uint8_t, 128U> owner_counts_ = {};
};

} // namespace controller
} // namespace variasynth
