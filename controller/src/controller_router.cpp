#include "controller_router.hpp"

namespace variasynth
{
namespace controller
{

constexpr std::size_t MidiBatch::kCapacity;
constexpr uint8_t ControllerRouter::kPartCount;
constexpr uint8_t ControllerRouter::kMaximumOutstandingInstancesPerNote;
constexpr uint8_t ControllerRouter::kCanceledOwner;
constexpr uint8_t ControllerRouter::kUnusedOwner;

namespace
{

ShortMidiMessage ControlChange(uint8_t part,
                               uint8_t controller,
                               uint8_t value,
                               uint32_t sample_offset)
{
    return {
        static_cast<uint8_t>(0xb0U | part),
        controller,
        value,
        3U,
        sample_offset,
    };
}

} // namespace

bool MidiBatch::Push(const ShortMidiMessage& message)
{
    if(size_ >= kCapacity)
        return false;
    messages_[size_++] = message;
    return true;
}

void ControllerRouter::Reset(uint8_t route_part, uint8_t route_channel)
{
    route_part_ = route_part < kPartCount ? route_part : 0U;
    route_channel_ = route_channel < 16U ? route_channel : route_part_;
    ClearOwners();
}

bool ControllerRouter::SetRoute(uint8_t route_part,
                                uint8_t route_channel,
                                MidiBatch& output,
                                uint32_t sample_offset)
{
    if(route_part >= kPartCount || route_channel >= 16U)
        return false;
    if(route_part == route_part_ && route_channel == route_channel_)
        return true;

    const uint8_t previous_channel = route_channel_;
    if(route_channel != previous_channel
       && HasActiveOwner(previous_channel)
       && !output.Push(
           ControlChange(previous_channel, 123U, 0U, sample_offset)))
        return false;

    // Retain canceled tokens until their matching input note-offs arrive. A
    // late note-off can then be consumed instead of releasing a newly started
    // same-pitch note on the new Part.
    if(route_channel != previous_channel)
        MarkPartCanceled(previous_channel);
    route_part_ = route_part;
    route_channel_ = route_channel;
    return true;
}

bool ControllerRouter::Process(const ShortMidiMessage& input,
                               MidiBatch& output)
{
    if(!IsValidChannelVoice(input))
        return false;

    const uint8_t message = input.status & 0xf0U;
    const uint8_t data_one = input.data_one;
    const uint8_t data_two = input.data_two;

    if(message == 0xb0U && data_one == 120U)
        return Panic(output, input.sample_offset);

    if((message == 0x80U || (message == 0x90U && data_two == 0U))
       && data_one < 128U)
    {
        uint8_t owner = kUnusedOwner;
        if(PeekOwner(data_one, owner))
        {
            if(owner == kCanceledOwner)
            {
                PopOwner(data_one);
                return true;
            }

            ShortMidiMessage routed = input;
            routed.status = static_cast<uint8_t>(message | owner);
            if(!output.Push(routed))
                return false;
            PopOwner(data_one);
            return true;
        }
    }

    ShortMidiMessage routed = input;
    routed.status = static_cast<uint8_t>(message | route_channel_);
    if(!output.Push(routed))
        return false;

    if(message == 0x90U && data_two != 0U)
        PushOwner(data_one, route_channel_);
    else if(message == 0xb0U && data_one == 123U)
        MarkPartCanceled(route_channel_);

    return true;
}

bool ControllerRouter::Panic(MidiBatch& output, uint32_t sample_offset)
{
    if(output.Size() + 5U > MidiBatch::kCapacity)
        return false;

    if(!output.Push(ControlChange(0U, 120U, 0U, sample_offset)))
        return false;
    for(uint8_t part = 0U; part < kPartCount; ++part)
    {
        if(!output.Push(ControlChange(part, 123U, 0U, sample_offset)))
            return false;
    }
    ClearOwners();
    return true;
}

bool ControllerRouter::IsValidChannelVoice(
    const ShortMidiMessage& message) const
{
    if(message.status < 0x80U || message.status >= 0xf0U)
        return false;
    if(message.data_one >= 128U || message.data_two >= 128U)
        return false;

    const uint8_t type = message.status & 0xf0U;
    const uint8_t expected_size
        = (type == 0xc0U || type == 0xd0U) ? 2U : 3U;
    return message.size == expected_size;
}

bool ControllerRouter::HasActiveOwner(uint8_t part) const
{
    for(std::size_t note = 0U; note < owners_.size(); ++note)
    {
        for(uint8_t index = 0U; index < owner_counts_[note]; ++index)
        {
            if(owners_[note][index] == part)
                return true;
        }
    }
    return false;
}

void ControllerRouter::MarkPartCanceled(uint8_t part)
{
    for(std::size_t note = 0U; note < owners_.size(); ++note)
    {
        for(uint8_t index = 0U; index < owner_counts_[note]; ++index)
        {
            if(owners_[note][index] == part)
                owners_[note][index] = kCanceledOwner;
        }
    }
}

void ControllerRouter::ClearOwners()
{
    for(std::size_t note = 0U; note < owners_.size(); ++note)
    {
        owners_[note].fill(kUnusedOwner);
        owner_counts_[note] = 0U;
    }
}

void ControllerRouter::PushOwner(uint8_t note, uint8_t part)
{
    uint8_t& count = owner_counts_[note];
    if(count == kMaximumOutstandingInstancesPerNote)
    {
        for(uint8_t index = 1U; index < count; ++index)
            owners_[note][index - 1U] = owners_[note][index];
        --count;
    }
    owners_[note][count++] = part;
}

bool ControllerRouter::PeekOwner(uint8_t note, uint8_t& owner) const
{
    if(owner_counts_[note] == 0U)
        return false;
    owner = owners_[note][0U];
    return true;
}

void ControllerRouter::PopOwner(uint8_t note)
{
    uint8_t& count = owner_counts_[note];
    if(count == 0U)
        return;
    for(uint8_t index = 1U; index < count; ++index)
        owners_[note][index - 1U] = owners_[note][index];
    --count;
    owners_[note][count] = kUnusedOwner;
}

} // namespace controller
} // namespace variasynth
