#include <cstddef>
#include <cstdint>

#include "daisy.h"
#ifndef VARIASYNTH_MACHINE2_EXPERIMENT
#define VARIASYNTH_MACHINE2_EXPERIMENT 0
#endif
#if VARIASYNTH_MACHINE2_EXPERIMENT
#include "engine/machine2_experiment_engine.hpp"
#else
#include "engine/engine.hpp"
#endif
#include "platform/audio_queue_policy.hpp"
#include "platform/midi_event.hpp"
#include "platform/usb_platform.hpp"
#if !VARIASYNTH_MACHINE2_EXPERIMENT
#include "protocol/firmware_state_adapter.hpp"
#include "protocol/sysex_output_buffer.hpp"
#endif
#include "tusb.h"

#ifndef VARIASYNTH_QSPI_ATTESTATION
#define VARIASYNTH_QSPI_ATTESTATION 0
#endif
#if VARIASYNTH_QSPI_ATTESTATION && !defined(VARIASYNTH_BOOT_EXECUTION_ORIGIN)
#error "QSPI attestation requires the boot-managed execution origin"
#endif

#if VARIASYNTH_QSPI_ATTESTATION
extern "C"
{
void VariasynthQspiAttestationInit();
void VariasynthQspiAttestationPump(uint32_t now);
}
#endif

