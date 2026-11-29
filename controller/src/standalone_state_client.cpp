#include "standalone_state_client.hpp"

#include "coremidi_duplex.hpp"
#include "program_editor_model.hpp"
#include "protocol_session.hpp"
#include "read_only_transport_probe.hpp"

#include <cstring>

namespace variasynth
{
namespace controller
{
namespace
{

constexpr const char* kProductEndpointName = "Variasynth Analog";
constexpr uint8_t kProductPartCount = 4U;

} // namespace

struct StandaloneStateClient::Impl
{
    enum class Phase : uint8_t
    {
        Stopped,
        Connecting,
        AwaitingMaximumProbe,
        UpdatingProgram,
        UpdatingPerformance,
        Reconciling,
        Ready,
    };

    CoreMidiDuplex midi;
    ProtocolSession session;
    Phase phase = Phase::Stopped;
    std::chrono::steady_clock::time_point deadline{};
    // Set when the device declined the pending query as Busy. The query is
    // repeated after a pause, inside the deadline the first attempt set.
    bool busy_retry_pending = false;
    std::chrono::steady_clock::time_point busy_retry_at{};
};

StandaloneStateClient::StandaloneStateClient()
    : impl_(new Impl())
{
}

StandaloneStateClient::~StandaloneStateClient()
{
    Stop();
}

void StandaloneStateClient::Start()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    Stop();
    status_.store(Status::Searching, std::memory_order_release);
    startTimer(1);
}

void StandaloneStateClient::Reconnect()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    Stop();
    status_.store(Status::Searching, std::memory_order_release);
    startTimer(1);
}

void StandaloneStateClient::Stop()
{
    stopTimer();
    impl_->midi.Close();
    impl_->session.Disconnect();
    impl_->phase = Impl::Phase::Stopped;
    impl_->busy_retry_pending = false;
    revision_.store(0U, std::memory_order_release);
    fingerprint_.store(0U, std::memory_order_release);
    rejected_.store(0U, std::memory_order_release);
    status_.store(Status::Stopped, std::memory_order_release);
}

void StandaloneStateClient::timerCallback()
{
    if(impl_->phase == Impl::Phase::Stopped)
    {
        TryOpen();
        return;
    }

    DrainFrames();
    if(impl_->phase == Impl::Phase::Ready)
    {
        if(!impl_->midi.EndpointsStillMatch(
               kProductEndpointName, 1U, true))
        {
            impl_->midi.Close();
            impl_->session.Disconnect();
            impl_->phase = Impl::Phase::Stopped;
            revision_.store(0U, std::memory_order_release);
            fingerprint_.store(0U, std::memory_order_release);
            rejected_.store(0U, std::memory_order_release);
            status_.store(Status::NoDevice, std::memory_order_release);
            startTimer(kSearchIntervalMilliseconds);
        }
        return;
    }
    if(impl_->phase == Impl::Phase::Stopped)
        return;
    const auto now = std::chrono::steady_clock::now();
    if(now >= impl_->deadline)
    {
        if(impl_->phase == Impl::Phase::UpdatingProgram
           || impl_->phase == Impl::Phase::UpdatingPerformance)
            BeginReconciliation();
        else
            Fail(Status::TimedOut);
        return;
    }
    if(impl_->busy_retry_pending && now >= impl_->busy_retry_at)
    {
        // Repeat the declined discovery or query under a fresh transaction.
        // The deadline is deliberately not extended, so a device that stays
        // busy still ends in the ordinary timeout.
        impl_->busy_retry_pending = false;
        protocol::Frame request;
        if(!impl_->session.RecoverInterruptedTransfer(&request)
           || !impl_->midi.Send(request))
            Fail(Status::TransportError);
    }
}

void StandaloneStateClient::TryOpen()
{
    CoreMidiEndpointInfo endpoint;
    const auto result
        = impl_->midi.Open(kProductEndpointName, 1U, true, &endpoint);
    if(result != CoreMidiOpenResult::Ready)
    {
        if(result == CoreMidiOpenResult::NoMatchingEndpoint)
            status_.store(Status::NoDevice, std::memory_order_release);
        else if(result == CoreMidiOpenResult::AmbiguousEndpoint)
            status_.store(Status::AmbiguousDevice,
                          std::memory_order_release);
        else
            status_.store(Status::TransportError,
                          std::memory_order_release);
        impl_->phase = Impl::Phase::Stopped;
        startTimer(kSearchIntervalMilliseconds);
        return;
    }

    juce::ignoreUnused(endpoint);
    protocol::Frame discovery;
    if(!impl_->session.Connect(&discovery)
       || !impl_->midi.Send(discovery))
    {
        Fail(Status::TransportError);
        return;
    }
    impl_->phase = Impl::Phase::Connecting;
    status_.store(Status::Connecting, std::memory_order_release);
    SetDeadline();
    startTimer(kServiceIntervalMilliseconds);
}

