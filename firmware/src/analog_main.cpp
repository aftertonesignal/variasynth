#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "daisy_seed.h"
#include "engine/engine.hpp"
#include "platform/midi_event.hpp"
#include "platform/midi_usb_platform.hpp"
#include "platform/spsc_queue.hpp"
#include "protocol/firmware_state_adapter.hpp"
#include "protocol/sysex_output_buffer.hpp"
#include "tusb.h"

#ifndef VARIASYNTH_PERSISTENT_PERFORMANCE
#define VARIASYNTH_PERSISTENT_PERFORMANCE 0
#endif
#if VARIASYNTH_PERSISTENT_PERFORMANCE
#include "persistence/performance_journal.hpp"
#include "platform/qspi_performance_storage.hpp"
#endif

using RuntimeEngine = variasynth::Engine;

#ifndef VARIASYNTH_ANALOG_FIXTURE
#define VARIASYNTH_ANALOG_FIXTURE 0
#endif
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

constexpr std::size_t kFramesPerBlock          = 48;
constexpr std::size_t kMidiEventQueueCapacity  = 128;
constexpr std::size_t kSnapshotQueueCapacity   = 2;
constexpr uint32_t    kTargetSampleRate        = 48000;
constexpr uint8_t     kMaximumEventsPerBlock   = 40;
constexpr uint8_t     kMaximumHighCostEventsPerBlock = 16;
constexpr uint8_t     kMaximumPacketsPerService = 16;
#if VARIASYNTH_ANALOG_FIXTURE >= 2
constexpr float       kTestToneAmplitude       = 0.12589254f;
#endif

static_assert(ATOMIC_BOOL_LOCK_FREE == 2,
              "analog handoff flags must be always lock-free");
static_assert(kMaximumHighCostEventsPerBlock <= kMaximumEventsPerBlock,
              "high-cost event bound must not exceed total event bound");
static_assert(kMaximumEventsPerBlock < kMidiEventQueueCapacity,
              "event application must remain below queue capacity");

constexpr uint8_t kMidiEventNoteOn    = 1U << 0U;
constexpr uint8_t kMidiEventNoteOff   = 1U << 1U;
constexpr uint8_t kMidiEventParameter = 1U << 2U;
constexpr uint8_t kMidiEventPitchBend = 1U << 3U;
constexpr uint8_t kMidiEventPanic     = 1U << 4U;
constexpr uint8_t kMidiEventPressure  = 1U << 5U;

struct AnalogDiagnosticSnapshot
{
    uint32_t maximum_render_cycles          = 0;
    uint32_t maximum_callback_cycles        = 0;
    uint32_t maximum_non_render_cycles      = 0;
    uint32_t render_over_70_count           = 0;
    uint32_t callback_deadline_miss_count   = 0;
    uint32_t event_service_limit_count      = 0;
    uint32_t event_queue_overflow_count     = 0;
    uint32_t maximum_event_queue_depth      = 0;
    uint32_t resync_applied_count           = 0;
    uint32_t active_voices                  = 0;
    uint32_t stolen_voice_count             = 0;
    uint32_t compatible_retarget_count      = 0;
    uint32_t incompatible_replacement_count = 0;
    uint32_t boundary_step_count            = 0;
    uint32_t output_step_count              = 0;
    uint32_t midi_note_on_count             = 0;
    uint32_t midi_note_off_count            = 0;
    uint32_t midi_parameter_count           = 0;
    uint32_t midi_pitch_bend_count          = 0;
    float    maximum_boundary_step          = 0.0f;
    float    maximum_interior_step          = 0.0f;
    float    maximum_output_step            = 0.0f;
    uint8_t  maximum_events_applied         = 0;
    uint8_t  last_step_event_mask           = 0;
    uint8_t  last_boundary_step_event_mask  = 0;
    uint8_t  last_boundary_step_event_part  = 0;
    uint8_t  last_boundary_step_data_one    = 0;
    uint8_t  last_boundary_step_data_two    = 0;
    uint8_t  last_parameter_controller      = 0;
    uint8_t  last_parameter_value           = 0;
};

