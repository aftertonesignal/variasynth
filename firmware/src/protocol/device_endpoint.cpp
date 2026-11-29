#include "protocol/device_endpoint.hpp"

#include <limits>

namespace variasynth
{
namespace protocol
{

DeviceEndpoint::DeviceEndpoint(const PerformanceState& initial_state,
                               uint64_t initial_revision,
                               uint32_t capability_flags)
{
    Init(initial_state, initial_revision, capability_flags);
}

bool DeviceEndpoint::Init(const PerformanceState& initial_state,
                          uint64_t initial_revision,
                          uint32_t capability_flags)
{
    if(!IsValidPerformanceState(initial_state)
       || (capability_flags & kRequiredControllerCapabilities)
              != kRequiredControllerCapabilities
       || (capability_flags & ~kKnownDeviceCapabilities) != 0U)
    {
        state_            = {};
        capability_flags_ = kDefaultDeviceCapabilities;
        revision_         = 0U;
        initialized_      = false;
        return false;
    }
    state_            = initial_state;
    capability_flags_ = capability_flags;
    revision_         = initial_revision;
    initialized_      = true;
    return true;
}

bool DeviceEndpoint::MakeError(const Frame& request,
                               ErrorCode error,
                               ResourceKind resource,
                               uint8_t part,
                               uint32_t detail,
                               Frame* response) const
{
    ErrorResponse payload;
    payload.failed_type      = request.type;
    payload.error            = error;
    payload.resource         = resource;
    payload.part             = part;
    payload.current_revision = revision_;
    payload.detail           = detail;
    return MakeErrorResponse(request.transaction_id, payload, response);
}

bool DeviceEndpoint::MakeAccepted(MessageType request_type,
                                  ResourceKind resource,
                                  uint8_t part,
                                  uint32_t transaction_id,
                                  Frame* response) const
{
    Acknowledgement payload;
    payload.acknowledged_type      = request_type;
    payload.resource               = resource;
    payload.part                   = part;
    payload.revision               = revision_;
    payload.performance_fingerprint = PerformanceFingerprint(state_);
    return MakeAcknowledgement(transaction_id, payload, response);
}

void DeviceEndpoint::DescribeRequest(const Frame& request,
                                     ResourceKind* resource,
                                     uint8_t* part)
{
    if(resource == nullptr || part == nullptr)
        return;
    *resource = ResourceKind::Performance;
    *part     = 0U;
    if(request.type == MessageType::ProgramUpdateRequest)
    {
        *resource = ResourceKind::Program;
        if(request.payload_size != 0U && request.payload[0] < 4U)
            *part = request.payload[0];
    }
}

bool DeviceEndpoint::MakeBusyResponse(const Frame& request,
                                      Frame* response) const
{
    // An error is never answered; see PrepareRequest.
    if(!initialized_ || response == nullptr
       || request.transaction_id == 0U
       || !IsKnownMessageType(request.type)
       || request.type == MessageType::ErrorResponse)
        return false;
    ResourceKind resource;
    uint8_t part = 0U;
    DescribeRequest(request, &resource, &part);
    return MakeError(
        request, ErrorCode::Busy, resource, part, 0U, response);
}

RequestDisposition DeviceEndpoint::PrepareRequest(
    const Frame& request,
    PreparedUpdate* prepared,
    Frame* immediate_response) const
{
    if(!initialized_ || prepared == nullptr || immediate_response == nullptr
       || request.transaction_id == 0U
       || !IsKnownMessageType(request.type))
        return RequestDisposition::InvalidArgument;

    switch(request.type)
    {
        case MessageType::DiscoverRequest:
        {
            if(request.schema_version != 0U)
            {
                MakeError(request,
                          ErrorCode::UnsupportedSchema,
                          ResourceKind::Performance,
                          0U,
                          request.schema_version,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            if(request.payload_size != 0U)
            {
                MakeError(request,
                          ErrorCode::InvalidPayload,
                          ResourceKind::Performance,
                          0U,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            Capabilities capabilities;
            capabilities.flags = capability_flags_;
            capabilities.performance_revision = revision_;
            if(!MakeCapabilitiesResponse(request.transaction_id,
                                         capabilities,
                                         immediate_response))
                return RequestDisposition::InvalidArgument;
            return RequestDisposition::ImmediateResponse;
        }

        case MessageType::QueryRequest:
        {
            if(request.schema_version != 0U)
            {
                MakeError(request,
                          ErrorCode::UnsupportedSchema,
                          ResourceKind::Performance,
                          0U,
                          request.schema_version,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            Query query;
            if(!ParseQueryRequest(request, &query))
            {
                MakeError(request,
                          ErrorCode::InvalidPayload,
                          ResourceKind::Performance,
                          0U,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            if(query.resource == ResourceKind::Program)
            {
                if(!MakeProgramStateResponse(request.transaction_id,
                                             query.part,
                                             revision_,
                                             state_.programs[query.part],
                                             immediate_response))
                    return RequestDisposition::InvalidArgument;
                return RequestDisposition::ImmediateResponse;
            }
            if(!MakePerformanceStateResponse(request.transaction_id,
                                             revision_,
                                             state_,
                                             immediate_response))
                return RequestDisposition::InvalidArgument;
            return RequestDisposition::ImmediateResponse;
        }

        case MessageType::ProgramUpdateRequest:
        {
            const uint8_t error_part
                = request.payload_size != 0U && request.payload[0] < 4U
                      ? request.payload[0]
                      : 0U;
            if(request.schema_version != kProgramSchemaVersion)
            {
                MakeError(request,
                          ErrorCode::UnsupportedSchema,
                          ResourceKind::Program,
                          error_part,
                          request.schema_version,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            ProgramTransfer transfer;
            if(!ParseProgramUpdateRequest(request, &transfer))
            {
                MakeError(request,
                          ErrorCode::InvalidPayload,
                          ResourceKind::Program,
                          error_part,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            if(transfer.revision != revision_)
            {
                MakeError(request,
                          ErrorCode::RevisionConflict,
                          ResourceKind::Program,
                          transfer.part,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            if(revision_ == std::numeric_limits<uint64_t>::max())
            {
                MakeError(request,
                          ErrorCode::Internal,
                          ResourceKind::Program,
                          transfer.part,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }

            PerformanceState candidate = state_;
            candidate.programs[transfer.part] = transfer.program;
            if(!IsValidPerformanceState(candidate))
            {
                MakeError(request,
                          ErrorCode::InvalidPayload,
                          ResourceKind::Program,
                          transfer.part,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            prepared->request_type      = request.type;
            prepared->resource          = ResourceKind::Program;
            prepared->part              = transfer.part;
            prepared->transaction_id    = request.transaction_id;
            prepared->expected_revision = transfer.revision;
            prepared->performance       = candidate;
            return RequestDisposition::PublicationRequired;
        }

        case MessageType::PerformanceUpdateRequest:
        {
            if(request.schema_version != kPerformanceSchemaVersion)
            {
                MakeError(request,
                          ErrorCode::UnsupportedSchema,
                          ResourceKind::Performance,
                          0U,
                          request.schema_version,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            PerformanceTransfer transfer;
            if(!ParsePerformanceUpdateRequest(request, &transfer))
            {
                MakeError(request,
                          ErrorCode::InvalidPayload,
                          ResourceKind::Performance,
                          0U,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            if(transfer.revision != revision_)
            {
                MakeError(request,
                          ErrorCode::RevisionConflict,
                          ResourceKind::Performance,
                          0U,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            if(revision_ == std::numeric_limits<uint64_t>::max())
            {
                MakeError(request,
                          ErrorCode::Internal,
                          ResourceKind::Performance,
                          0U,
                          0U,
                          immediate_response);
                return RequestDisposition::ImmediateResponse;
            }
            prepared->request_type      = request.type;
            prepared->resource          = ResourceKind::Performance;
            prepared->part              = 0U;
            prepared->transaction_id    = request.transaction_id;
            prepared->expected_revision = transfer.revision;
            prepared->performance       = transfer.performance;
            return RequestDisposition::PublicationRequired;
        }

        case MessageType::ErrorResponse:
            // An error is never answered with another error. If a host
            // routes this device's output back to its input, each reply
            // would otherwise draw a fresh error and the exchange would
            // never end. Dropping errors ends it after one hop.
            return RequestDisposition::InvalidArgument;

        case MessageType::CapabilitiesResponse:
        case MessageType::ProgramStateResponse:
        case MessageType::PerformanceStateResponse:
        case MessageType::Acknowledgement:
            MakeError(request,
                      ErrorCode::UnsupportedMessage,
                      ResourceKind::Performance,
                      0U,
                      static_cast<uint32_t>(request.type),
                      immediate_response);
            return RequestDisposition::ImmediateResponse;
    }
    return RequestDisposition::InvalidArgument;
}

bool DeviceEndpoint::CommitPreparedUpdate(
    const PreparedUpdate& prepared,
    bool publication_succeeded,
    Frame* response)
{
    if(!initialized_ || response == nullptr
       || prepared.transaction_id == 0U)
        return false;

    Frame request;
    request.type           = prepared.request_type;
    request.transaction_id = prepared.transaction_id;

    const bool program_update
        = prepared.request_type == MessageType::ProgramUpdateRequest
          && prepared.resource == ResourceKind::Program
          && prepared.part < 4U;
    const bool performance_update
        = prepared.request_type == MessageType::PerformanceUpdateRequest
          && prepared.resource == ResourceKind::Performance
          && prepared.part == 0U;
    if((!program_update && !performance_update)
       || !IsValidPerformanceState(prepared.performance))
    {
        return MakeError(request,
                         ErrorCode::InvalidPayload,
                         prepared.resource,
                         prepared.part,
                         0U,
                         response);
    }
    if(prepared.expected_revision != revision_)
    {
        return MakeError(request,
                         ErrorCode::RevisionConflict,
                         prepared.resource,
                         prepared.part,
                         0U,
                         response);
    }
    if(!publication_succeeded
       || revision_ == std::numeric_limits<uint64_t>::max())
    {
        return MakeError(request,
                         ErrorCode::Internal,
                         prepared.resource,
                         prepared.part,
                         0U,
                         response);
    }

    state_ = prepared.performance;
    ++revision_;
    return MakeAccepted(prepared.request_type,
                        prepared.resource,
                        prepared.part,
                        prepared.transaction_id,
                        response);
}

bool DeviceEndpoint::HandleRequest(const Frame& request, Frame* response)
{
    PreparedUpdate prepared;
    const RequestDisposition disposition
        = PrepareRequest(request, &prepared, response);
    if(disposition == RequestDisposition::ImmediateResponse)
        return true;
    if(disposition == RequestDisposition::PublicationRequired)
        return CommitPreparedUpdate(prepared, true, response);
    return false;
}

} // namespace protocol
} // namespace variasynth
