#pragma once

#include <cstdint>
#include <type_traits>

#include "engine/engine.hpp"
#include "platform/request_response_mailbox.hpp"
#include "protocol/device_endpoint.hpp"

namespace variasynth
{
namespace protocol
{

enum class AdapterReceiveResult : uint8_t
{
    InvalidArgument,
    ImmediateResponse,
    PublicationStaged,
};

struct PublicationResult
{
    bool published = false;
};

static_assert(std::is_trivially_copyable<PublicationResult>::value,
              "publication result must cross a lock-free handoff");

/**
 * Fixed-storage bridge between decoded requests and the Engine writer.
 *
 * The main loop owns ReceiveFrame, CancelStaged, and PollResponse. The Engine
 * writer owns ConsumerApply or ConsumerReject. On analog hardware those are
 * opposite sides of the existing MIDI SPSC queue; in USB mode they execute in
 * order on the same main-loop owner.
 */
class FirmwareStateAdapter
{
  public:
    bool Init(const PerformanceState& initial_state,
              uint64_t                initial_revision = 1U,
              uint32_t capability_flags
              = kDefaultDeviceCapabilities);

    bool IsInitialized() const { return endpoint_.IsInitialized(); }
    bool Busy() const { return mailbox_.Busy(); }
    uint64_t Revision() const { return endpoint_.Revision(); }
    const PerformanceState& State() const { return endpoint_.State(); }

    AdapterReceiveResult ReceiveFrame(const Frame& request,
                                      Frame*       immediate_response);

    /** Cancel a staged request whose ordering token could not be enqueued. */
    bool CancelStaged(const Frame& request, Frame* response);

    /** Called exactly where the Engine has single-writer ownership. */
    bool ConsumerApply(Engine& engine);

    /** Resolve a discarded ordering token without mutating the Engine. */
    bool ConsumerReject();

    /** Main-loop acknowledgement/error after consumer completion. */
    bool PollResponse(Frame* response);

  private:
    DeviceEndpoint endpoint_;
    platform::RequestResponseMailbox<PreparedUpdate, PublicationResult>
        mailbox_;
};

} // namespace protocol
} // namespace variasynth