struct DiagnosticMessage
{
    uint8_t controller;
    uint8_t value;
};

daisy::DaisySeed hardware;
RuntimeEngine::Storage engine_storage;
RuntimeEngine engine;
RuntimeEngine::Frame render_buffer[kFramesPerBlock];
#if VARIASYNTH_ANALOG_FIXTURE >= 2
float test_tone_table[kFramesPerBlock] = {};
std::size_t test_tone_index = 0;
#endif

variasynth::platform::SpscQueue<
    variasynth::platform::MidiEvent,
    kMidiEventQueueCapacity>
    midi_event_queue;
variasynth::platform::SpscQueue<
    AnalogDiagnosticSnapshot,
    kSnapshotQueueCapacity>
    diagnostic_snapshot_queue;

std::atomic<bool> diagnostic_snapshot_requested{false};
std::atomic<bool> midi_resync_requested{false};
std::atomic<uint32_t> midi_queue_overflow_count{0};
std::atomic<uint32_t> maximum_event_queue_depth{0};

uint32_t maximum_render_cycles        = 0;
uint32_t maximum_callback_cycles      = 0;
uint32_t maximum_non_render_cycles    = 0;
uint32_t render_over_70_count         = 0;
uint32_t callback_deadline_miss_count = 0;
uint32_t event_service_limit_count    = 0;
uint32_t resync_applied_count         = 0;
std::atomic<uint32_t> unexpected_block_count{0};
std::atomic<uint32_t> snapshot_drop_count{0};
uint32_t midi_note_on_count           = 0;
uint32_t midi_note_off_count          = 0;
uint32_t midi_parameter_count         = 0;
uint32_t midi_pitch_bend_count        = 0;
uint8_t maximum_events_applied        = 0;

uint8_t midi_event_mask_since_render     = 0;
uint8_t midi_event_part_since_render     = 0;
uint8_t midi_event_data_one_since_render = 0;
uint8_t midi_event_data_two_since_render = 0;
uint8_t last_parameter_controller        = 0;
uint8_t last_parameter_value             = 0;
uint8_t last_step_event_mask              = 0;
uint8_t last_boundary_step_event_mask     = 0;
uint8_t last_boundary_step_event_part     = 0;
uint8_t last_boundary_step_data_one       = 0;
uint8_t last_boundary_step_data_two       = 0;

constexpr std::size_t kDiagnosticMessageCapacity = 30;
DiagnosticMessage diagnostic_messages[kDiagnosticMessageCapacity];
std::size_t       diagnostic_message_count = 0;
std::size_t       diagnostic_message_index = 0;
bool              waiting_for_snapshot     = false;

variasynth::protocol::FirmwareStateAdapter state_adapter;
variasynth::protocol::SysExStreamDecoder   state_decoder;
variasynth::protocol::SysExOutputBuffer    state_output;
#if VARIASYNTH_PERSISTENT_PERFORMANCE
variasynth::platform::QspiPerformanceStorage performance_storage;
variasynth::persistence::PerformanceJournal performance_journal;
#endif

bool InitializeStateAuthority()
{
    variasynth::PerformanceState initial_state;
    if(!engine.CapturePerformance(&initial_state))
        return false;
    uint64_t initial_revision = 1U;

#if VARIASYNTH_PERSISTENT_PERFORMANCE
    if(!performance_storage.Init(&hardware.qspi))
        return false;
    variasynth::persistence::JournalSnapshot snapshot;
    const auto journal_status
        = performance_journal.Open(&performance_storage, &snapshot);
    if(journal_status
           == variasynth::persistence::JournalOpenStatus::StorageError
       || journal_status
              == variasynth::persistence::JournalOpenStatus::InvalidArgument)
        return false;
    if(journal_status
           == variasynth::persistence::JournalOpenStatus::Loaded
       || journal_status
              == variasynth::persistence::JournalOpenStatus::RecoveredPrevious)
    {
        if(!engine.PublishPerformance(snapshot.performance))
            return false;
        initial_state    = snapshot.performance;
        initial_revision = snapshot.revision;
    }
#endif

    uint32_t capability_flags
        = variasynth::protocol::kDefaultDeviceCapabilities;
#if VARIASYNTH_PERSISTENT_PERFORMANCE
    capability_flags
        |= variasynth::protocol::kCapabilityPersistentPerformance;
#endif
    return state_adapter.Init(
        initial_state, initial_revision, capability_flags);
}

