#pragma once

#include <cstdint>
#include <type_traits>

#include "protocol/state_protocol.hpp"

namespace variasynth
{
namespace protocol
{

enum class RequestDisposition : uint8_t
{
    InvalidArgument,
    ImmediateResponse,
    PublicationRequired,
};

/** Complete, validated update awaiting the Engine's single-writer boundary. */
struct PreparedUpdate
{
    MessageType      request_type     = MessageType::DiscoverRequest;
    ResourceKind     resource         = ResourceKind::Performance;
    uint8_t          part             = 0U;
    uint32_t         transaction_id   = 0U;
    uint64_t         expected_revision = 0U;
    PerformanceState performance;
};

static_assert(std::is_trivially_copyable<PreparedUpdate>::value,
              "prepared updates must cross a fixed lock-free handoff");
static_assert(sizeof(PreparedUpdate) <= 768U,
              "prepared update exceeds its fixed staging ceiling");

/**
 * Fixed-storage, transport-independent authority for version-one state.
 *
 * This class deliberately stops before live Engine publication. A platform
 * adapter may use it to validate and stage a complete candidate, but the
 * analog callback remains the sole live Engine writer.
 */
class DeviceEndpoint
{
  public:
    DeviceEndpoint() = default;
    DeviceEndpoint(const PerformanceState& initial_state,
                   uint64_t                initial_revision,
                   uint32_t capability_flags
                   = kDefaultDeviceCapabilities);

    bool Init(const PerformanceState& initial_state,
              uint64_t                initial_revision,
              uint32_t capability_flags
              = kDefaultDeviceCapabilities);

    bool IsInitialized() const { return initialized_; }
    uint64_t Revision() const { return revision_; }
    const PerformanceState& State() const { return state_; }

    /**
     * Validates one request without mutating authority. Queries and typed
     * failures produce an immediate response; valid updates produce one
     * complete candidate for the Engine publication boundary.
     */
    RequestDisposition PrepareRequest(const Frame& request,
                                      PreparedUpdate* prepared,
                                      Frame*          immediate_response) const;

    /**
     * Commits authority only after the Engine reports a successful complete
     * publication, then returns the new revision and fingerprint.
     */
    bool CommitPreparedUpdate(const PreparedUpdate& prepared,
                              bool publication_succeeded,
                              Frame* response);

    bool MakeBusyResponse(const Frame& request, Frame* response) const;

    /**
     * Handles one already frame-validated request and produces exactly one
     * response. Invalid payloads and conflicts produce typed errors without
     * mutating the authoritative state.
     */
    bool HandleRequest(const Frame& request, Frame* response);

  private:
    bool MakeError(const Frame& request,
                   ErrorCode   error,
                   ResourceKind resource,
                   uint8_t      part,
                   uint32_t     detail,
                   Frame*       response) const;
    bool MakeAccepted(MessageType  request_type,
                      ResourceKind resource,
                      uint8_t      part,
                      uint32_t     transaction_id,
                      Frame*       response) const;
    static void DescribeRequest(const Frame& request,
                                ResourceKind* resource,
                                uint8_t*      part);

    PerformanceState state_;
    uint32_t         capability_flags_ = kDefaultDeviceCapabilities;
    uint64_t         revision_         = 0U;
    bool             initialized_      = false;
};

} // namespace protocol
} // namespace variasynth
