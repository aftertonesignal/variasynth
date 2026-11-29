#include "engine/factory_defaults.hpp"
#include "modaline_body_control.hpp"
#include "program_editor_model.hpp"
#include "protocol/device_endpoint.hpp"
#include "protocol_session.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <set>

namespace
{

namespace protocol = variasynth::protocol;
using variasynth::controller::ProtocolSession;
using variasynth::controller::ProtocolSessionResult;
using variasynth::controller::ProtocolSessionState;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

protocol::PerformanceState MakePerformance()
{
    protocol::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    performance.stereo_motion.mix           = 0.18f;
    performance.stereo_motion.rate_hz       = 0.64f;
    performance.stereo_motion.depth_seconds = 0.0019f;
    return performance;
}

bool Exchange(ProtocolSession& session,
              protocol::DeviceEndpoint& endpoint,
              const protocol::Frame& request,
              protocol::Frame& next_request,
              ProtocolSessionResult expected)
{
    protocol::Frame response;
    return endpoint.HandleRequest(request, &response)
           && session.Handle(response, &next_request) == expected;
}

void BringReady(ProtocolSession& session,
                protocol::DeviceEndpoint& endpoint)
{
    protocol::Frame request;
    protocol::Frame next;
    Expect(session.Connect(&request)
               && session.State()
                      == ProtocolSessionState::AwaitingCapabilities,
           "connect must begin discovery");
    Expect(Exchange(session,
                    endpoint,
                    request,
                    next,
                    ProtocolSessionResult::Outgoing),
           "capabilities must trigger complete Performance query");
    Expect(Exchange(session,
                    endpoint,
                    next,
                    request,
                    ProtocolSessionResult::Ready)
               && session.State() == ProtocolSessionState::Ready
               && session.SnapshotIsCurrent()
               && session.Revision() == endpoint.Revision(),
           "authoritative Performance response must make session ready");
}

void TestDiscoveryAndUpdates()
{
    protocol::DeviceEndpoint endpoint(MakePerformance(), 70U);
    ProtocolSession session;
    BringReady(session, endpoint);
    Expect(!session.SupportsPersistentPerformance(),
           "default endpoint must not claim durable Performance storage");

    auto program = variasynth::MakeTautwireFactoryProgram();
    program.stringline.parameters.hardness = 0.91f;
    protocol::Frame request;
    protocol::Frame unused;
    Expect(session.BeginProgramUpdate(2U, program, &request)
               && session.State() == ProtocolSessionState::AwaitingUpdate,
           "ready session must form complete Program update");
    Expect(Exchange(session,
                    endpoint,
                    request,
                    unused,
                    ProtocolSessionResult::Ready)
               && session.Revision() == 71U
               && session.SnapshotIsCurrent(),
           "matching acknowledgement must publish proposed Program");

    auto performance = session.Snapshot();
    performance.stereo_motion.mix = 0.42f;
    Expect(session.BeginPerformanceUpdate(performance, &request),
           "ready session must form complete Performance update");
    Expect(Exchange(session,
                    endpoint,
                    request,
                    unused,
                    ProtocolSessionResult::Ready)
               && session.Revision() == 72U,
           "matching Performance acknowledgement must become current");
}

void TestPersistentPerformanceCapability()
{
    protocol::DeviceEndpoint endpoint(
        MakePerformance(),
        70U,
        protocol::kDefaultDeviceCapabilities
            | protocol::kCapabilityPersistentPerformance);
    ProtocolSession session;
    BringReady(session, endpoint);
    Expect(session.SupportsPersistentPerformance(),
           "controller session must retain the durable Performance capability");
    session.Disconnect();
    Expect(!session.SupportsPersistentPerformance(),
           "disconnect must discard stale device capabilities");
}

void TestConflictReconciliation()
{
    protocol::DeviceEndpoint endpoint(MakePerformance(), 100U);
    ProtocolSession session;
    BringReady(session, endpoint);

    auto outside = endpoint.State();
    outside.stereo_motion.rate_hz = 1.7f;
    protocol::Frame outside_request;
    protocol::Frame outside_response;
    Expect(protocol::MakePerformanceUpdateRequest(
               800U, 100U, outside, &outside_request)
               && endpoint.HandleRequest(
                   outside_request, &outside_response)
               && endpoint.Revision() == 101U,
           "conflict fixture must advance device authority externally");

    auto stale_edit = session.Snapshot().programs[0];
    stale_edit.modaline.parameters.rigidity = 0.11f;
    protocol::Frame request;
    protocol::Frame query;
    Expect(session.BeginProgramUpdate(0U, stale_edit, &request),
           "stale host must still form update against known revision");
    Expect(Exchange(session,
                    endpoint,
                    request,
                    query,
                    ProtocolSessionResult::Outgoing)
               && session.State()
                      == ProtocolSessionState::AwaitingPerformance,
           "revision conflict must trigger complete reconciliation query");
    protocol::Frame unused;
    Expect(Exchange(session,
                    endpoint,
                    query,
                    unused,
                    ProtocolSessionResult::Ready)
               && session.Revision() == 101U
               && session.Snapshot().stereo_motion.rate_hz == 1.7f,
           "reconciliation must adopt device truth, not retry stale write");
}

void TestDisconnectAndStaleResponse()
{
    protocol::DeviceEndpoint endpoint(MakePerformance(), 30U);
    ProtocolSession session;
    protocol::Frame first_discovery;
    Expect(session.Connect(&first_discovery),
           "disconnect fixture must begin discovery");
    protocol::Frame delayed_response;
    Expect(endpoint.HandleRequest(first_discovery, &delayed_response),
           "device must form delayed response fixture");
    session.Disconnect();
    protocol::Frame outgoing;
    Expect(session.Handle(delayed_response, &outgoing)
               == ProtocolSessionResult::Ignored
               && session.State() == ProtocolSessionState::Disconnected,
           "response after disconnect must not revive session");

    protocol::Frame second_discovery;
    Expect(session.Connect(&second_discovery)
               && second_discovery.transaction_id
                      != first_discovery.transaction_id,
           "reconnect must use a fresh transaction identity");
    Expect(session.Handle(delayed_response, &outgoing)
               == ProtocolSessionResult::Ignored,
           "pre-disconnect response must remain stale after reconnect");
}

void TestFingerprintMismatchAndCapabilitiesFault()
{
    protocol::DeviceEndpoint endpoint(MakePerformance(), 10U);
    ProtocolSession session;
    BringReady(session, endpoint);

    auto program = session.Snapshot().programs[3];
    program.glassine.parameters.speed = 0.92f;
    protocol::Frame request;
    Expect(session.BeginProgramUpdate(3U, program, &request),
           "fingerprint fixture must begin update");
    protocol::Frame response;
    Expect(endpoint.HandleRequest(request, &response),
           "device must acknowledge fingerprint fixture");
    response.payload[12] ^= 1U;
    protocol::Frame query;
    Expect(session.Handle(response, &query)
               == ProtocolSessionResult::Outgoing
               && session.State()
                      == ProtocolSessionState::AwaitingPerformance,
           "wrong whole-state fingerprint must force full query");

    ProtocolSession incompatible;
    protocol::Frame discovery;
    Expect(incompatible.Connect(&discovery),
           "incompatible fixture must begin discovery");
    protocol::Capabilities capabilities;
    capabilities.part_count = 3U;
    Expect(protocol::MakeCapabilitiesResponse(
               discovery.transaction_id, capabilities, &response),
           "incompatible capabilities fixture must encode");
    Expect(incompatible.Handle(response, &query)
               == ProtocolSessionResult::Fault
               && incompatible.State() == ProtocolSessionState::Fault,
           "incompatible product topology must fail closed");
}

void TestInterruptedUpdateReconciliation()
{
    protocol::DeviceEndpoint endpoint(MakePerformance(), 55U);
    ProtocolSession session;
    BringReady(session, endpoint);

    auto uncommitted = session.Snapshot().programs[0];
    uncommitted.modaline.parameters.contact_position = 0.88f;
    protocol::Frame abandoned_update;
    Expect(session.BeginProgramUpdate(
               0U, uncommitted, &abandoned_update),
           "interruption fixture must begin an update");

    protocol::Frame recovery_query;
    Expect(session.RecoverInterruptedTransfer(&recovery_query)
               && recovery_query.type == protocol::MessageType::QueryRequest
               && recovery_query.transaction_id
                      != abandoned_update.transaction_id
               && session.State()
                      == ProtocolSessionState::AwaitingPerformance,
           "interrupted update must become a fresh complete query");

    protocol::Frame delayed_ack;
    Expect(endpoint.HandleRequest(abandoned_update, &delayed_ack),
           "delayed update fixture must be accepted by device");
    protocol::Frame unused;
    Expect(session.Handle(delayed_ack, &unused)
               == ProtocolSessionResult::Ignored,
           "late acknowledgement for abandoned transaction must be ignored");

    protocol::Frame response;
    Expect(endpoint.HandleRequest(recovery_query, &response)
               && session.Handle(response, &unused)
                      == ProtocolSessionResult::Ready
               && session.Revision() == endpoint.Revision()
               && session.Snapshot().programs[0]
                      .modaline.parameters.contact_position == 0.88f,
           "recovery query must converge even when old write arrived late");
}

void TestBusyReplyToReconcilingQueryIsRetryable()
{
    // An update times out because the device is still publishing it. The
    // session asks for the complete Performance, and the device, still
    // occupied, answers Busy. That must not strand the session.
    protocol::DeviceEndpoint endpoint(MakePerformance(), 60U);
    ProtocolSession session;
    BringReady(session, endpoint);

    auto proposal = session.Snapshot().programs[0];
    proposal.modaline.parameters.contact_position = 0.77f;
    protocol::Frame update;
    protocol::Frame query;
    Expect(session.BeginProgramUpdate(0U, proposal, &update)
               && session.RecoverInterruptedTransfer(&query)
               && session.State()
                      == ProtocolSessionState::AwaitingPerformance,
           "busy fixture must reach a reconciling query");

    protocol::Frame busy;
    protocol::Frame unused;
    Expect(endpoint.MakeBusyResponse(query, &busy)
               && session.Handle(busy, &unused)
                      == ProtocolSessionResult::Busy
               && session.State()
                      == ProtocolSessionState::AwaitingPerformance,
           "a Busy reply to the pending query must ask for a retry");

    // The update lands, the device frees up, and the retried query converges.
    protocol::Frame acknowledgement;
    protocol::Frame retried_query;
    protocol::Frame response;
    Expect(endpoint.HandleRequest(update, &acknowledgement)
               && session.RecoverInterruptedTransfer(&retried_query)
               && retried_query.transaction_id != query.transaction_id
               && endpoint.HandleRequest(retried_query, &response)
               && session.Handle(response, &unused)
                      == ProtocolSessionResult::Ready
               && session.Revision() == endpoint.Revision()
               && session.Snapshot().programs[0]
                      .modaline.parameters.contact_position == 0.77f,
           "the retried query must converge on device state");

    // Any other error to a query is still not an answer to it.
    protocol::Frame second_query;
    protocol::ErrorResponse refusal;
    refusal.failed_type      = protocol::MessageType::QueryRequest;
    refusal.error            = protocol::ErrorCode::InvalidPayload;
    refusal.resource         = protocol::ResourceKind::Performance;
    refusal.current_revision = endpoint.Revision();
    protocol::Frame refused;
    Expect(session.BeginProgramUpdate(0U, MakePerformance().programs[0],
                                      &update)
               && session.RecoverInterruptedTransfer(&second_query)
               && protocol::MakeErrorResponse(
                   second_query.transaction_id, refusal, &refused)
               && session.Handle(refused, &unused)
                      == ProtocolSessionResult::Ignored,
           "only Busy may be reported as retryable");
}

void TestApplyPlanReachesEveryChangedPart()
{
    using variasynth::controller::ApplyStepKind;
    using variasynth::controller::NextApplyStep;
    using variasynth::controller::SameEditorPerformance;

    protocol::DeviceEndpoint endpoint(MakePerformance(), 80U);
    ProtocolSession session;
    BringReady(session, endpoint);

    // Edits on two Parts, neither of them necessarily the one on screen.
    auto draft = session.Snapshot();
    draft.programs[0].modaline.parameters.contact_position = 0.66f;
    draft.programs[2].pressure_depth = 0.25f;
    Expect(NextApplyStep(session.Snapshot(), session.Snapshot(), false).kind
               == ApplyStepKind::None,
           "an unchanged draft must plan nothing");

    std::set<uint8_t> sent_parts;
    for(std::size_t round = 0U; round < 8U; ++round)
    {
        const auto step
            = NextApplyStep(draft, session.Snapshot(), false);
        if(step.kind == ApplyStepKind::None)
            break;
        Expect(step.kind == ApplyStepKind::Program
                   && sent_parts.insert(step.part).second,
               "Program edits must go one changed Part at a time, once each");
        protocol::Frame request;
        protocol::Frame next;
        Expect(session.BeginProgramUpdate(
                   step.part, draft.programs[step.part], &request)
                   && Exchange(session,
                               endpoint,
                               request,
                               next,
                               ProtocolSessionResult::Ready),
               "each planned Program update must be acknowledged");
    }
    Expect(sent_parts == std::set<uint8_t>({0U, 2U})
               && SameEditorPerformance(endpoint.State(), draft)
               && SameEditorPerformance(session.Snapshot(), draft),
           "Apply must deliver every changed Part and no other");

    // A change no Program update can carry needs the whole Performance.
    auto remapped = session.Snapshot();
    remapped.midi_channels[3] = 9U;
    remapped.programs[1].pressure_depth = 0.25f;
    Expect(NextApplyStep(remapped, session.Snapshot(), false).kind
               == ApplyStepKind::Performance,
           "a MIDI channel change must plan a complete Performance");
    auto moved = session.Snapshot();
    moved.stereo_motion.mix = 0.05f;
    Expect(NextApplyStep(moved, session.Snapshot(), false).kind
               == ApplyStepKind::Performance,
           "a stereo motion change must plan a complete Performance");
    auto one_part = session.Snapshot();
    one_part.programs[3].pressure_depth = 0.25f;
    const auto loaded = NextApplyStep(one_part, session.Snapshot(), true);
    const auto edited = NextApplyStep(one_part, session.Snapshot(), false);
    Expect(loaded.kind == ApplyStepKind::Performance
               && edited.kind == ApplyStepKind::Program
               && edited.part == 3U,
           "a loaded Performance is sent whole; an edit is sent as its Part");
}

void TestModalineBodyEditTransaction()
{
    const auto performance = MakePerformance();
    float body = 0.0f;
    Expect(variasynth::controller::ReadModalineBody(
               performance, 0U, &body)
               && body == 0.92f,
           "Body must read the authoritative active Modaline payload");
    Expect(!variasynth::controller::ReadModalineBody(
               performance, 1U, &body)
               && !variasynth::controller::ReadModalineBody(
                   performance, 4U, &body),
           "Body must reject another active Machine and invalid Part");

    variasynth::Program clamped;
    float applied = 0.0f;
    Expect(variasynth::controller::MakeModalineBodyProgramEdit(
               performance, 0U, -100.0f, &clamped, &applied)
               && applied
                      == variasynth::controller::kModalineBodyMinimum
               && clamped.modaline.parameters.aspect == applied
               && performance.programs[0].modaline.parameters.aspect
                      == 0.92f,
           "Body edit must clamp without mutating authoritative input");
    Expect(variasynth::controller::MakeModalineBodyProgramEdit(
               performance, 0U, 100.0f, &clamped, &applied)
               && applied
                      == variasynth::controller::kModalineBodyMaximum,
           "Body edit must clamp the upper physical boundary");
    Expect(!variasynth::controller::MakeModalineBodyProgramEdit(
               performance,
               0U,
               std::numeric_limits<float>::quiet_NaN(),
               &clamped),
           "Body edit must reject a non-finite proposal");

    protocol::DeviceEndpoint endpoint(performance, 90U);
    ProtocolSession session;
    BringReady(session, endpoint);
    variasynth::Program candidate;
    Expect(variasynth::controller::MakeModalineBodyProgramEdit(
               session.Snapshot(), 0U, 1.63f, &candidate),
           "current snapshot must form a complete Body proposal");
    protocol::Frame request;
    Expect(session.BeginProgramUpdate(0U, candidate, &request)
               && session.State() == ProtocolSessionState::AwaitingUpdate
               && session.Snapshot().programs[0]
                      .modaline.parameters.aspect == 0.92f,
           "pending Body proposal must not publish as local authority");
    protocol::Frame response;
    protocol::Frame unused;
    Expect(endpoint.HandleRequest(request, &response)
               && session.Handle(response, &unused)
                      == ProtocolSessionResult::Ready
               && session.Revision() == 91U
               && session.Snapshot().programs[0]
                      .modaline.parameters.aspect == 1.63f
               && protocol::PerformanceFingerprint(session.Snapshot())
                      == protocol::PerformanceFingerprint(endpoint.State()),
           "acknowledged Body edit must publish exact device authority");
}

void TestCompleteProgramEditorModel()
{
    using variasynth::StructureId;
    using variasynth::controller::CommonEditorControls;
    using variasynth::controller::EditorControlFamily;
    using variasynth::controller::FindEditorControlDescriptor;
    using variasynth::controller::MachineEditorControls;
    using variasynth::controller::ReadEditorControl;
    using variasynth::controller::SameEditorProgram;
    using variasynth::controller::SetEditorStructure;
    using variasynth::controller::WriteEditorControl;

    const StructureId structures[] = {
        StructureId::Modaline,
        StructureId::Stringline,
        StructureId::Phasine,
        StructureId::Glassine,
    };
    std::set<uint8_t> observed_ids;
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const auto authority = variasynth::MakeFactoryDefaultProgram(part);
        Expect(authority.structure_id == structures[part],
               "editor fixture must follow the four-Part factory catalog");

        const auto machine = MachineEditorControls(structures[part]);
        const auto common  = CommonEditorControls();
        Expect(machine.data != nullptr && machine.size >= 6U
                   && common.data != nullptr && common.size == 10U,
               "each Machine and common surface must be complete");

        for(std::size_t group = 0U; group < 2U; ++group)
        {
            const auto controls = group == 0U ? machine : common;
            for(std::size_t index = 0U; index < controls.size; ++index)
            {
                const auto id = controls.data[index];
                const auto* descriptor = FindEditorControlDescriptor(id);
                float current = 0.0f;
                Expect(descriptor != nullptr
                           && descriptor->minimum <= descriptor->maximum
                           && descriptor->step > 0.0f
                           && ReadEditorControl(authority, id, &current),
                       "every surfaced control must have a readable legal descriptor");
                observed_ids.insert(static_cast<uint8_t>(id));

                auto unchanged = authority;
                float applied = 0.0f;
                const bool exact_no_op
                    = WriteEditorControl(&unchanged, id, current, &applied)
                      && SameEditorProgram(authority, unchanged);
                if(!exact_no_op)
                    std::cerr << "no-op fixture: "
                              << descriptor->label << " part "
                              << static_cast<int>(part) << " current "
                              << current << " applied " << applied << '\n';
                Expect(exact_no_op,
                       "writing an authoritative grid value must be byte-exact no-op");

                auto low = authority;
                auto high = authority;
                const bool wrote_low = WriteEditorControl(
                    &low, id, descriptor->minimum - 100000.0, &applied);
                const bool low_in_range
                    = wrote_low && applied >= descriptor->minimum;
                const bool wrote_high = WriteEditorControl(
                    &high, id, descriptor->maximum + 100000.0, &applied);
                const bool high_in_range
                    = wrote_high && applied <= descriptor->maximum;
                if(!(low_in_range && high_in_range))
                    std::cerr << "boundary fixture: "
                              << descriptor->label << " part "
                              << static_cast<int>(part) << '\n';
                Expect(low_in_range && high_in_range,
                       "editor writes must clamp both physical boundaries");

                auto invalid = authority;
                Expect(!WriteEditorControl(
                           &invalid,
                           id,
                           std::numeric_limits<double>::quiet_NaN())
                           && SameEditorProgram(authority, invalid),
                       "non-finite editor input must leave Program authority untouched");
            }
        }
    }
    Expect(observed_ids.size() == 39U,
           "the surface must expose all twenty-nine Machine and ten common fields");