bool PersistAcknowledgedState(
    const variasynth::protocol::Frame& response)
{
#if VARIASYNTH_PERSISTENT_PERFORMANCE
    variasynth::protocol::Acknowledgement acknowledgement;
    if(!variasynth::protocol::ParseAcknowledgement(
           response, &acknowledgement))
        return true;
    if(acknowledgement.revision != state_adapter.Revision()
       || acknowledgement.performance_fingerprint
              != variasynth::protocol::PerformanceFingerprint(
                  state_adapter.State()))
        return false;
    return performance_journal.Save(
        state_adapter.State(), acknowledgement.revision);
#else
    (void)response;
    return true;
#endif
}

[[noreturn]] void ResetAfterPersistenceFailure()
{
    NVIC_SystemReset();
    while(true)
    {
    }
}

void InitCycleCounter()
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
#ifdef DWT_LAR
    DWT->LAR = 0xC5ACCE55;
#endif
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void InitTestTone()
{
#if VARIASYNTH_ANALOG_FIXTURE >= 2
    constexpr float kTwoPi = 6.28318530717958647692f;
    for(std::size_t index = 0; index < kFramesPerBlock; ++index)
    {
        test_tone_table[index]
            = std::sin(kTwoPi * static_cast<float>(index)
                       / static_cast<float>(kFramesPerBlock))
              * kTestToneAmplitude;
    }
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

uint8_t ApplyMidiEvent(const variasynth::platform::MidiEvent& event)
{
    using variasynth::platform::MidiEventType;

    const uint8_t part_mask
        = engine.PartMaskForMidiChannel(event.channel);

    switch(event.type)
    {
        case MidiEventType::NoteOn:
            if(part_mask == 0U)
                return 0U;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.NoteOn(part, event.data_one, event.data_two);
            }
            ++midi_note_on_count;
            MarkMidiEvent(kMidiEventNoteOn,
                          event.channel,
                          event.data_one,
                          event.data_two);
            return 0U;

        case MidiEventType::NoteOff:
            if(part_mask == 0U)
                return 0U;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.NoteOff(part, event.data_one);
            }
            ++midi_note_off_count;
            MarkMidiEvent(kMidiEventNoteOff,
                          event.channel,
                          event.data_one,
                          event.data_two);
            return 0U;

        case MidiEventType::ControlChange:
        {
            if(part_mask == 0U)
                return 0U;
            uint8_t dirty_part_mask = 0U;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                const uint8_t bit = static_cast<uint8_t>(1U << part);
                if((part_mask & bit) != 0U
                   && engine.StageControlChange(
                       part, event.data_one, event.data_two))
                    dirty_part_mask |= bit;
            }
            ++midi_parameter_count;
            last_parameter_controller = event.data_one;
            last_parameter_value      = event.data_two;
            MarkMidiEvent(kMidiEventParameter,
                          event.channel,
                          event.data_one,
                          event.data_two);
            return dirty_part_mask;
        }

        case MidiEventType::PitchBend:
        {
            if(part_mask == 0U)
                return 0U;
            const uint16_t bend
                = static_cast<uint16_t>(
                    event.data_one
                    | (static_cast<uint16_t>(event.data_two) << 7U));
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.PitchBend(part, bend);
            }
            ++midi_pitch_bend_count;
            MarkMidiEvent(kMidiEventPitchBend,
                          event.channel,
                          event.data_one,
                          event.data_two);
            return 0U;
        }

        case MidiEventType::ChannelPressure:
            if(part_mask == 0U)
                return 0U;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.ChannelPressure(part, event.data_one);
            }
            ++midi_parameter_count;
            MarkMidiEvent(kMidiEventPressure,
                          event.channel,
                          event.data_one,
                          0U);
            return 0U;

        case MidiEventType::AllNotesOff:
            if(part_mask == 0U)
                return 0U;
            for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.AllNotesOff(part);
            }
            MarkMidiEvent(kMidiEventPanic,
                          event.channel,
                          event.data_one,
                          event.data_two);
            return 0U;

        case MidiEventType::GlobalPanic:
            engine.GlobalPanic();
            MarkMidiEvent(kMidiEventPanic,
                          0U,
                          event.data_one,
                          event.data_two);
            return 0U;

        case MidiEventType::StatePublication:
            // The event loop flushes earlier staged controls before this
            // ordering token and performs the complete publication there.
            return 0U;
    }

    return 0U;
}

