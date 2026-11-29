#include "read_only_transport_probe.hpp"

namespace variasynth
{
namespace controller
{

bool MakeReadOnlyInboundPayloadProbe(uint32_t transaction_id,
                                     std::size_t payload_size,
                                     protocol::Frame* output,
                                     std::size_t* encoded_size)
{
    if(output == nullptr || encoded_size == nullptr
       || transaction_id == 0U
       || payload_size > protocol::kMaximumPayloadBytes)
        return false;
    protocol::Frame candidate;
    candidate.type = protocol::MessageType::PerformanceStateResponse;
    candidate.schema_version = protocol::kPerformanceSchemaVersion;
    candidate.transaction_id = transaction_id;
    candidate.payload_size = payload_size;
    for(std::size_t index = 0U; index < payload_size; ++index)
        candidate.payload[index]
            = static_cast<uint8_t>((index * 37U + 11U) & 0xffU);
    protocol::SysExMessage message;
    if(!protocol::EncodeSysEx(candidate, &message))
        return false;
    *output = candidate;
    *encoded_size = message.size;
    return true;
}

bool IsExpectedReadOnlyInboundProbeResponse(
    const protocol::Frame& response,
    uint32_t transaction_id,
    uint64_t revision)
{
    protocol::ErrorResponse error;
    return response.transaction_id == transaction_id
           && protocol::ParseErrorResponse(response, &error)
           && error.failed_type
                  == protocol::MessageType::PerformanceStateResponse
           && error.error == protocol::ErrorCode::UnsupportedMessage
           && error.resource == protocol::ResourceKind::Performance
           && error.part == 0U && error.current_revision == revision
           && error.detail
                  == static_cast<uint32_t>(
                      protocol::MessageType::PerformanceStateResponse);
}

} // namespace controller
} // namespace variasynth