namespace
{

#if VARIASYNTH_MACHINE2_EXPERIMENT
using RuntimeEngine = variasynth::Machine2ExperimentEngine;
using RuntimeStereoFrame = variasynth::Machine2StereoFrame;
#else
using RuntimeEngine = variasynth::Engine;
using RuntimeStereoFrame = variasynth::StereoFrame;
#endif

constexpr std::size_t kFramesPerUsbPacket
    = variasynth::platform::AudioQueuePolicy::kFramesPerPacket;
constexpr uint32_t    kTargetSampleRate   = 48000;
constexpr uint8_t     kMaximumPacketsPerService = 16U;

RuntimeEngine      engine;
#if !VARIASYNTH_MACHINE2_EXPERIMENT
RuntimeEngine::Storage engine_storage;
#endif
RuntimeStereoFrame render_buffer[kFramesPerUsbPacket];
int32_t usb_audio_buffer[kFramesPerUsbPacket * 2];

daisy::System system_handle;
daisy::GPIO   led;

uint32_t maximum_render_cycles = 0;
uint32_t render_over_70_count  = 0;
uint32_t audio_service_limit_count = 0;
uint32_t note_led_until        = 0;
uint32_t midi_note_on_count    = 0;
uint32_t midi_note_off_count   = 0;
uint32_t midi_parameter_count  = 0;
uint32_t midi_pitch_bend_count = 0;
uint32_t maximum_midi_batch    = 0;
uint8_t midi_event_mask_since_render  = 0;
uint8_t midi_event_part_since_render  = 0;
uint8_t midi_event_data_one_since_render = 0;
uint8_t midi_event_data_two_since_render = 0;
uint8_t last_parameter_controller     = 0;
uint8_t last_parameter_value          = 0;
uint8_t last_step_event_mask          = 0;
uint8_t last_boundary_step_event_mask = 0;
uint8_t last_boundary_step_event_part = 0;
uint8_t last_boundary_step_data_one   = 0;
uint8_t last_boundary_step_data_two   = 0;

constexpr uint8_t kMidiEventNoteOn    = 1U << 0U;
constexpr uint8_t kMidiEventNoteOff   = 1U << 1U;
constexpr uint8_t kMidiEventParameter = 1U << 2U;
constexpr uint8_t kMidiEventPitchBend = 1U << 3U;
constexpr uint8_t kMidiEventPanic     = 1U << 4U;
constexpr uint8_t kMidiEventPressure  = 1U << 5U;

struct DiagnosticMessage
{
    uint8_t controller;
    uint8_t value;
};

constexpr std::size_t kDiagnosticMessageCapacity = 29;
DiagnosticMessage diagnostic_messages[kDiagnosticMessageCapacity];
std::size_t       diagnostic_message_count = 0;
std::size_t       diagnostic_message_index = 0;

#if !VARIASYNTH_MACHINE2_EXPERIMENT
variasynth::protocol::FirmwareStateAdapter state_adapter;
variasynth::protocol::SysExStreamDecoder   state_decoder;
variasynth::protocol::SysExOutputBuffer    state_output;
#endif

void InitCycleCounter()
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
#ifdef DWT_LAR
    DWT->LAR = 0xC5ACCE55;
#endif
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

int32_t FloatToPcm24In32(float sample)
{
    if(sample > 0.99999988f)
        sample = 0.99999988f;
    else if(sample < -0.99999988f)
        sample = -0.99999988f;

    const int32_t converted
        = static_cast<int32_t>(sample * 2147483392.0f);
    return converted & static_cast<int32_t>(0xffffff00UL);
}

void RenderUsbPacket()
{
    const uint32_t start_cycles = DWT->CYCCNT;
    const uint32_t step_count_before
        = engine.Diagnostics().output_step_over_threshold_count;
    const uint32_t boundary_step_count_before
        = engine.Diagnostics().boundary_step_over_threshold_count;
    const float boundary_step_maximum_before
        = engine.Diagnostics().maximum_boundary_step_hold;
    engine.Render(render_buffer, kFramesPerUsbPacket);
    if(engine.Diagnostics().output_step_over_threshold_count
       != step_count_before)
        last_step_event_mask |= midi_event_mask_since_render;
    if(engine.Diagnostics().boundary_step_over_threshold_count
       != boundary_step_count_before)
    {
        if(engine.Diagnostics().maximum_boundary_step_hold
           > boundary_step_maximum_before)
        {
            last_boundary_step_event_mask
                = midi_event_mask_since_render;
            if(midi_event_mask_since_render == 0)
            {
                last_boundary_step_event_part = 0;
                last_boundary_step_data_one   = 0;
                last_boundary_step_data_two   = 0;
            }
            else
            {
                last_boundary_step_event_part
                    = midi_event_part_since_render;
                last_boundary_step_data_one
                    = midi_event_data_one_since_render;
                last_boundary_step_data_two
                    = midi_event_data_two_since_render;
            }
        }
    }
    midi_event_mask_since_render     = 0;
    midi_event_part_since_render     = 0;
    midi_event_data_one_since_render = 0;
    midi_event_data_two_since_render = 0;
    const uint32_t elapsed_cycles = DWT->CYCCNT - start_cycles;

    if(elapsed_cycles > maximum_render_cycles)
        maximum_render_cycles = elapsed_cycles;

    const uint32_t cycle_budget = SystemCoreClock / 1000U;
    if(elapsed_cycles * 10U > cycle_budget * 7U)
        ++render_over_70_count;

    for(std::size_t frame = 0; frame < kFramesPerUsbPacket; ++frame)
    {
        usb_audio_buffer[frame * 2] = FloatToPcm24In32(
            render_buffer[frame].left);
        usb_audio_buffer[frame * 2 + 1] = FloatToPcm24In32(
            render_buffer[frame].right);
    }

    variasynth::platform::QueueAudioFrames(
        usb_audio_buffer,
        static_cast<uint16_t>(kFramesPerUsbPacket));
}

void ServiceAudioQueue()
{
    const bool streaming = variasynth::platform::IsAudioStreaming();
    const uint8_t packet_count
        = variasynth::platform::AudioQueuePolicy::TopUpPacketCount(
            streaming,
            variasynth::platform::QueuedAudioFrames(),
            variasynth::platform::WritableAudioFrames());

    for(uint8_t packet = 0; packet < packet_count; ++packet)
        RenderUsbPacket();

    if(streaming
       && packet_count
              == variasynth::platform::AudioQueuePolicy::
                     kMaximumTopUpPackets
       && variasynth::platform::QueuedAudioFrames()
              < variasynth::platform::AudioQueuePolicy::kTargetQueueFrames)
        ++audio_service_limit_count;
}

bool IsParameterController(uint8_t controller)
{
#if VARIASYNTH_MACHINE2_EXPERIMENT
    switch(controller)
    {
        case 1:
        case 7:
        case 10:
        case 16:
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 23:
        case 74:
        case 119: return true;
        default: return false;
    }
#else
    return variasynth::platform::IsEngineParameterController(controller);
#endif
}

void MarkMidiEvent(uint8_t mask,
                   uint8_t channel,
                   uint8_t data_one,
                   uint8_t data_two)
{
    midi_event_mask_since_render |= mask;
    midi_event_part_since_render
        = static_cast<uint8_t>(channel + 1U);
    midi_event_data_one_since_render = data_one;
    midi_event_data_two_since_render = data_two;
}

void HandleMidiPacket(const uint8_t packet[4])
{
    const uint8_t status  = packet[1];
    const uint8_t message = status & 0xf0U;
    const uint8_t channel = status & 0x0fU;

    if(message == 0xb0U && (packet[2] & 0x7fU) == 120U)
    {
#if VARIASYNTH_MACHINE2_EXPERIMENT
        // The isolated alpha has no product master/panic envelope. Retain its
        // existing immediate Part cleanup without pulling product Engine state
        // or protocol code into this experiment image.
        for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            engine.AllNotesOff(part);
#else
        engine.GlobalPanic();
#endif
        MarkMidiEvent(kMidiEventPanic,
                      0U,
                      120U,
                      packet[3] & 0x7fU);
        return;
    }

#if VARIASYNTH_MACHINE2_EXPERIMENT
    if(channel >= RuntimeEngine::kPartCount)
        return;
    const uint8_t part_mask = static_cast<uint8_t>(1U << channel);
#else
    const uint8_t part_mask = engine.PartMaskForMidiChannel(channel);
    if(part_mask == 0U)
        return;
#endif

    switch(message)
    {
        case 0x80:
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.NoteOff(part, packet[2] & 0x7fU);
            }
            ++midi_note_off_count;
            MarkMidiEvent(kMidiEventNoteOff,
                          channel,
                          packet[2] & 0x7fU,
                          packet[3] & 0x7fU);
            break;

        case 0x90:
            if((packet[3] & 0x7fU) == 0)
            {
                for(uint8_t part = 0U; part < RuntimeEngine::kPartCount;
                    ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                        engine.NoteOff(part, packet[2] & 0x7fU);
                }
                ++midi_note_off_count;
                MarkMidiEvent(kMidiEventNoteOff,
                              channel,
                              packet[2] & 0x7fU,
                              0);
            }
            else
            {
                for(uint8_t part = 0U; part < RuntimeEngine::kPartCount;
                    ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    {
                        engine.NoteOn(part,
                                      packet[2] & 0x7fU,
                                      packet[3] & 0x7fU);
                    }
                }
                ++midi_note_on_count;
                MarkMidiEvent(kMidiEventNoteOn,
                              channel,
                              packet[2] & 0x7fU,
                              packet[3] & 0x7fU);
                note_led_until = HAL_GetTick() + 30U;
            }
            break;

        case 0xb0:
        {
            const uint8_t controller = packet[2] & 0x7fU;
            const uint8_t value      = packet[3] & 0x7fU;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.ControlChange(part, controller, value);
            }
            if(controller == 123U)
                MarkMidiEvent(
                    kMidiEventPanic, channel, controller, value);
            else if(IsParameterController(controller))
            {
                ++midi_parameter_count;
                last_parameter_controller = controller;
                last_parameter_value      = value;
                MarkMidiEvent(
                    kMidiEventParameter, channel, controller, value);
            }
            break;
        }