uint8_t MidiEventCostUnits(const variasynth::platform::MidiEvent& event)
{
    using variasynth::platform::MidiEventType;
    if(event.type == MidiEventType::GlobalPanic
       || event.type == MidiEventType::StatePublication)
        return 1U;

    const uint8_t mask = engine.PartMaskForMidiChannel(event.channel);
    uint8_t units = 0U;
    for(uint8_t part = 0U; part < RuntimeEngine::kPartCount; ++part)
    {
        if((mask & static_cast<uint8_t>(1U << part)) != 0U)
            ++units;
    }
    return units == 0U ? 1U : units;
}

void ApplyPendingMidiEvents()
{
    if(midi_resync_requested.exchange(false, std::memory_order_acq_rel))
    {
        midi_event_queue.ConsumerDiscardAll();
        state_adapter.ConsumerReject();
        for(uint8_t part = 0; part < RuntimeEngine::kPartCount; ++part)
            engine.AllNotesOff(part);
        ++resync_applied_count;
        MarkMidiEvent(kMidiEventPanic, 0, 123, 0);
    }

    variasynth::platform::MidiEvent event;
    uint8_t applied           = 0;
    uint8_t high_cost_applied = 0;
    uint8_t dirty_part_mask = 0U;
    bool high_cost_blocked = false;
    while(applied < kMaximumEventsPerBlock
          && midi_event_queue.Peek(event))
    {
        const bool high_cost
            = variasynth::platform::IsHighCostMidiEvent(event);
        const uint8_t cost_units
            = high_cost ? MidiEventCostUnits(event) : 0U;
        if(high_cost
           && high_cost_applied + cost_units
                  > kMaximumHighCostEventsPerBlock)
        {
            high_cost_blocked = true;
            break;
        }
        if(!midi_event_queue.Pop(event))
            break;
        if(high_cost)
            high_cost_applied = static_cast<uint8_t>(
                high_cost_applied + cost_units);
        if(event.type
           == variasynth::platform::MidiEventType::StatePublication)
        {
            // A CC before the token must reach its active voices before the
            // complete replacement becomes the raw state for future starts.
            engine.PublishPartParameterTargets(dirty_part_mask);
            dirty_part_mask = 0U;
            state_adapter.ConsumerApply(engine);
        }
        else
            dirty_part_mask |= ApplyMidiEvent(event);
        ++applied;
    }
    engine.PublishPartParameterTargets(dirty_part_mask);

    if(applied > maximum_events_applied)
        maximum_events_applied = applied;
    if((applied == kMaximumEventsPerBlock || high_cost_blocked)
       && midi_event_queue.Size() != 0U)
        ++event_service_limit_count;
}

void FillFixture()
{
#if VARIASYNTH_ANALOG_FIXTURE == 0
    engine.Render(render_buffer, kFramesPerBlock);
#else
    for(std::size_t frame = 0; frame < kFramesPerBlock; ++frame)
    {
#if VARIASYNTH_ANALOG_FIXTURE == 1
        render_buffer[frame] = {0.0f, 0.0f};
#else
        const float sample = test_tone_table[test_tone_index];
        test_tone_index = (test_tone_index + 1U) % kFramesPerBlock;
#if VARIASYNTH_ANALOG_FIXTURE == 2
        render_buffer[frame] = {sample, 0.0f};
#elif VARIASYNTH_ANALOG_FIXTURE == 3
        render_buffer[frame] = {0.0f, sample};
#else
        render_buffer[frame] = {sample, sample};
#endif
#endif
    }
#endif
}