void StandaloneStateClient::DrainFrames()
{
    protocol::Frame frame;
    while(impl_->midi.PopFrame(&frame))
    {
        if(impl_->phase == Impl::Phase::AwaitingMaximumProbe
           && frame.transaction_id
                  == kReadOnlyTransportProbeTransaction)
        {
            if(IsExpectedReadOnlyInboundProbeResponse(
                   frame,
                   kReadOnlyTransportProbeTransaction,
                   impl_->session.Revision())
               && impl_->midi.RejectedTransfers() == 0U)
                PublishReady();
            else
                Fail(Status::ProtocolError);
            return;
        }
        HandleProtocolFrame(frame);
        if(impl_->phase == Impl::Phase::Stopped
           || impl_->phase == Impl::Phase::Ready)
            return;
    }

    rejected_.store(impl_->midi.RejectedTransfers(),
                    std::memory_order_release);
    if(impl_->midi.RejectedTransfers() != 0U)
        Fail(Status::ProtocolError);
}

void StandaloneStateClient::HandleProtocolFrame(
    const protocol::Frame& frame)
{
    const Impl::Phase incoming_phase = impl_->phase;
    protocol::Frame outgoing;
    const auto result = impl_->session.Handle(frame, &outgoing);
    if(result == ProtocolSessionResult::Outgoing)
    {
        if(!impl_->midi.Send(outgoing))
            Fail(Status::TransportError);
        else
        {
            if(incoming_phase != Impl::Phase::Connecting
               && impl_->session.State()
                      == ProtocolSessionState::AwaitingPerformance)
            {
                impl_->phase = Impl::Phase::Reconciling;
                status_.store(Status::Reconciling,
                              std::memory_order_release);
            }
            SetDeadline();
        }
        return;
    }
    if(result == ProtocolSessionResult::Fault)
    {
        Fail(Status::ProtocolError);
        return;
    }
    if(result == ProtocolSessionResult::Busy)
    {
        impl_->busy_retry_pending = true;
        impl_->busy_retry_at
            = std::chrono::steady_clock::now()
              + std::chrono::milliseconds(kBusyRetryMilliseconds);
        return;
    }
    if(result == ProtocolSessionResult::Ready)
    {
        if(incoming_phase == Impl::Phase::Connecting)
            BeginMaximumProbe();
        else if(incoming_phase == Impl::Phase::UpdatingProgram
                || incoming_phase == Impl::Phase::UpdatingPerformance
                || incoming_phase == Impl::Phase::Reconciling)
            PublishReady();
        else
            Fail(Status::ProtocolError);
    }
}

void StandaloneStateClient::BeginMaximumProbe()
{
    protocol::Frame probe;
    std::size_t encoded_size = 0U;
    if(!impl_->session.SnapshotIsCurrent()
       || !MakeReadOnlyInboundPayloadProbe(
           kReadOnlyTransportProbeTransaction,
           protocol::kMaximumPayloadBytes,
           &probe,
           &encoded_size)
       || encoded_size != protocol::kMaximumSysExBytes
       || !impl_->midi.Send(probe))
    {
        Fail(Status::TransportError);
        return;
    }
    impl_->phase = Impl::Phase::AwaitingMaximumProbe;
    status_.store(Status::VerifyingMaximumFrame,
                  std::memory_order_release);
    SetDeadline();
}

void StandaloneStateClient::BeginReconciliation()
{
    impl_->busy_retry_pending = false;
    protocol::Frame query;
    if(!impl_->session.RecoverInterruptedTransfer(&query)
       || !impl_->midi.Send(query))
    {
        Fail(Status::TransportError);
        return;
    }
    impl_->phase = Impl::Phase::Reconciling;
    status_.store(Status::Reconciling, std::memory_order_release);
    SetDeadline();
}

void StandaloneStateClient::PublishReady()
{
    impl_->phase = Impl::Phase::Ready;
    impl_->busy_retry_pending = false;
    revision_.store(impl_->session.Revision(), std::memory_order_release);
    fingerprint_.store(
        protocol::PerformanceFingerprint(impl_->session.Snapshot()),
        std::memory_order_release);
    rejected_.store(impl_->midi.RejectedTransfers(),
                    std::memory_order_release);
    status_.store(Status::Ready, std::memory_order_release);
    startTimer(kReadyPollMilliseconds);
}