        case 0xe0:
        {
            const uint16_t bend
                = static_cast<uint16_t>((packet[2] & 0x7fU)
                                        | ((packet[3] & 0x7fU) << 7U));
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.PitchBend(part, bend);
            }
            ++midi_pitch_bend_count;
            MarkMidiEvent(kMidiEventPitchBend,
                          channel,
                          packet[2] & 0x7fU,
                          packet[3] & 0x7fU);
            break;
        }

        case 0xd0:
        {
            const uint8_t pressure = packet[2] & 0x7fU;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.ChannelPressure(part, pressure);
            }
            ++midi_parameter_count;
            MarkMidiEvent(
                kMidiEventPressure, channel, pressure, 0U);
            break;
        }

        default: break;
    }
}

#if !VARIASYNTH_MACHINE2_EXPERIMENT
void QueueProtocolResponse(const variasynth::protocol::Frame& response)
{
    // One controller transaction is outstanding at a time. If a peer violates
    // that contract while the fixed response buffer is active, fail closed by
    // dropping the later response rather than interleaving two MIDI streams.
    if(!state_output.Active())
        state_output.Queue(response);
}

void HandleProtocolFrame(const variasynth::protocol::Frame& request)
{
    if(state_output.Active())
        return;

    variasynth::protocol::Frame response;
    const auto received = state_adapter.ReceiveFrame(request, &response);
    if(received
       == variasynth::protocol::AdapterReceiveResult::ImmediateResponse)
    {
        QueueProtocolResponse(response);
        return;
    }
    if(received
       != variasynth::protocol::AdapterReceiveResult::PublicationStaged)
        return;

    // USB audio and MIDI share this main-loop Engine owner, so publication is
    // ordered exactly at completed SysEx receipt without a cross-core handoff.
    if(state_adapter.ConsumerApply(engine)
       && state_adapter.PollResponse(&response))
        QueueProtocolResponse(response);
}