void PublishDiagnosticSnapshotIfRequested()
{
    if(!diagnostic_snapshot_requested.exchange(
           false, std::memory_order_acq_rel))
        return;

    const auto& diagnostics = engine.Diagnostics();
    AnalogDiagnosticSnapshot snapshot;
    snapshot.maximum_render_cycles          = maximum_render_cycles;
    snapshot.maximum_callback_cycles        = maximum_callback_cycles;
    snapshot.maximum_non_render_cycles      = maximum_non_render_cycles;
    snapshot.render_over_70_count           = render_over_70_count;
    snapshot.callback_deadline_miss_count   = callback_deadline_miss_count;
    snapshot.event_service_limit_count      = event_service_limit_count;
    snapshot.event_queue_overflow_count
        = midi_queue_overflow_count.load(std::memory_order_acquire);
    snapshot.maximum_event_queue_depth
        = maximum_event_queue_depth.load(std::memory_order_acquire);
    snapshot.resync_applied_count           = resync_applied_count;
    snapshot.active_voices                  = diagnostics.active_voices;
    snapshot.stolen_voice_count             = diagnostics.stolen_voice_count;
    snapshot.compatible_retarget_count
        = diagnostics.compatible_retarget_count;
    snapshot.incompatible_replacement_count
        = diagnostics.incompatible_replacement_count;
    snapshot.boundary_step_count
        = diagnostics.boundary_step_over_threshold_count;
    snapshot.output_step_count
        = diagnostics.output_step_over_threshold_count;
    snapshot.midi_note_on_count       = midi_note_on_count;
    snapshot.midi_note_off_count      = midi_note_off_count;
    snapshot.midi_parameter_count     = midi_parameter_count;
    snapshot.midi_pitch_bend_count    = midi_pitch_bend_count;
    snapshot.maximum_boundary_step
        = diagnostics.maximum_boundary_step_hold;
    snapshot.maximum_interior_step
        = diagnostics.maximum_interior_step_hold;
    snapshot.maximum_output_step
        = diagnostics.maximum_output_step_hold;
    snapshot.maximum_events_applied        = maximum_events_applied;
    snapshot.last_step_event_mask          = last_step_event_mask;
    snapshot.last_boundary_step_event_mask
        = last_boundary_step_event_mask;
    snapshot.last_boundary_step_event_part
        = last_boundary_step_event_part;
    snapshot.last_boundary_step_data_one
        = last_boundary_step_data_one;
    snapshot.last_boundary_step_data_two
        = last_boundary_step_data_two;
    snapshot.last_parameter_controller
        = last_parameter_controller;
    snapshot.last_parameter_value = last_parameter_value;

    if(!diagnostic_snapshot_queue.Push(snapshot))
        snapshot_drop_count.fetch_add(1U, std::memory_order_relaxed);

    maximum_render_cycles             = 0;
    maximum_callback_cycles           = 0;
    maximum_non_render_cycles         = 0;
    maximum_events_applied            = 0;
    last_step_event_mask              = 0;
    last_boundary_step_event_mask     = 0;
    last_boundary_step_event_part     = 0;
    last_boundary_step_data_one       = 0;
    last_boundary_step_data_two       = 0;
    engine.ResetStepHolds();
}

