#pragma once

#include "modaline_body_limits.hpp"
#include "protocol/state_protocol.hpp"

#include <cstdint>

namespace variasynth
{
namespace controller
{

/**
 * Read the performance-facing Modaline Body value from one active Program.
 * Resident inactive Modaline payloads are deliberately not exposed as the
 * selected Machine's control surface.
 */
bool ReadModalineBody(const protocol::PerformanceState& performance,
                      uint8_t                           part,
                      float*                            output);

/**
 * Form one complete Program proposal from device-authoritative Performance
 * state. The physical aspect ratio is clamped at the host input boundary and
 * then validated by the canonical protocol schema.
 */
bool MakeModalineBodyProgramEdit(
    const protocol::PerformanceState& performance,
    uint8_t                           part,
    float                             requested_body,
    Program*                          output,
    float*                            applied_body = nullptr);

} // namespace controller
} // namespace variasynth
