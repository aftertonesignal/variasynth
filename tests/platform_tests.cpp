#include "dsp/primitives.hpp"
#include "platform/audio_queue_policy.hpp"
#include "platform/midi_event.hpp"
#include "platform/request_response_mailbox.hpp"
#include "platform/spsc_queue.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace
{

int failures = 0;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

void TestAudioQueuePolicyIsBoundedAndFrameAtomic()
{
    using Policy = variasynth::platform::AudioQueuePolicy;

    Expect(Policy::TopUpPacketCount(false, 0, 196) == 0,
           "a stopped USB stream must not render queue-ahead audio");
    Expect(Policy::TopUpPacketCount(true, 144, 52) == 0,
           "a queue at its target must not be topped up");
    Expect(Policy::TopUpPacketCount(true, 0, 196) == 3,
           "an empty queue should receive the bounded three-packet prefill");
    Expect(Policy::TopUpPacketCount(true, 143, 53) == 1,
           "a queue just below target should receive one whole packet");
    Expect(Policy::TopUpPacketCount(true, 0, 95) == 1,
           "top-up must be limited by whole writable packets");
    Expect(Policy::TopUpPacketCount(true, 0, 47) == 0,
           "top-up must never request a partial stereo packet");

    bool bounded      = true;
    bool frame_atomic = true;
    for(uint16_t queued = 0; queued <= 196; ++queued)
    {
        for(uint16_t writable = 0; writable <= 196; ++writable)
        {
            const uint8_t packets
                = Policy::TopUpPacketCount(true, queued, writable);
            bounded = bounded && packets <= Policy::kMaximumTopUpPackets;
            frame_atomic
                = frame_atomic
                  && static_cast<uint16_t>(
                         packets * Policy::kFramesPerPacket)
                         <= writable;
        }
    }
    Expect(bounded, "queue top-up must remain statically bounded");
    Expect(frame_atomic,
           "queue top-up must never exceed whole-frame writable space");
}

void TestSpscQueueIsBoundedAndOrdered()
{
    variasynth::platform::SpscQueue<uint32_t, 4> queue;
    uint32_t value = 0;

    Expect(queue.Size() == 0, "a new SPSC queue must be empty");
    Expect(!queue.Pop(value), "an empty SPSC queue must not pop");
    Expect(queue.Push(10) && queue.Push(11) && queue.Push(12)
               && queue.Push(13),
           "an SPSC queue must accept exactly its declared capacity");
    Expect(queue.Peek(value) && value == 10 && queue.Size() == 4,
           "consumer lookahead must not retire the oldest value");
    Expect(queue.Size() == 4,
           "a full SPSC queue must report its declared capacity");
    Expect(!queue.Push(14), "an SPSC queue must reject overflow");

    Expect(queue.Pop(value) && value == 10,
           "an SPSC queue must preserve FIFO order");
    Expect(queue.Pop(value) && value == 11,
           "an SPSC queue must preserve FIFO order across reads");
    Expect(queue.Push(14) && queue.Push(15),
           "an SPSC queue must accept wrapped writes");
    Expect(queue.Pop(value) && value == 12,
           "an SPSC queue must preserve FIFO order across wrap");
    Expect(queue.Pop(value) && value == 13,
           "an SPSC queue must retain pre-wrap values");
    Expect(queue.Pop(value) && value == 14,
           "an SPSC queue must expose the first wrapped value");
    Expect(queue.Pop(value) && value == 15,
           "an SPSC queue must expose the second wrapped value");
    Expect(!queue.Pop(value), "an exhausted SPSC queue must become empty");

    Expect(queue.Push(20) && queue.Push(21) && queue.Push(22),
           "an SPSC queue must accept values before discard");
    Expect(queue.ConsumerDiscardAll() == 3,
           "consumer resync must report all discarded values");
    Expect(queue.Size() == 0 && !queue.Pop(value),
           "consumer resync must leave the queue empty");
    Expect(queue.Push(23) && queue.Pop(value) && value == 23,
           "an SPSC queue must remain usable after resync");
}

void TestRequestResponseMailboxLifecycle()
{
    struct Request
    {
        uint32_t transaction;
        uint32_t words[8];
    };
    struct Result
    {
        bool accepted;
        uint32_t generation;
    };
    variasynth::platform::RequestResponseMailbox<Request, Result> mailbox;

    const Request first = {17U, {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U}};
    const Request second = {18U, {9U, 10U, 11U, 12U, 13U, 14U, 15U, 16U}};
    const Request* consumed = nullptr;
    const Request* completed = nullptr;
    Result result = {};

    Expect(!mailbox.Busy() && mailbox.ProducerSubmit(first)
               && mailbox.Busy(),
           "mailbox producer must publish one complete request");
    Expect(!mailbox.ProducerSubmit(second),
           "mailbox must fail closed while one transaction is outstanding");
    Expect(mailbox.ConsumerAcquire(&consumed)
               && consumed != nullptr && consumed->transaction == 17U
               && consumed->words[7] == 8U,
           "mailbox consumer must acquire the exact published request");
    Expect(!mailbox.ProducerCancelSubmitted()
               && !mailbox.ConsumerAcquire(&consumed),
           "owned mailbox storage must not be cancelled or acquired twice");
    Expect(mailbox.ConsumerPublish({true, 44U})
               && !mailbox.ConsumerPublish({false, 0U}),
           "mailbox consumer must publish exactly one result");
    Expect(mailbox.ProducerAcquireResult(&completed, &result)
               && completed != nullptr && completed->transaction == 17U
               && result.accepted && result.generation == 44U,
           "producer must observe matching immutable request and result");
    Expect(mailbox.Busy() && mailbox.ProducerReleaseResult()
               && !mailbox.Busy(),
           "mailbox storage must return to idle only after result release");

    Expect(mailbox.ProducerSubmit(second)
               && mailbox.ProducerCancelSubmitted() && !mailbox.Busy(),
           "producer may recover a submitted request before consumer ownership");
    Expect(!mailbox.ProducerCancelSubmitted()
               && !mailbox.ProducerAcquireResult(&completed, &result)
               && !mailbox.ProducerReleaseResult(),
           "idle mailbox must reject phase-inappropriate operations");
}

void TestUsbMidiPacketDecode()
{
    using variasynth::platform::DecodeUsbMidiPacket;
    using variasynth::platform::MidiEvent;
    using variasynth::platform::MidiEventType;

    MidiEvent event;

    const uint8_t note_on[4] = {0x09, 0x91, 60, 100};
    Expect(DecodeUsbMidiPacket(note_on, event)
               && event.type == MidiEventType::NoteOn && event.channel == 1
               && event.data_one == 60 && event.data_two == 100,
           "USB MIDI note-on must decode onto the matching Part");

    const uint8_t zero_velocity[4] = {0x09, 0x92, 61, 0};
    Expect(DecodeUsbMidiPacket(zero_velocity, event)
               && event.type == MidiEventType::NoteOff && event.channel == 2
               && event.data_one == 61,
           "zero-velocity note-on must decode as note-off");

    const uint8_t note_off[4] = {0x08, 0x83, 62, 64};
    Expect(DecodeUsbMidiPacket(note_off, event)
               && event.type == MidiEventType::NoteOff && event.channel == 3
               && event.data_one == 62 && event.data_two == 64,
           "USB MIDI note-off must preserve release velocity");

    const uint8_t control_change[4] = {0x0b, 0xb0, 74, 99};
    Expect(DecodeUsbMidiPacket(control_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 0 && event.data_one == 74
               && event.data_two == 99,
           "recognized parameter CC must decode");

    const uint8_t contour_change[4] = {0x0b, 0xb3, 26, 127};
    Expect(DecodeUsbMidiPacket(contour_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 3 && event.data_one == 26
               && event.data_two == 127,
           "common filter-contour CC must decode");

    const uint8_t tracking_change[4] = {0x0b, 0xb1, 14, 64};
    Expect(DecodeUsbMidiPacket(tracking_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 1 && event.data_one == 14
               && event.data_two == 64,
           "common filter key-tracking CC must decode");

    const uint8_t response_change[4] = {0x0b, 0xb2, 15, 96};
    Expect(DecodeUsbMidiPacket(response_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 2 && event.data_one == 15
               && event.data_two == 96,
           "common filter-response CC must decode");

    const uint8_t pan_change[4] = {0x0b, 0xb2, 10, 96};
    Expect(DecodeUsbMidiPacket(pan_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 2 && event.data_one == 10
               && event.data_two == 96,
           "common live-pan CC must decode");

    const uint8_t motion_change[4] = {0x0b, 0xb3, 29, 87};
    Expect(DecodeUsbMidiPacket(motion_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 3 && event.data_one == 29
               && event.data_two == 87,
           "global stereo-motion CC must decode through the common surface");

    const uint8_t structure_change[4] = {0x0b, 0xb1, 119, 90};
    Expect(DecodeUsbMidiPacket(structure_change, event)
               && event.type == MidiEventType::ControlChange
               && event.channel == 1 && event.data_one == 119
               && event.data_two == 90,
           "product Structure selection must decode");

    const uint8_t all_notes_off[4] = {0x0b, 0xb2, 123, 0};
    Expect(DecodeUsbMidiPacket(all_notes_off, event)
               && event.type == MidiEventType::AllNotesOff
               && event.channel == 2,
           "CC 123 must decode as a bounded Part panic");

    const uint8_t global_panic[4] = {0x0b, 0xb1, 120, 0};
    Expect(DecodeUsbMidiPacket(global_panic, event)
               && event.type == MidiEventType::GlobalPanic
               && event.data_one == 120,
           "CC 120 must decode as global All Sound Off");

    const uint8_t global_panic_outside_parts[4]
        = {0x0b, 0xbf, 120, 0};
    Expect(DecodeUsbMidiPacket(global_panic_outside_parts, event)
               && event.type == MidiEventType::GlobalPanic,
           "global All Sound Off must not depend on a Part channel");

    const uint8_t pitch_bend[4] = {0x0e, 0xe3, 0x01, 0x40};
    Expect(DecodeUsbMidiPacket(pitch_bend, event)
               && event.type == MidiEventType::PitchBend && event.channel == 3
               && event.data_one == 0x01 && event.data_two == 0x40,
           "pitch bend must preserve its two seven-bit data bytes");

    const uint8_t channel_pressure[4] = {0x0d, 0xd2, 96, 0};
    Expect(DecodeUsbMidiPacket(channel_pressure, event)
               && event.type == MidiEventType::ChannelPressure
               && event.channel == 2 && event.data_one == 96
               && event.data_two == 0,
           "channel pressure must decode onto the matching Part");

    const uint8_t unknown_control[4] = {0x0b, 0xb0, 64, 127};
    Expect(!DecodeUsbMidiPacket(unknown_control, event),
           "unimplemented CCs must not consume the real-time queue");

    const uint8_t mapped_upper_channel[4] = {0x09, 0x9f, 60, 100};
    Expect(DecodeUsbMidiPacket(mapped_upper_channel, event)
               && event.type == MidiEventType::NoteOn
               && event.channel == 15,
           "every MIDI 1.0 channel must reach the device map");

    const uint8_t mapped_pressure[4] = {0x0d, 0xd4, 96, 0};
    Expect(DecodeUsbMidiPacket(mapped_pressure, event)
               && event.type == MidiEventType::ChannelPressure
               && event.channel == 4,
           "pressure on any MIDI channel must reach the device map");

    const uint8_t system_message[4] = {0x0f, 0xf8, 0, 0};
    Expect(!DecodeUsbMidiPacket(system_message, event),
           "system messages must not enter the engine event queue");
    Expect(!DecodeUsbMidiPacket(nullptr, event),
           "a null USB MIDI packet must be rejected");

    const uint8_t wrong_cin[4] = {0x0b, 0x90, 60, 100};
    Expect(!DecodeUsbMidiPacket(wrong_cin, event),
           "channel voice status must match its USB-MIDI CIN");
    const uint8_t high_data_bit[4] = {0x09, 0x90, 0x80, 100};
    Expect(!DecodeUsbMidiPacket(high_data_bit, event),
           "channel voice data bytes must remain seven-bit canonical");
}

void TestUsbMidiSysExPacketDecode()
{
    using variasynth::platform::DecodeUsbMidiSysExPacket;
    using variasynth::platform::UsbMidiSysExChunk;
    using Result = variasynth::platform::UsbMidiSysExPacketResult;

    UsbMidiSysExChunk chunk;
    const uint8_t start[4] = {0x04U, 0xf0U, 0x7dU, 0x56U};
    Expect(DecodeUsbMidiSysExPacket(start, &chunk) == Result::Valid
               && chunk.count == 3U && !chunk.ends
               && chunk.bytes[0] == 0xf0U && chunk.bytes[2] == 0x56U,
           "USB-MIDI SysEx start must expose all three ordered bytes");

    const uint8_t continuation[4] = {0x04U, 0x53U, 0x01U, 0x11U};
    Expect(DecodeUsbMidiSysExPacket(continuation, &chunk) == Result::Valid
               && chunk.count == 3U && !chunk.ends,
           "USB-MIDI SysEx continuation must remain open");
    const uint8_t end_one[4] = {0x05U, 0xf7U, 0U, 0U};
    Expect(DecodeUsbMidiSysExPacket(end_one, &chunk) == Result::Valid
               && chunk.count == 1U && chunk.ends,
           "one-byte USB-MIDI SysEx end must decode canonically");
    const uint8_t end_two[4] = {0x06U, 0x22U, 0xf7U, 0U};
    Expect(DecodeUsbMidiSysExPacket(end_two, &chunk) == Result::Valid
               && chunk.count == 2U && chunk.ends,
           "two-byte USB-MIDI SysEx end must decode canonically");
    const uint8_t end_three[4] = {0x07U, 0x22U, 0x33U, 0xf7U};
    Expect(DecodeUsbMidiSysExPacket(end_three, &chunk) == Result::Valid
               && chunk.count == 3U && chunk.ends,
           "three-byte USB-MIDI SysEx end must decode canonically");

    const uint8_t ordinary[4] = {0x09U, 0x90U, 60U, 100U};
    Expect(DecodeUsbMidiSysExPacket(ordinary, &chunk) == Result::NotSysEx,
           "ordinary USB-MIDI channel packet must not enter SysEx assembly");

    // Single-byte packets: a sender may pass an unparsed stream one byte at
    // a time, and real-time bytes may arrive between the packets of a frame.
    const uint8_t single_start[4] = {0x0fU, 0xf0U, 0U, 0U};
    Expect(DecodeUsbMidiSysExPacket(single_start, &chunk) == Result::Valid
               && chunk.count == 1U && !chunk.ends
               && chunk.bytes[0] == 0xf0U,
           "a single-byte packet may open a SysEx message");
    const uint8_t single_data[4] = {0x0fU, 0x7dU, 0U, 0U};
    Expect(DecodeUsbMidiSysExPacket(single_data, &chunk) == Result::Valid
               && chunk.count == 1U && !chunk.ends
               && chunk.bytes[0] == 0x7dU,
           "a single-byte packet may carry one SysEx data byte");
    const uint8_t single_end[4] = {0x0fU, 0xf7U, 0U, 0U};
    Expect(DecodeUsbMidiSysExPacket(single_end, &chunk) == Result::Valid
               && chunk.count == 1U && chunk.ends,
           "a single-byte packet may close a SysEx message");
    const uint8_t clock[4] = {0x0fU, 0xf8U, 0U, 0U};
    Expect(DecodeUsbMidiSysExPacket(clock, &chunk) == Result::NotSysEx,
           "a real-time byte must not enter or disturb SysEx assembly");
    const uint8_t single_status[4] = {0x0fU, 0x90U, 0U, 0U};
    Expect(DecodeUsbMidiSysExPacket(single_status, &chunk)
               == Result::Malformed,
           "a channel status byte must end SysEx assembly");
    const uint8_t wrong_end[4] = {0x06U, 0x22U, 0x23U, 0U};
    Expect(DecodeUsbMidiSysExPacket(wrong_end, &chunk) == Result::Malformed,
           "SysEx end CIN without F7 must fail closed");
    const uint8_t illegal_status[4] = {0x04U, 0x01U, 0xf1U, 0x02U};
    Expect(DecodeUsbMidiSysExPacket(illegal_status, &chunk)
               == Result::Malformed,
           "interior SysEx status byte must fail closed");
    const uint8_t padded_end[4] = {0x05U, 0xf7U, 1U, 0U};
    Expect(DecodeUsbMidiSysExPacket(padded_end, &chunk)
               == Result::Malformed,
           "unused USB-MIDI SysEx bytes must be canonical zero");
    Expect(DecodeUsbMidiSysExPacket(nullptr, &chunk) == Result::Malformed
               && DecodeUsbMidiSysExPacket(start, nullptr)
                      == Result::Malformed,
           "null USB-MIDI SysEx arguments must fail closed");
}

void TestHighCostMidiEventClassification()
{
    using variasynth::platform::IsHighCostMidiEvent;
    using variasynth::platform::MidiEvent;
    using variasynth::platform::MidiEventType;

    Expect(IsHighCostMidiEvent({MidiEventType::NoteOn, 0, 60, 100})
               && IsHighCostMidiEvent(
                   {MidiEventType::NoteOff, 0, 60, 0})
               && IsHighCostMidiEvent(
                   {MidiEventType::PitchBend, 0, 0, 64})
               && IsHighCostMidiEvent(
                   {MidiEventType::ChannelPressure, 0, 64, 0})
               && IsHighCostMidiEvent(
                   {MidiEventType::AllNotesOff, 0, 123, 0}),
           "lifecycle and bend events must retain the high-cost bound");

    Expect(IsHighCostMidiEvent(
               {MidiEventType::GlobalPanic, 0, 120, 0}),
           "global panic must retain the high-cost bound");
    Expect(IsHighCostMidiEvent(
               {MidiEventType::StatePublication, 0, 0, 0}),
           "complete state publication must retain the high-cost bound");

    const uint8_t high_cost_controllers[]
        = {1U, 7U, 10U, 16U, 18U, 21U, 23U,
           24U, 25U, 27U, 29U, 31U, 74U};
    bool all_high_cost = true;
    for(uint8_t controller : high_cost_controllers)
    {
        all_high_cost
            = all_high_cost
              && IsHighCostMidiEvent(
                  {MidiEventType::ControlChange, 0, controller, 64});
    }
    Expect(all_high_cost,
           "catalog conversion and publication controls must use the "
           "high-cost bound");

    Expect(!IsHighCostMidiEvent(
               {MidiEventType::ControlChange, 0, 14, 64})
               && !IsHighCostMidiEvent(
                   {MidiEventType::ControlChange, 0, 15, 64})
               && !IsHighCostMidiEvent(
                   {MidiEventType::ControlChange, 0, 17, 64})
               && !IsHighCostMidiEvent(
                   {MidiEventType::ControlChange, 0, 26, 64})
               && !IsHighCostMidiEvent(
                   {MidiEventType::ControlChange, 0, 28, 64})
               && !IsHighCostMidiEvent(
                   {MidiEventType::ControlChange, 0, 30, 64})
               && !IsHighCostMidiEvent(
                   {MidiEventType::ControlChange, 0, 119, 64}),
           "linear staging, next-strike filter controls, and Structure selection may "
           "use the total bound");
}

void TestDcBlockerRejectsSteadyOffsets()
{
    static_assert(sizeof(variasynth::dsp::DcBlocker) == 12U,
                  "DC-blocker denormal hygiene must not grow its state");
    variasynth::dsp::DcBlocker blocker;
    blocker.Init(48000.0f);

    float output = 0.0f;
    for(int sample = 0; sample < 48000; ++sample)
        output = blocker.Process(0.25f);

    Expect(std::fabs(output) < 1.0e-5f,
           "master DC blocker should reject a steady offset");
}

void TestDcBlockerTerminatesWithoutSubnormals()
{
    variasynth::dsp::DcBlocker blocker;
    blocker.Init(48000.0f);

    const float coefficient
        = std::exp(-variasynth::dsp::kTwoPi * 5.0f / 48000.0f);
    float reference_previous_input  = 0.0f;
    float reference_previous_output = 0.0f;
    bool  exact                     = true;
    bool  saw_nonzero               = false;
    bool  reached_exact_zero        = false;
    bool  avoided_subnormals        = true;
    for(uint32_t sample = 0U; sample < 200000U; ++sample)
    {
        const float input = sample == 0U ? 0.25f : 0.0f;
        const float raw_reference
            = input - reference_previous_input
              + coefficient * reference_previous_output;
        const float reference
            = std::fabs(raw_reference) < 1.0e-20f ? 0.0f : raw_reference;
        const float output = blocker.Process(input);

        exact = exact && output == reference;
        saw_nonzero = saw_nonzero || output != 0.0f;
        reached_exact_zero
            = reached_exact_zero || (sample > 1U && output == 0.0f);
        avoided_subnormals
            = avoided_subnormals
              && (output == 0.0f || std::fpclassify(output) == FP_NORMAL);
        reference_previous_input  = input;
        reference_previous_output = reference;
    }

    Expect(exact,
           "DC blocker must preserve the declared normal-range recurrence");
    Expect(saw_nonzero && reached_exact_zero,
           "DC blocker must render a nonzero impulse then terminate exactly");
    Expect(avoided_subnormals,
           "DC blocker must never publish subnormal output state");
}

} // namespace

int main()
{
    TestAudioQueuePolicyIsBoundedAndFrameAtomic();
    TestSpscQueueIsBoundedAndOrdered();
    TestRequestResponseMailboxLifecycle();
    TestUsbMidiPacketDecode();
    TestUsbMidiSysExPacketDecode();
    TestHighCostMidiEventClassification();
    TestDcBlockerRejectsSteadyOffsets();
    TestDcBlockerTerminatesWithoutSubnormals();

    if(failures != 0)
    {
        std::cerr << failures << " platform test(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All Variasynth platform tests passed\n";
    return EXIT_SUCCESS;
}
