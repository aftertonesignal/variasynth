#include "engine/factory_defaults.hpp"
#include "engine_test_fixture.hpp"
#include "platform/midi_event.hpp"
#include "platform/spsc_queue.hpp"
#include "protocol/firmware_state_adapter.hpp"

#include <cstdlib>
#include <iostream>

namespace
{

namespace protocol = variasynth::protocol;
using TestEngine = variasynth_test::Engine;

int failures = 0;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

variasynth::PerformanceState MakeInitialPerformance()
{
    variasynth::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    performance.stereo_motion = {};
    return performance;
}

void TestCapabilityPropagation()
{
    const auto initial = MakeInitialPerformance();
    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(
               initial,
               5U,
               protocol::kDefaultDeviceCapabilities
                   | protocol::kCapabilityPersistentPerformance),
           "firmware adapter must accept the durable capability");

    protocol::Frame request;
    protocol::Frame response;
    protocol::Capabilities capabilities;
    Expect(protocol::MakeDiscoverRequest(1U, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::ImmediateResponse
               && protocol::ParseCapabilitiesResponse(
                   response, &capabilities)
               && capabilities.performance_revision == 5U
               && (capabilities.flags
                   & protocol::kCapabilityPersistentPerformance)
                      != 0U,
           "discovery must expose the adapter's durable contract");
}

void TestDelayedCommitAndBusyResponse()
{
    TestEngine engine;
    engine.Init(48000.0f);
    variasynth::PerformanceState initial;
    Expect(engine.CapturePerformance(&initial),
           "initialized Engine must expose initial authority state");

    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(initial, 70U) && adapter.IsInitialized(),
           "firmware adapter must initialize from exact Engine state");