bool HandleProtocolPacket(const uint8_t packet[4])
{
    variasynth::platform::UsbMidiSysExChunk chunk;
    const auto decoded
        = variasynth::platform::DecodeUsbMidiSysExPacket(packet, &chunk);
    if(decoded
       == variasynth::platform::UsbMidiSysExPacketResult::NotSysEx)
        return false;
    if(decoded
       == variasynth::platform::UsbMidiSysExPacketResult::Malformed)
    {
        state_decoder.Reset();
        return true;
    }

    // The decoder writes this frame only when it completes one, so it is
    // constructed once per packet instead of being zero-filled for every byte.
    variasynth::protocol::Frame completed;
    for(uint8_t index = 0U; index < chunk.count; ++index)
    {
        const auto result = state_decoder.Feed(chunk.bytes[index], &completed);
        if(result == variasynth::protocol::StreamResult::Complete)
            HandleProtocolFrame(completed);
        else if(result == variasynth::protocol::StreamResult::Rejected)
            state_decoder.Reset();
    }
    return true;
}

void PumpProtocolOutput()
{
    if(!tud_midi_mounted() || !state_output.Active())
        return;
    const uint32_t written = tud_midi_stream_write(
        0,
        state_output.Data(),
        static_cast<uint32_t>(state_output.Remaining()));
    if(written != 0U)
        state_output.Consume(static_cast<std::size_t>(written));
}

void ResetProtocolTransport()
{
    state_decoder.Reset();
    state_output.Reset();
}

bool ProtocolOutputActive()
{
    return state_output.Active();
}
#else
bool ProtocolOutputActive()
{
    return false;
}
#endif

void ProcessMidi()
{
    uint8_t packet[4];
    uint32_t packet_count = 0;
    while(packet_count < kMaximumPacketsPerService
          && tud_midi_packet_read(packet))
    {
#if !VARIASYNTH_MACHINE2_EXPERIMENT
        if(HandleProtocolPacket(packet))
        {
            ++packet_count;
            continue;
        }
        variasynth::platform::MidiEvent decoded;
        if(!variasynth::platform::DecodeUsbMidiPacket(packet, decoded))
        {
            ++packet_count;
            continue;
        }
#endif
        HandleMidiPacket(packet);
        ++packet_count;
    }
    if(packet_count > maximum_midi_batch)
        maximum_midi_batch = packet_count;
}

