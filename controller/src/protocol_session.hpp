#pragma once

#include <cstdint>

#include "protocol/state_protocol.hpp"

namespace variasynth
{
namespace controller
{

enum class ProtocolSessionState : uint8_t
{
    Disconnected,
    AwaitingCapabilities,
    AwaitingPerformance,
    Ready,
    AwaitingUpdate,
    Fault,
};

enum class ProtocolSessionResult : uint8_t
{
    Ignored,
    Accepted,
    Outgoing,
    Ready,
    Fault,
    /**
     * The device declined a discovery or query because a publication still
     * occupies it. Nothing changed; ask again shortly with
     * RecoverInterruptedTransfer.
     */
    Busy,
};

/**
 * Fixed-storage device-authoritative reconciliation model. Transport and UI
 * code move complete Frames across this boundary; neither owns protocol
 * revision semantics.
 */
class ProtocolSession
{
  public:
    bool Connect(protocol::Frame* discovery);
    void Disconnect();

    ProtocolSessionResult Handle(const protocol::Frame& incoming,
                                 protocol::Frame*       outgoing);

    bool BeginProgramUpdate(uint8_t                part,
                            const Program&         program,
                            protocol::Frame*       request);
    bool BeginPerformanceUpdate(
        const protocol::PerformanceState& performance,
        protocol::Frame*                  request);

    /**
     * Called by a transport timeout or interrupted-send detector. An
     * interrupted update is never retried blindly; the session asks for the
     * complete authoritative Performance under a fresh transaction.
     */
    bool RecoverInterruptedTransfer(protocol::Frame* request);

    ProtocolSessionState State() const { return state_; }
    bool HasSnapshot() const { return has_snapshot_; }
    bool SnapshotIsCurrent() const
    {
        return has_snapshot_ && state_ == ProtocolSessionState::Ready;
    }
    uint64_t Revision() const { return revision_; }
    bool SupportsPersistentPerformance() const
    {
        return (capability_flags_
                & protocol::kCapabilityPersistentPerformance)
               != 0U;
    }
    const protocol::PerformanceState& Snapshot() const
    {
        return authoritative_;
    }

  private:
    enum class PendingKind : uint8_t
    {
        None,
        Discovery,
        PerformanceQuery,
        ProgramUpdate,
        PerformanceUpdate,
    };

    uint32_t AllocateTransaction();
    bool BeginPerformanceQuery(protocol::Frame* request);
    ProtocolSessionResult Reconcile(protocol::Frame* request);
    bool Compatible(const protocol::Capabilities& capabilities) const;
    void EnterFault();

    ProtocolSessionState state_ = ProtocolSessionState::Disconnected;
    PendingKind pending_kind_   = PendingKind::None;
    uint32_t pending_transaction_ = 0U;
    uint32_t next_transaction_    = 1U;
    uint8_t  pending_part_         = 0U;
    uint64_t revision_             = 0U;
    uint32_t capability_flags_     = 0U;
    bool     has_snapshot_         = false;
    protocol::PerformanceState authoritative_;
    protocol::PerformanceState proposed_;
};

} // namespace controller
} // namespace variasynth
