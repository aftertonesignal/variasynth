#pragma once

#include <cstdint>

namespace variasynth
{
namespace platform
{

enum class MidiEventType : uint8_t
{
    NoteOn,
    NoteOff,
    ControlChange,
    PitchBend,
    ChannelPressure,
    AllNotesOff,
    GlobalPanic,
    StatePublication,
};

enum class UsbMidiSysExPacketResult : uint8_t
{
    NotSysEx,
    Valid,
    Malformed,
};

struct UsbMidiSysExChunk
{
    uint8_t bytes[3] = {};
    uint8_t count    = 0U;
    bool    ends     = false;
};

struct MidiEvent
{
    MidiEventType type     = MidiEventType::NoteOff;
    // Zero-based source MIDI channel. The Engine resolves it through the
    // current Performance map at the ordered event boundary.
    uint8_t       channel  = 0;
    uint8_t       data_one = 0;
    uint8_t       data_two = 0;
};

inline bool IsHighCostMidiEvent(const MidiEvent& event)
{
    if(event.type != MidiEventType::ControlChange)
        return true;

    // The classifier cannot inspect the Part's selected Structure, so it owns
    // the conservative union of every catalog control that performs an
    // exponential conversion plus every live-voice publication control.
    // Filter contour time (27) and global motion rate (29) convert
    // exponentially; their linear neighbors remain in the total-event class.
    // Structure selection (119) is a cheap future-note tag assignment.
    switch(event.data_one)
    {
        case 1U:
        case 7U:
        case 10U:
        case 16U:
        case 18U:
        case 21U:
        case 23U:
        case 24U:
        case 25U:
        case 27U:
        case 29U:
        case 31U:
        case 74U: return true;
        default: return false;
    }
}

inline bool IsEngineParameterController(uint8_t controller)
{
    switch(controller)
    {
        case 1:
        case 7:
        case 10:
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 23:
        case 24:
        case 25:
        case 26:
        case 27:
        case 28:
        case 29:
        case 30:
        case 31:
        case 74:
        // Structure selection is a cheap future-note tag assignment.
        case 119: return true;
        default: return false;
    }
}

inline bool DecodeUsbMidiPacket(const uint8_t packet[4], MidiEvent& event)
{
    if(packet == nullptr)
        return false;

    const uint8_t status  = packet[1];
    const uint8_t message = status & 0xf0U;
    const uint8_t channel = status & 0x0fU;
    const uint8_t cin     = packet[0] & 0x0fU;
    if((status & 0x80U) == 0U || packet[2] > 0x7fU
       || packet[3] > 0x7fU)
        return false;

    const uint8_t data_one = packet[2] & 0x7fU;
    const uint8_t data_two = packet[3] & 0x7fU;

    // MIDI All Sound Off is global in Variasynth and never depends on the
    // current Performance channel map.
    if(message == 0xb0U && cin == 0x0bU && data_one == 120U)
    {
        event = {MidiEventType::GlobalPanic, 0U, data_one, data_two};
        return true;
    }

    switch(message)
    {
        case 0x80:
            if(cin != 0x08U)
                return false;
            event = {MidiEventType::NoteOff, channel, data_one, data_two};
            return true;

        case 0x90:
            if(cin != 0x09U)
                return false;
            event = {
                data_two == 0U ? MidiEventType::NoteOff
                               : MidiEventType::NoteOn,
                channel,
                data_one,
                data_two,
            };
            return true;

        case 0xb0:
            if(cin != 0x0bU)
                return false;
            if(data_one == 123U)
                event = {
                    MidiEventType::AllNotesOff,
                    channel,
                    data_one,
                    data_two,
                };
            else if(IsEngineParameterController(data_one))
                event = {
                    MidiEventType::ControlChange,
                    channel,
                    data_one,
                    data_two,
                };
            else
                return false;
            return true;

        case 0xe0:
            if(cin != 0x0eU)
                return false;
            event = {
                MidiEventType::PitchBend,
                channel,
                data_one,
                data_two,
            };
            return true;

        case 0xd0:
            if(cin != 0x0dU || packet[3] != 0U)
                return false;
            event = {
                MidiEventType::ChannelPressure,
                channel,
                data_one,
                0U,
            };
            return true;

        default: return false;
    }
}

inline UsbMidiSysExPacketResult DecodeUsbMidiSysExPacket(
    const uint8_t packet[4],
    UsbMidiSysExChunk* chunk)
{
    if(packet == nullptr || chunk == nullptr)
        return UsbMidiSysExPacketResult::Malformed;

    const uint8_t cin = packet[0] & 0x0fU;
    uint8_t count = 0U;
    bool ends = false;
    switch(cin)
    {
        case 0x04U: count = 3U; break;
        case 0x05U: count = 1U; ends = true; break;
        case 0x06U: count = 2U; ends = true; break;
        case 0x07U: count = 3U; ends = true; break;
        case 0x0fU:
            // A single-byte packet carries either a real-time message, which
            // may interleave with SysEx without being part of it, or one byte
            // of a stream that the sender did not parse into SysEx packets.
            if(packet[1] >= 0xf8U)
                return UsbMidiSysExPacketResult::NotSysEx;
            count = 1U;
            ends  = packet[1] == 0xf7U;
            break;
        default: return UsbMidiSysExPacketResult::NotSysEx;
    }

    if((count == 1U && (packet[2] != 0U || packet[3] != 0U))
       || (count == 2U && packet[3] != 0U))
        return UsbMidiSysExPacketResult::Malformed;
    if(ends && packet[count] != 0xf7U)
        return UsbMidiSysExPacketResult::Malformed;

    for(uint8_t index = 0U; index < count; ++index)
    {
        const uint8_t byte = packet[1U + index];
        const bool allowed_start = index == 0U && byte == 0xf0U;
        const bool allowed_end = ends && index + 1U == count
                                 && byte == 0xf7U;
        if(byte > 0x7fU && !allowed_start && !allowed_end)
            return UsbMidiSysExPacketResult::Malformed;
        if(byte == 0xf0U && !allowed_start)
            return UsbMidiSysExPacketResult::Malformed;
    }

    chunk->count = count;
    chunk->ends  = ends;
    for(uint8_t index = 0U; index < count; ++index)
        chunk->bytes[index] = packet[1U + index];
    for(uint8_t index = count; index < 3U; ++index)
        chunk->bytes[index] = 0U;
    return UsbMidiSysExPacketResult::Valid;
}

} // namespace platform
} // namespace variasynth
