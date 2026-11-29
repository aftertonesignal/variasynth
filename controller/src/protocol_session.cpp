#include "protocol_session.hpp"

#include <limits>

namespace variasynth
{
namespace controller
{

uint32_t ProtocolSession::AllocateTransaction()
{
    if(next_transaction_ == 0U)
        return 0U;
    const uint32_t transaction = next_transaction_;
    if(next_transaction_ == std::numeric_limits<uint32_t>::max())
        next_transaction_ = 0U;
    else
        ++next_transaction_;
    return transaction;
}

void ProtocolSession::EnterFault()
{
    state_               = ProtocolSessionState::Fault;
    pending_kind_        = PendingKind::None;
    pending_transaction_ = 0U;
    pending_part_        = 0U;
    capability_flags_    = 0U;
}

bool ProtocolSession::Connect(protocol::Frame* discovery)
{
    if(discovery == nullptr)
        return false;
    const uint32_t transaction = AllocateTransaction();
    if(transaction == 0U
       || !protocol::MakeDiscoverRequest(transaction, discovery))
    {
        EnterFault();
        return false;
    }
    state_               = ProtocolSessionState::AwaitingCapabilities;
    pending_kind_        = PendingKind::Discovery;
    pending_transaction_ = transaction;
    pending_part_        = 0U;
    capability_flags_    = 0U;
    return true;
}

void ProtocolSession::Disconnect()
{
    state_               = ProtocolSessionState::Disconnected;
    pending_kind_        = PendingKind::None;
    pending_transaction_ = 0U;
    pending_part_        = 0U;
    capability_flags_    = 0U;
}

bool ProtocolSession::Compatible(
    const protocol::Capabilities& capabilities) const
{
    return capabilities.part_count == 4U
           && capabilities.voice_count == 8U
           && capabilities.structure_mask == 0x0fU
           && (capabilities.flags
               & protocol::kRequiredControllerCapabilities)
                  == protocol::kRequiredControllerCapabilities
           && capabilities.maximum_frame_bytes
                  >= protocol::kMaximumFrameBytes
           && capabilities.program_schema_version
                  == protocol::kProgramSchemaVersion
           && capabilities.performance_schema_version
                  == protocol::kPerformanceSchemaVersion;
}

bool ProtocolSession::BeginPerformanceQuery(protocol::Frame* request)
{
    if(request == nullptr)
        return false;
    const uint32_t transaction = AllocateTransaction();
    if(transaction == 0U
       || !protocol::MakeQueryRequest(transaction,
                                      protocol::ResourceKind::Performance,
                                      0U,
                                      request))
        return false;
    state_               = ProtocolSessionState::AwaitingPerformance;
    pending_kind_        = PendingKind::PerformanceQuery;
    pending_transaction_ = transaction;
    pending_part_        = 0U;
    return true;
}

ProtocolSessionResult ProtocolSession::Reconcile(protocol::Frame* request)
{
    if(!BeginPerformanceQuery(request))
    {
        EnterFault();
        return ProtocolSessionResult::Fault;
    }
    return ProtocolSessionResult::Outgoing;
}

ProtocolSessionResult ProtocolSession::Handle(
    const protocol::Frame& incoming,
    protocol::Frame*       outgoing)
{
    if(state_ == ProtocolSessionState::Disconnected
       || state_ == ProtocolSessionState::Fault
       || pending_transaction_ == 0U
       || incoming.transaction_id != pending_transaction_)
        return ProtocolSessionResult::Ignored;

    if((state_ == ProtocolSessionState::AwaitingCapabilities
        || state_ == ProtocolSessionState::AwaitingPerformance)
       && incoming.type == protocol::MessageType::ErrorResponse)
    {
        // The device answers every request with Busy while a publication
        // occupies it, which is exactly when a reconciling query arrives.
        // Ignoring that reply would leave this session waiting for an answer
        // that has already come.
        protocol::ErrorResponse error;
        return protocol::ParseErrorResponse(incoming, &error)
                       && error.error == protocol::ErrorCode::Busy
                   ? ProtocolSessionResult::Busy
                   : ProtocolSessionResult::Ignored;
    }

    if(state_ == ProtocolSessionState::AwaitingCapabilities)
    {
        if(incoming.type != protocol::MessageType::CapabilitiesResponse)
            return ProtocolSessionResult::Ignored;
        protocol::Capabilities capabilities;
        if(pending_kind_ != PendingKind::Discovery
           || !protocol::ParseCapabilitiesResponse(incoming, &capabilities)
           || !Compatible(capabilities)
           || !BeginPerformanceQuery(outgoing))
        {
            EnterFault();
            return ProtocolSessionResult::Fault;
        }
        capability_flags_ = capabilities.flags;
        return ProtocolSessionResult::Outgoing;
    }