void AudioCallback(daisy::AudioHandle::InputBuffer,
                   daisy::AudioHandle::OutputBuffer output,
                   std::size_t                      frame_count)
{
    const uint32_t callback_start_cycles = DWT->CYCCNT;
    PublishDiagnosticSnapshotIfRequested();

    if(output == nullptr || output[0] == nullptr || output[1] == nullptr
       || frame_count != kFramesPerBlock)
    {
        unexpected_block_count.fetch_add(
            1U, std::memory_order_relaxed);
        if(output != nullptr && output[0] != nullptr && output[1] != nullptr)
        {
            const std::size_t bounded_frames
                = frame_count > 256U ? 256U : frame_count;
            for(std::size_t frame = 0; frame < bounded_frames; ++frame)
            {
                output[0][frame] = 0.0f;
                output[1][frame] = 0.0f;
            }
        }
        return;
    }

    ApplyPendingMidiEvents();

    const uint32_t render_start_cycles = DWT->CYCCNT;
    const uint32_t step_count_before
        = engine.Diagnostics().output_step_over_threshold_count;
    const uint32_t boundary_step_count_before
        = engine.Diagnostics().boundary_step_over_threshold_count;
    const float boundary_step_maximum_before
        = engine.Diagnostics().maximum_boundary_step_hold;

    FillFixture();

#if VARIASYNTH_ANALOG_FIXTURE == 0
    if(engine.Diagnostics().output_step_over_threshold_count
       != step_count_before)
        last_step_event_mask |= midi_event_mask_since_render;
    if(engine.Diagnostics().boundary_step_over_threshold_count
       != boundary_step_count_before
       && engine.Diagnostics().maximum_boundary_step_hold
              > boundary_step_maximum_before)
    {
        last_boundary_step_event_mask
            = midi_event_mask_since_render;
        if(midi_event_mask_since_render == 0U)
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
#else
    (void)step_count_before;
    (void)boundary_step_count_before;
    (void)boundary_step_maximum_before;
#endif

    midi_event_mask_since_render     = 0;
    midi_event_part_since_render     = 0;
    midi_event_data_one_since_render = 0;
    midi_event_data_two_since_render = 0;

    const uint32_t render_cycles = DWT->CYCCNT - render_start_cycles;
    if(render_cycles > maximum_render_cycles)
        maximum_render_cycles = render_cycles;

    const uint32_t cycle_budget = SystemCoreClock / 1000U;
    if(render_cycles * 10U > cycle_budget * 7U)
        ++render_over_70_count;

    for(std::size_t frame = 0; frame < kFramesPerBlock; ++frame)
    {
        output[0][frame] = render_buffer[frame].left;
        output[1][frame] = render_buffer[frame].right;
    }

    const uint32_t callback_cycles
        = DWT->CYCCNT - callback_start_cycles;
    if(callback_cycles > maximum_callback_cycles)
        maximum_callback_cycles = callback_cycles;
    const uint32_t non_render_cycles
        = callback_cycles >= render_cycles
              ? callback_cycles - render_cycles
              : 0U;
    if(non_render_cycles > maximum_non_render_cycles)
        maximum_non_render_cycles = non_render_cycles;
    if(callback_cycles > cycle_budget)
        ++callback_deadline_miss_count;
}

void RequestMidiResync()
{
    bool expected = false;
    midi_resync_requested.compare_exchange_strong(
        expected,
        true,
        std::memory_order_acq_rel,
        std::memory_order_acquire);
}

void ObserveEventQueueDepth()
{
    const uint32_t depth
        = static_cast<uint32_t>(midi_event_queue.Size());
    const uint32_t maximum
        = maximum_event_queue_depth.load(std::memory_order_relaxed);
    if(depth > maximum)
        maximum_event_queue_depth.store(depth, std::memory_order_release);
}

void QueueProtocolResponse(const variasynth::protocol::Frame& response)
{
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

    const variasynth::platform::MidiEvent publication = {
        variasynth::platform::MidiEventType::StatePublication,
        0U,
        0U,
        0U,
    };
    if(!midi_event_queue.Push(publication))
    {
        midi_queue_overflow_count.fetch_add(
            1U, std::memory_order_relaxed);
        RequestMidiResync();
        if(state_adapter.CancelStaged(request, &response))
            QueueProtocolResponse(response);
        return;
    }
    ObserveEventQueueDepth();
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

void ServiceProtocolCompletion(bool mounted)
{
    // A concurrent request may already be returning a typed Busy response.
    // Keep the original callback result owned until that bounded stream drains
    // so its acknowledgement cannot be committed and then silently dropped.
    if(state_output.Active())
        return;
    variasynth::protocol::Frame response;
    if(!state_adapter.PollResponse(&response))
        return;
    if(!PersistAcknowledgedState(response))
        ResetAfterPersistenceFailure();
    if(mounted)
        QueueProtocolResponse(response);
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

void ProcessMidi()
{
    uint8_t packet[4];
    uint8_t packet_count = 0;
    while(packet_count < kMaximumPacketsPerService
          && tud_midi_packet_read(packet))
    {
        ++packet_count;
        if(HandleProtocolPacket(packet))
            continue;

        variasynth::platform::MidiEvent event;
        if(!variasynth::platform::DecodeUsbMidiPacket(packet, event))
            continue;

        if(midi_resync_requested.load(std::memory_order_acquire))
            continue;

        if(!midi_event_queue.Push(event))
        {
            midi_queue_overflow_count.fetch_add(
                1U, std::memory_order_relaxed);
            RequestMidiResync();
            continue;
        }
        ObserveEventQueueDepth();
    }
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
    if(!tud_midi_mounted() || state_output.Active())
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

uint8_t StepValue(float value)
{
    if(!(value > 0.0f))
        return 0;
    return MidiValue(
        static_cast<uint32_t>(value * 127.0f + 0.5f));
}

void QueueDiagnosticReport(const AnalogDiagnosticSnapshot& snapshot)
{
    const uint32_t budget = SystemCoreClock / 1000U;
    const uint32_t callback_load
        = budget == 0U
              ? 0U
              : static_cast<uint32_t>(
                    (static_cast<uint64_t>(
                         snapshot.maximum_callback_cycles)
                     * 100U)
                    / budget);
    const uint32_t render_load
        = budget == 0U
              ? 0U
              : static_cast<uint32_t>(
                    (static_cast<uint64_t>(
                         snapshot.maximum_render_cycles)
                     * 100U)
                    / budget);
    const uint32_t non_render_load
        = budget == 0U
              ? 0U
              : static_cast<uint32_t>(
                    (static_cast<uint64_t>(
                         snapshot.maximum_non_render_cycles)
                     * 100U)
                    / budget);

    QueueDiagnostic(98, MidiValue(non_render_load));
    QueueDiagnostic(
        99,
        static_cast<uint8_t>(
            snapshot.callback_deadline_miss_count & 0x7fU));
    QueueDiagnostic(100, MidiValue(callback_load));
    QueueDiagnostic(
        101, MidiValue(snapshot.maximum_event_queue_depth));
    QueueDiagnostic(102, MidiValue(snapshot.active_voices));
    QueueDiagnostic(103, MidiValue(render_load));
    QueueDiagnostic(
        104,
        static_cast<uint8_t>(
            snapshot.stolen_voice_count & 0x7fU));
    QueueDiagnostic(
        105,
        static_cast<uint8_t>(
            snapshot.event_queue_overflow_count & 0x7fU));
    QueueDiagnostic(
        106,
        static_cast<uint8_t>(
            snapshot.render_over_70_count & 0x7fU));
    QueueDiagnostic(
        107,
        static_cast<uint8_t>(
            snapshot.event_service_limit_count & 0x7fU));
    QueueDiagnostic(
        108,
        static_cast<uint8_t>(
            snapshot.compatible_retarget_count & 0x7fU));
    QueueDiagnostic(
        109,
        static_cast<uint8_t>(
            snapshot.incompatible_replacement_count & 0x7fU));
    QueueDiagnostic(
        110,
        static_cast<uint8_t>(
            snapshot.boundary_step_count & 0x7fU));
    QueueDiagnostic(111, snapshot.last_boundary_step_event_mask);
    QueueDiagnostic(112, StepValue(snapshot.maximum_boundary_step));
    QueueDiagnostic(113, StepValue(snapshot.maximum_interior_step));
    QueueDiagnostic(
        114,
        static_cast<uint8_t>(
            snapshot.resync_applied_count & 0x7fU));
    QueueDiagnostic(115, snapshot.last_boundary_step_event_part);
    QueueDiagnostic(116, snapshot.last_boundary_step_data_one);
    QueueDiagnostic(117, snapshot.last_boundary_step_data_two);
    QueueDiagnostic(
        118,
        static_cast<uint8_t>(
            snapshot.midi_note_on_count & 0x7fU));
    QueueDiagnostic(
        119,
        static_cast<uint8_t>(
            snapshot.midi_note_off_count & 0x7fU));
    QueueDiagnostic(
        120,
        static_cast<uint8_t>(
            snapshot.midi_parameter_count & 0x7fU));
    QueueDiagnostic(
        121,
        static_cast<uint8_t>(
            snapshot.midi_pitch_bend_count & 0x7fU));
    QueueDiagnostic(122, snapshot.maximum_events_applied);
    QueueDiagnostic(123, snapshot.last_parameter_controller);
    QueueDiagnostic(124, snapshot.last_parameter_value);
    QueueDiagnostic(
        125,
        static_cast<uint8_t>(
            snapshot.output_step_count & 0x7fU));
    QueueDiagnostic(126, snapshot.last_step_event_mask);
    QueueDiagnostic(127, StepValue(snapshot.maximum_output_step));
}

void ServiceDiagnosticSnapshot(uint32_t now,
                               uint32_t& last_diagnostic_tick)
{
    AnalogDiagnosticSnapshot snapshot;
    if(diagnostic_snapshot_queue.Pop(snapshot))
    {
        waiting_for_snapshot = false;
        QueueDiagnosticReport(snapshot);
    }

    if(now - last_diagnostic_tick < 1000U
       || waiting_for_snapshot
       || diagnostic_message_index < diagnostic_message_count)
        return;

    last_diagnostic_tick = now;
    waiting_for_snapshot = true;
    diagnostic_snapshot_requested.store(
        true, std::memory_order_release);
}

void UpdateLed(uint32_t now)
{
    if(midi_queue_overflow_count.load(std::memory_order_acquire) != 0U
       || unexpected_block_count.load(std::memory_order_relaxed) != 0U
       || snapshot_drop_count.load(std::memory_order_relaxed) != 0U)
    {
        hardware.SetLed(((now / 100U) & 1U) != 0U);
    }
    else if(tud_mounted())
        hardware.SetLed(((now / 500U) & 1U) != 0U);
    else
        hardware.SetLed(((now / 100U) % 10U) == 0U);
}

} // namespace

int main()
{
    hardware.Init(VARIASYNTH_CPU_BOOST != 0);
#if VARIASYNTH_QSPI_ATTESTATION
    VariasynthQspiAttestationInit();
#endif
    hardware.SetAudioBlockSize(kFramesPerBlock);
    InitCycleCounter();
    InitTestTone();
    engine.Init(static_cast<float>(kTargetSampleRate), engine_storage);
    const bool state_adapter_ready = InitializeStateAuthority();

    if(hardware.AudioSampleRate() != static_cast<float>(kTargetSampleRate)
       || hardware.AudioBlockSize() != kFramesPerBlock
       || !state_adapter_ready
       || !variasynth::platform::InitMidiUsbDevice())
    {
        while(true)
        {
            hardware.SetLed(true);
            daisy::System::Delay(75);
            hardware.SetLed(false);
            daisy::System::Delay(75);
        }
    }

    hardware.StartAudio(AudioCallback);

    uint32_t last_diagnostic_tick = HAL_GetTick();
    bool     usb_was_mounted      = false;
    while(true)
    {
        tud_task();
        ProcessMidi();
        const bool mounted = tud_mounted();
        ServiceProtocolCompletion(mounted);
        PumpProtocolOutput();
        PumpDiagnostics();

        if(usb_was_mounted && !mounted)
        {
            RequestMidiResync();
            ResetProtocolTransport();
        }
        usb_was_mounted = mounted;

        const uint32_t now = HAL_GetTick();
#if VARIASYNTH_QSPI_ATTESTATION
        if(!state_output.Active())
            VariasynthQspiAttestationPump(now);
#endif
        ServiceDiagnosticSnapshot(now, last_diagnostic_tick);
        UpdateLed(now);
    }
}