    protocol::Frame request;
    protocol::Frame response;
    Expect(protocol::MakeQueryRequest(
               1U, protocol::ResourceKind::Performance, 0U, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::ImmediateResponse,
           "idle adapter must answer an authority query immediately");
    protocol::PerformanceTransfer query;
    Expect(protocol::ParsePerformanceStateResponse(response, &query)
               && query.revision == 70U
               && protocol::PerformanceFingerprint(query.performance)
                      == protocol::PerformanceFingerprint(initial),
           "query must report exact initialized state and revision");

    auto replacement = variasynth::MakePrismKnockFactoryProgram();
    replacement.phasine.parameters.distortion = 0.91f;
    Expect(protocol::MakeProgramUpdateRequest(
               2U, 0U, 70U, replacement, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged,
           "valid update must stage without an early acknowledgement");
    Expect(adapter.Busy() && adapter.Revision() == 70U
               && engine.PartProgram(0U).structure_id
                      == variasynth::StructureId::Modaline,
           "staging must mutate neither Engine nor authority revision");

    protocol::Frame concurrent_query;
    Expect(protocol::MakeQueryRequest(3U,
                                      protocol::ResourceKind::Performance,
                                      0U,
                                      &concurrent_query)
               && adapter.ReceiveFrame(concurrent_query, &response)
                      == protocol::AdapterReceiveResult::ImmediateResponse,
           "one outstanding publication must reject concurrent requests");
    protocol::ErrorResponse busy;
    Expect(protocol::ParseErrorResponse(response, &busy)
               && busy.error == protocol::ErrorCode::Busy
               && busy.current_revision == 70U,
           "concurrent request must receive a typed current-revision Busy");

    Expect(adapter.ConsumerApply(engine)
               && engine.PartProgram(0U).structure_id
                      == variasynth::StructureId::Phasine
               && adapter.Revision() == 70U && adapter.Busy(),
           "Engine publication must complete before authority advances");
    Expect(adapter.PollResponse(&response) && !adapter.Busy(),
           "main loop must resolve one completed publication");
    protocol::Acknowledgement acknowledgement;
    Expect(protocol::ParseAcknowledgement(response, &acknowledgement)
               && acknowledgement.revision == 71U
               && acknowledgement.acknowledged_type
                      == protocol::MessageType::ProgramUpdateRequest
               && acknowledgement.performance_fingerprint
                      == protocol::PerformanceFingerprint(adapter.State())
               && adapter.Revision() == 71U,
           "acknowledgement must attest only committed Engine state");
}

void TestPublicationFailureAndCancellation()
{
    const auto initial = MakeInitialPerformance();
    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(initial, 9U),
           "failure fixture adapter must initialize");

    protocol::Frame request;
    protocol::Frame response;
    auto replacement = initial;
    replacement.stereo_motion.mix = 0.32f;
    Expect(protocol::MakePerformanceUpdateRequest(
               10U, 9U, replacement, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged,
           "valid complete state must stage for failure fixture");

    variasynth::Engine uninitialized_engine;
    Expect(adapter.ConsumerApply(uninitialized_engine)
               && adapter.PollResponse(&response),
           "consumer failure must still resolve to one response");
    protocol::ErrorResponse error;
    Expect(protocol::ParseErrorResponse(response, &error)
               && error.error == protocol::ErrorCode::Internal
               && error.current_revision == 9U && adapter.Revision() == 9U
               && protocol::PerformanceFingerprint(adapter.State())
                      == protocol::PerformanceFingerprint(initial),
           "failed Engine publication must preserve authority exactly");

    Expect(protocol::MakePerformanceUpdateRequest(
               11U, 9U, replacement, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged
               && adapter.CancelStaged(request, &response),
           "failed ordering-token enqueue must cancel staged storage");
    Expect(protocol::ParseErrorResponse(response, &error)
               && error.error == protocol::ErrorCode::Busy
               && !adapter.Busy() && adapter.Revision() == 9U,
           "cancelled staging must return Busy without stranding authority");
}

void TestProgramUpdateLeavesOtherPartsAlone()
{
    // A control change is a performance gesture on the live Part. An update
    // that names one Part must not publish the stored copy of every other
    // Part over those gestures.
    TestEngine engine;
    engine.Init(48000.0f);
    variasynth::PerformanceState initial;
    Expect(engine.CapturePerformance(&initial),
           "gesture fixture must capture initial Engine state");
    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(initial, 30U),
           "gesture fixture adapter must initialize");

    // Part 1 is the factory Stringline Program; CC 18 is its decay.
    const float stored_decay
        = initial.programs[1U].stringline.parameters.decay_seconds;
    // The result reports whether a live target needs publication, which a
    // next-note parameter does not; the edit itself is checked below.
    engine.StageControlChange(1U, 18U, 127U);
    const float edited_decay
        = engine.PartProgram(1U).stringline.parameters.decay_seconds;
    Expect(edited_decay != stored_decay,
           "gesture fixture's live edit must move the Part's decay");

    protocol::Frame request;
    protocol::Frame response;
    auto replacement = variasynth::MakePrismKnockFactoryProgram();
    Expect(protocol::MakeProgramUpdateRequest(
               31U, 0U, 30U, replacement, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged
               && adapter.ConsumerApply(engine)
               && adapter.PollResponse(&response),
           "gesture fixture must publish one Program update");
    protocol::Acknowledgement acknowledgement;
    Expect(protocol::ParseAcknowledgement(response, &acknowledgement)
               && acknowledgement.revision == 31U
               && engine.PartProgram(0U).structure_id
                      == variasynth::StructureId::Phasine,
           "a Program update must replace the Part it names");
    Expect(engine.PartProgram(1U).stringline.parameters.decay_seconds
               == edited_decay,
           "a Program update must not undo a live edit on another Part");
    Expect(adapter.State().programs[1U].stringline.parameters.decay_seconds
               == stored_decay,
           "a live edit must not enter the stored Performance");

    // A complete Performance is a load: it replaces every Part.
    Expect(protocol::MakePerformanceUpdateRequest(
               32U, 31U, adapter.State(), &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged
               && adapter.ConsumerApply(engine)
               && adapter.PollResponse(&response)
               && engine.PartProgram(1U).stringline.parameters.decay_seconds
                      == stored_decay,
           "a complete Performance update must replace every Part");
}

void TestErrorFramesAreNeverAnswered()
{
    // If a host routes the device's output back to its input, every reply
    // comes back as a request. Answering an error with another error would
    // keep that exchange alive for ever.
    const auto initial = MakeInitialPerformance();
    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(initial, 40U),
           "reflection fixture adapter must initialize");

    protocol::Frame frame;
    protocol::Frame response;
    Expect(protocol::MakeQueryRequest(
               41U, protocol::ResourceKind::Performance, 0U, &frame),
           "reflection fixture must build its opening query");
    std::size_t replies = 0U;
    for(std::size_t hop = 0U; hop < 16U; ++hop)
    {
        if(adapter.ReceiveFrame(frame, &response)
           != protocol::AdapterReceiveResult::ImmediateResponse)
            break;
        ++replies;
        frame = response;
    }
    Expect(replies == 2U,
           "a reflected reply must draw one error and then silence");

    // The same holds while a publication occupies the adapter.
    Expect(protocol::MakePerformanceUpdateRequest(
               42U, 40U, initial, &frame)
               && adapter.ReceiveFrame(frame, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged
               && adapter.Busy(),
           "reflection fixture must occupy the adapter");
    protocol::ErrorResponse busy;
    busy.failed_type      = protocol::MessageType::QueryRequest;
    busy.error            = protocol::ErrorCode::Busy;
    busy.resource         = protocol::ResourceKind::Performance;
    busy.current_revision = 40U;
    Expect(protocol::MakeErrorResponse(43U, busy, &frame)
               && adapter.ReceiveFrame(frame, &response)
                      == protocol::AdapterReceiveResult::InvalidArgument,
           "a busy adapter must not answer an error frame either");
}

void TestStateTokenPreservesMidiOrder()
{
    TestEngine engine;
    engine.Init(48000.0f);
    variasynth::PerformanceState initial;
    Expect(engine.CapturePerformance(&initial),
           "ordering fixture must capture initial Engine state");
    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(initial, 1U),
           "ordering fixture adapter must initialize");

    auto replacement = initial;
    replacement.programs[0U] = variasynth::MakePrismKnockFactoryProgram();
    protocol::Frame request;
    protocol::Frame response;
    Expect(protocol::MakePerformanceUpdateRequest(
               20U, 1U, replacement, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged,
           "ordering fixture must stage complete state");

    using Event = variasynth::platform::MidiEvent;
    using Type  = variasynth::platform::MidiEventType;
    variasynth::platform::SpscQueue<Event, 8U> queue;
    Expect(queue.Push({Type::NoteOn, 0U, 60U, 100U})
               && queue.Push({Type::StatePublication, 0U, 0U, 0U})
               && queue.Push({Type::NoteOn, 0U, 67U, 100U}),
           "ordering fixture must enqueue MIDI around state token");

    Event event;
    while(queue.Pop(event))
    {
        if(event.type == Type::NoteOn)
        {
            const uint8_t part_mask
                = engine.PartMaskForMidiChannel(event.channel);
            for(uint8_t part = 0U; part < 4U; ++part)
            {
                if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    engine.NoteOn(part, event.data_one, event.data_two);
            }
        }
        else if(event.type == Type::StatePublication)
            Expect(adapter.ConsumerApply(engine),
                   "state token must consume one staged publication");
    }
    Expect(engine.Voice(0U).note == 60U
               && engine.Voice(0U).structure
                      == variasynth::StructureId::Modaline
               && engine.Voice(1U).note == 67U
               && engine.Voice(1U).structure
                      == variasynth::StructureId::Phasine,
           "FIFO state token must separate old-state and new-state notes");
    Expect(adapter.PollResponse(&response),
           "ordered state publication must produce its delayed ack");
}

void TestPressureBeforeStateTokenIsNotDropped()
{
    TestEngine through_adapter;
    TestEngine expected;
    TestEngine without_pressure;
    through_adapter.Init(48000.0f);
    expected.Init(48000.0f);
    without_pressure.Init(48000.0f);

    auto initial = MakeInitialPerformance();
    initial.programs[0U] = variasynth::MakePrismKnockFactoryProgram();
    initial.programs[0U].pressure_depth = 0.75f;
    Expect(through_adapter.PublishPerformance(initial)
               && expected.PublishPerformance(initial)
               && without_pressure.PublishPerformance(initial),
           "pressure-ordering fixtures must share one complete state");

    protocol::FirmwareStateAdapter adapter;
    Expect(adapter.Init(initial, 1U),
           "pressure-ordering adapter must initialize");
    Expect(through_adapter.NoteOn(0U, 60U, 112U)
               && expected.NoteOn(0U, 60U, 112U)
               && without_pressure.NoteOn(0U, 60U, 112U),
           "pressure-ordering voices must start identically");

    through_adapter.ChannelPressure(0U, 127U);
    expected.ChannelPressure(0U, 127U);

    protocol::Frame request;
    protocol::Frame response;
    Expect(protocol::MakePerformanceUpdateRequest(
               30U, 1U, initial, &request)
               && adapter.ReceiveFrame(request, &response)
                      == protocol::AdapterReceiveResult::PublicationStaged
               && adapter.ConsumerApply(through_adapter)
               && adapter.PollResponse(&response),
           "identical state token must complete after pending pressure");

    variasynth::StereoFrame adapter_block[48] = {};
    variasynth::StereoFrame expected_block[48] = {};
    variasynth::StereoFrame neutral_block[48] = {};
    through_adapter.Render(adapter_block, 48U);
    expected.Render(expected_block, 48U);
    without_pressure.Render(neutral_block, 48U);

    bool exact = true;
    bool pressure_observable = false;
    for(std::size_t frame = 0U; frame < 48U; ++frame)
    {
        exact = exact
                && adapter_block[frame].left == expected_block[frame].left
                && adapter_block[frame].right == expected_block[frame].right;
        pressure_observable
            = pressure_observable
              || expected_block[frame].left != neutral_block[frame].left
              || expected_block[frame].right != neutral_block[frame].right;
    }
    Expect(exact && pressure_observable,
           "pressure before a state token must match ordinary ordered render");
}

} // namespace

int main()
{
    TestCapabilityPropagation();
    TestDelayedCommitAndBusyResponse();
    TestPublicationFailureAndCancellation();
    TestProgramUpdateLeavesOtherPartsAlone();
    TestErrorFramesAreNeverAnswered();
    TestStateTokenPreservesMidiOrder();
    TestPressureBeforeStateTokenIsNotDropped();
    if(failures == 0)
        std::cout << "firmware_state_adapter_tests: pass\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