bool TrySendMidiCc(uint8_t controller, uint8_t value)
{
    const uint8_t message[3] = {0xbf, controller, value};
    return tud_midi_stream_write(0, message, sizeof(message))
           == sizeof(message);
}

void QueueDiagnostic(uint8_t controller, uint8_t value)
{
    if(diagnostic_message_count >= kDiagnosticMessageCapacity)
        return;
    diagnostic_messages[diagnostic_message_count++]
        = {controller, value};
}

void PumpDiagnostics()
{
    if(!tud_midi_mounted() || ProtocolOutputActive())
        return;

    while(diagnostic_message_index < diagnostic_message_count)
    {
        const auto& message
            = diagnostic_messages[diagnostic_message_index];
        if(!TrySendMidiCc(message.controller, message.value))
            return;
        ++diagnostic_message_index;
    }

    diagnostic_message_index = 0;
    diagnostic_message_count = 0;
}

uint8_t MidiValue(uint32_t value)
{
    return static_cast<uint8_t>(value > 127U ? 127U : value);
}

void SendDiagnostics()
{
    if(!tud_midi_mounted()
       || diagnostic_message_index < diagnostic_message_count)
        return;

    const uint32_t budget = SystemCoreClock / 1000U;
    const uint32_t load_percent
        = budget == 0 ? 0 : (maximum_render_cycles * 100U) / budget;
    const auto& diagnostics = engine.Diagnostics();
    const auto usb_diagnostics
        = variasynth::platform::AudioDiagnostics();

    QueueDiagnostic(
        99,
        static_cast<uint8_t>(
            usb_diagnostics.zero_packet_count & 0x7fU));
    QueueDiagnostic(
        100, MidiValue(usb_diagnostics.current_fifo_frames));
    QueueDiagnostic(
        101, MidiValue(usb_diagnostics.maximum_fifo_frames));
    QueueDiagnostic(102, MidiValue(diagnostics.active_voices));
    QueueDiagnostic(103, MidiValue(load_percent));
    QueueDiagnostic(
        104,
        static_cast<uint8_t>(
            diagnostics.stolen_voice_count & 0x7fU));
    QueueDiagnostic(
        105,
        static_cast<uint8_t>(
            usb_diagnostics.rejected_write_count & 0x7fU));
    QueueDiagnostic(
        106,
        static_cast<uint8_t>(render_over_70_count & 0x7fU));
    QueueDiagnostic(
        107,
        static_cast<uint8_t>(audio_service_limit_count & 0x7fU));
    QueueDiagnostic(
        108,
        static_cast<uint8_t>(
            diagnostics.compatible_retarget_count & 0x7fU));
    QueueDiagnostic(
        109,
        static_cast<uint8_t>(
            diagnostics.incompatible_replacement_count & 0x7fU));
    QueueDiagnostic(
        110,
        static_cast<uint8_t>(
            diagnostics.boundary_step_over_threshold_count & 0x7fU));
    QueueDiagnostic(111, last_boundary_step_event_mask);
    QueueDiagnostic(
        112,
        MidiValue(static_cast<uint32_t>(
            diagnostics.maximum_boundary_step_hold * 127.0f
            + 0.5f)));
    QueueDiagnostic(
        113,
        MidiValue(static_cast<uint32_t>(
            diagnostics.maximum_interior_step_hold * 127.0f
            + 0.5f)));
    QueueDiagnostic(
        114,
        static_cast<uint8_t>(
            usb_diagnostics.unexpected_packet_count & 0x7fU));
    QueueDiagnostic(115, last_boundary_step_event_part);
    QueueDiagnostic(116, last_boundary_step_data_one);
    QueueDiagnostic(117, last_boundary_step_data_two);
    QueueDiagnostic(
        118, static_cast<uint8_t>(midi_note_on_count & 0x7fU));
    QueueDiagnostic(
        119, static_cast<uint8_t>(midi_note_off_count & 0x7fU));
    QueueDiagnostic(
        120, static_cast<uint8_t>(midi_parameter_count & 0x7fU));
    QueueDiagnostic(
        121, static_cast<uint8_t>(midi_pitch_bend_count & 0x7fU));
    QueueDiagnostic(122, MidiValue(maximum_midi_batch));
    QueueDiagnostic(123, last_parameter_controller);
    QueueDiagnostic(124, last_parameter_value);
    QueueDiagnostic(
        125,
        static_cast<uint8_t>(
            diagnostics.output_step_over_threshold_count & 0x7fU));
    QueueDiagnostic(126, last_step_event_mask);
    QueueDiagnostic(
        127,
        MidiValue(static_cast<uint32_t>(
            diagnostics.maximum_output_step_hold * 127.0f + 0.5f)));

    maximum_render_cycles = 0;
    last_step_event_mask          = 0;
    last_boundary_step_event_mask = 0;
    last_boundary_step_event_part = 0;
    last_boundary_step_data_one   = 0;
    last_boundary_step_data_two   = 0;
    engine.ResetStepHolds();
}