    auto restored = variasynth::MakeRainplateFactoryProgram();
    const double juce_like_body = 0.65 + 27.0 * 0.01;
    Expect(WriteEditorControl(
               &restored,
               variasynth::controller::EditorControlId::ModalineAspect,
               juce_like_body)
               && SameEditorProgram(
                   restored, variasynth::MakeRainplateFactoryProgram()),
           "decimal UI restore must recover the exact factory 0.92 float");

    auto switched = restored;
    const auto modaline_before = switched.modaline.parameters;
    const auto stringline_before = switched.stringline.parameters;
    Expect(SetEditorStructure(&switched, StructureId::Stringline)
               && switched.structure_id == StructureId::Stringline
               && switched.modaline.parameters.aspect
                      == modaline_before.aspect
               && switched.stringline.parameters.hardness
                      == stringline_before.hardness,
           "Machine selection must change only the tag and retain resident payloads");
    Expect(!SetEditorStructure(&switched, StructureId::Invalid),
           "editor must reject an invalid Machine tag");

    const auto* modaline_body = FindEditorControlDescriptor(
        variasynth::controller::EditorControlId::ModalineAspect);
    const auto* glassine_pressure = FindEditorControlDescriptor(
        variasynth::controller::EditorControlId::GlassinePressure);
    const auto* level = FindEditorControlDescriptor(
        variasynth::controller::EditorControlId::Level);
    Expect(modaline_body != nullptr
               && modaline_body->family == EditorControlFamily::Resonance
               && glassine_pressure != nullptr
               && glassine_pressure->family == EditorControlFamily::Excitation
               && level != nullptr
               && level->family == EditorControlFamily::Output,
           "parameter families must preserve the adopted editorial card grouping");
}

} // namespace

int main()
{
    TestDiscoveryAndUpdates();
    TestPersistentPerformanceCapability();
    TestConflictReconciliation();
    TestDisconnectAndStaleResponse();
    TestFingerprintMismatchAndCapabilitiesFault();
    TestInterruptedUpdateReconciliation();
    TestBusyReplyToReconcilingQueryIsRetryable();
    TestApplyPlanReachesEveryChangedPart();
    TestModalineBodyEditTransaction();
    TestCompleteProgramEditorModel();
    std::cout << "protocol_session_tests: pass\n";
    return 0;
}
