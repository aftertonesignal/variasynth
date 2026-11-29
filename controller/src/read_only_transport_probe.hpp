#pragma once

#include "protocol/state_protocol.hpp"

#include <cstddef>
#include <cstdint>

namespace variasynth
{
namespace controller
{

static constexpr uint32_t kReadOnlyTransportProbeTransaction
    = 0x7f000001UL;

bool MakeReadOnlyInboundPayloadProbe(uint32_t transaction_id,
                                     std::size_t payload_size,
                                     protocol::Frame* output,
                                     std::size_t* encoded_size);

bool IsExpectedReadOnlyInboundProbeResponse(
    const protocol::Frame& response,
    uint32_t transaction_id,
    uint64_t revision);

} // namespace controller
} // namespace variasynth