void UpdateLed(uint32_t now)
{
    if(render_over_70_count != 0 || audio_service_limit_count != 0)
    {
        led.Write(((now / 100U) & 1U) != 0U);
        return;
    }

    if(static_cast<int32_t>(note_led_until - now) > 0)
    {
        led.Write(true);
        return;
    }

    if(tud_mounted())
        led.Write(((now / 500U) & 1U) != 0U);
    else
        led.Write(((now / 100U) % 10U) == 0U);
}

} // namespace

int main()
{
    daisy::System::Config system_configuration;
#if VARIASYNTH_CPU_BOOST
    system_configuration.Boost();
#else
    system_configuration.Defaults();
#endif
    system_handle.Init(system_configuration);
#if VARIASYNTH_QSPI_ATTESTATION
    VariasynthQspiAttestationInit();
#endif

    led.Init(daisy::Pin(daisy::PORTC, 7),
             daisy::GPIO::Mode::OUTPUT,
             daisy::GPIO::Pull::NOPULL,
             daisy::GPIO::Speed::LOW);
    led.Write(false);

    InitCycleCounter();
#if VARIASYNTH_MACHINE2_EXPERIMENT
    engine.Init(static_cast<float>(kTargetSampleRate));
#else
    engine.Init(static_cast<float>(kTargetSampleRate), engine_storage);
    variasynth::PerformanceState initial_state;
    const bool state_adapter_ready
        = engine.CapturePerformance(&initial_state)
          && state_adapter.Init(initial_state, 1U);
#endif

    if(!variasynth::platform::InitUsbDevice()
#if !VARIASYNTH_MACHINE2_EXPERIMENT
       || !state_adapter_ready
#endif
    )
    {
        while(true)
        {
            led.Toggle();
            daisy::System::Delay(75);
        }
    }

    uint32_t last_diagnostics_tick = HAL_GetTick();
#if !VARIASYNTH_MACHINE2_EXPERIMENT
    bool     midi_was_mounted      = false;
#endif

    while(true)
    {
        tud_task();
        ServiceAudioQueue();
        ProcessMidi();
        ServiceAudioQueue();
#if !VARIASYNTH_MACHINE2_EXPERIMENT
        PumpProtocolOutput();
#endif
        PumpDiagnostics();

#if !VARIASYNTH_MACHINE2_EXPERIMENT
        const bool midi_mounted = tud_midi_mounted();
        if(midi_was_mounted && !midi_mounted)
            ResetProtocolTransport();
        midi_was_mounted = midi_mounted;
#endif

        const uint32_t now = HAL_GetTick();
#if VARIASYNTH_QSPI_ATTESTATION
        if(!ProtocolOutputActive())
            VariasynthQspiAttestationPump(now);
#endif
        if(now - last_diagnostics_tick >= 1000U)
        {
            last_diagnostics_tick = now;
            SendDiagnostics();
        }
        UpdateLed(now);
    }
}