void StandaloneStateClient::Fail(Status status)
{
    stopTimer();
    impl_->midi.Close();
    impl_->session.Disconnect();
    impl_->phase = Impl::Phase::Stopped;
    impl_->busy_retry_pending = false;
    revision_.store(0U, std::memory_order_release);
    fingerprint_.store(0U, std::memory_order_release);
    rejected_.store(0U, std::memory_order_release);
    status_.store(status, std::memory_order_release);
}

void StandaloneStateClient::SetDeadline()
{
    impl_->deadline
        = std::chrono::steady_clock::now()
          + std::chrono::milliseconds(kProtocolTimeoutMilliseconds);
}

bool StandaloneStateClient::ReadProgram(uint8_t part,
                                        Program* output) const
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if(output == nullptr || part >= kProductPartCount
       || impl_->phase != Impl::Phase::Ready
       || !impl_->session.SnapshotIsCurrent())
        return false;
    *output = impl_->session.Snapshot().programs[part];
    return true;
}

bool StandaloneStateClient::RequestProgram(uint8_t part,
                                           const Program& proposal)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if(part >= kProductPartCount
       || impl_->phase != Impl::Phase::Ready
       || !impl_->session.SnapshotIsCurrent()
       || !protocol::IsValidProtocolProgram(proposal)
       || SameEditorProgram(
           impl_->session.Snapshot().programs[part], proposal))
        return false;

    protocol::Frame request;
    if(!impl_->session.BeginProgramUpdate(part, proposal, &request)
       || !impl_->midi.Send(request))
    {
        Fail(Status::TransportError);
        return false;
    }
    impl_->phase = Impl::Phase::UpdatingProgram;
    status_.store(Status::UpdatingProgram,
                  std::memory_order_release);
    SetDeadline();
    startTimer(kServiceIntervalMilliseconds);
    return true;
}

bool StandaloneStateClient::ReadPerformance(
    PerformanceState* output) const
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if(output == nullptr || impl_->phase != Impl::Phase::Ready
       || !impl_->session.SnapshotIsCurrent())
        return false;
    *output = impl_->session.Snapshot();
    return true;
}

bool StandaloneStateClient::RequestPerformance(
    const PerformanceState& proposal)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if(impl_->phase != Impl::Phase::Ready
       || !impl_->session.SnapshotIsCurrent()
       || !protocol::IsValidPerformanceState(proposal)
       // Exact comparison, as for a Program: two different Performances can
       // share a 32-bit fingerprint, and that must not read as "no change".
       || SameEditorPerformance(impl_->session.Snapshot(), proposal))
        return false;

    protocol::Frame request;
    if(!impl_->session.BeginPerformanceUpdate(proposal, &request)
       || !impl_->midi.Send(request))
    {
        Fail(Status::TransportError);
        return false;
    }
    impl_->phase = Impl::Phase::UpdatingPerformance;
    status_.store(Status::UpdatingPerformance,
                  std::memory_order_release);
    SetDeadline();
    startTimer(kServiceIntervalMilliseconds);
    return true;
}

bool StandaloneStateClient::PacketizationSelfTest()
{
    protocol::Frame probe;
    std::size_t encoded_size = 0U;
    protocol::SysExMessage message;
    alignas(MIDIPacketList)
        uint8_t storage[kCoreMidiPacketStorageBytes] = {};
    MIDIPacketList* packet_list = nullptr;
    if(!MakeReadOnlyInboundPayloadProbe(
           kReadOnlyTransportProbeTransaction,
           protocol::kMaximumPayloadBytes,
           &probe,
           &encoded_size)
       || encoded_size != protocol::kMaximumSysExBytes
       || !protocol::EncodeSysEx(probe, &message)
       || message.size != encoded_size
       || !BuildCoreMidiPacketList(message.bytes.data(),
                                   message.size,
                                   storage,
                                   sizeof(storage),
                                   &packet_list)
       || packet_list == nullptr || packet_list->numPackets != 4U)
        return false;

    const MIDIPacket* packet = &packet_list->packet[0];
    std::size_t reconstructed = 0U;
    for(UInt32 index = 0U; index < packet_list->numPackets; ++index)
    {
        const UInt16 expected = index < 3U
                                    ? 255U
                                    : static_cast<UInt16>(
                                        protocol::kMaximumSysExBytes
                                        - 765U);
        if(packet->length != expected
           || std::memcmp(message.bytes.data() + reconstructed,
                          packet->data,
                          packet->length)
                  != 0)
            return false;
        reconstructed += packet->length;
        packet = MIDIPacketNext(packet);
    }
    return reconstructed == message.size;
}

} // namespace controller
} // namespace variasynth