    if(state_ == ProtocolSessionState::AwaitingPerformance)
    {
        if(incoming.type != protocol::MessageType::PerformanceStateResponse)
            return ProtocolSessionResult::Ignored;
        protocol::PerformanceTransfer transfer;
        if(pending_kind_ != PendingKind::PerformanceQuery
           || !protocol::ParsePerformanceStateResponse(incoming, &transfer))
        {
            EnterFault();
            return ProtocolSessionResult::Fault;
        }
        authoritative_       = transfer.performance;
        revision_            = transfer.revision;
        has_snapshot_        = true;
        state_               = ProtocolSessionState::Ready;
        pending_kind_        = PendingKind::None;
        pending_transaction_ = 0U;
        return ProtocolSessionResult::Ready;
    }

    if(state_ != ProtocolSessionState::AwaitingUpdate)
        return ProtocolSessionResult::Ignored;

    if(incoming.type == protocol::MessageType::ErrorResponse)
    {
        protocol::ErrorResponse error;
        if(!protocol::ParseErrorResponse(incoming, &error))
        {
            EnterFault();
            return ProtocolSessionResult::Fault;
        }
        return Reconcile(outgoing);
    }
    if(incoming.type != protocol::MessageType::Acknowledgement)
        return ProtocolSessionResult::Ignored;

    protocol::Acknowledgement acknowledgement;
    if(!protocol::ParseAcknowledgement(incoming, &acknowledgement))
    {
        EnterFault();
        return ProtocolSessionResult::Fault;
    }

    const bool program_update = pending_kind_ == PendingKind::ProgramUpdate;
    const bool performance_update
        = pending_kind_ == PendingKind::PerformanceUpdate;
    const protocol::MessageType expected_type
        = program_update
              ? protocol::MessageType::ProgramUpdateRequest
              : protocol::MessageType::PerformanceUpdateRequest;
    const protocol::ResourceKind expected_resource
        = program_update ? protocol::ResourceKind::Program
                         : protocol::ResourceKind::Performance;
    const uint8_t expected_part = program_update ? pending_part_ : 0U;
    const uint32_t expected_fingerprint
        = protocol::PerformanceFingerprint(proposed_);
    const bool revision_incremented
        = revision_ != std::numeric_limits<uint64_t>::max()
          && acknowledgement.revision == revision_ + 1U;

    if((!program_update && !performance_update)
       || acknowledgement.acknowledged_type != expected_type
       || acknowledgement.resource != expected_resource
       || acknowledgement.part != expected_part
       || !revision_incremented
       || acknowledgement.performance_fingerprint
              != expected_fingerprint)
        return Reconcile(outgoing);

    authoritative_       = proposed_;
    revision_            = acknowledgement.revision;
    has_snapshot_        = true;
    state_               = ProtocolSessionState::Ready;
    pending_kind_        = PendingKind::None;
    pending_transaction_ = 0U;
    pending_part_        = 0U;
    return ProtocolSessionResult::Ready;
}

bool ProtocolSession::BeginProgramUpdate(uint8_t part,
                                         const Program& program,
                                         protocol::Frame* request)
{
    if(state_ != ProtocolSessionState::Ready || !has_snapshot_
       || part >= 4U || request == nullptr
       || !protocol::IsValidProtocolProgram(program))
        return false;
    protocol::PerformanceState candidate = authoritative_;
    candidate.programs[part] = program;
    if(!protocol::IsValidPerformanceState(candidate))
        return false;

    const uint32_t transaction = AllocateTransaction();
    if(transaction == 0U
       || !protocol::MakeProgramUpdateRequest(
           transaction, part, revision_, program, request))
    {
        EnterFault();
        return false;
    }
    proposed_            = candidate;
    state_               = ProtocolSessionState::AwaitingUpdate;
    pending_kind_        = PendingKind::ProgramUpdate;
    pending_transaction_ = transaction;
    pending_part_        = part;
    return true;
}

bool ProtocolSession::BeginPerformanceUpdate(
    const protocol::PerformanceState& performance,
    protocol::Frame*                  request)
{
    if(state_ != ProtocolSessionState::Ready || !has_snapshot_
       || request == nullptr
       || !protocol::IsValidPerformanceState(performance))
        return false;
    const uint32_t transaction = AllocateTransaction();
    if(transaction == 0U
       || !protocol::MakePerformanceUpdateRequest(
           transaction, revision_, performance, request))
    {
        EnterFault();
        return false;
    }
    proposed_            = performance;
    state_               = ProtocolSessionState::AwaitingUpdate;
    pending_kind_        = PendingKind::PerformanceUpdate;
    pending_transaction_ = transaction;
    pending_part_        = 0U;
    return true;
}

bool ProtocolSession::RecoverInterruptedTransfer(protocol::Frame* request)
{
    if(state_ == ProtocolSessionState::AwaitingCapabilities)
        return Connect(request);
    if(state_ == ProtocolSessionState::AwaitingPerformance
       || state_ == ProtocolSessionState::AwaitingUpdate)
    {
        if(!BeginPerformanceQuery(request))
        {
            EnterFault();
            return false;
        }
        return true;
    }
    return false;
}

} // namespace controller
} // namespace variasynth
