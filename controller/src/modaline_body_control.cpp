#include "modaline_body_control.hpp"

#include <cmath>

namespace variasynth
{
namespace controller
{

bool ReadModalineBody(const protocol::PerformanceState& performance,
                      uint8_t                           part,
                      float*                            output)
{
    if(output == nullptr || part >= 4U
       || !protocol::IsValidPerformanceState(performance))
        return false;
    const Program& program = performance.programs[part];
    if(program.structure_id != StructureId::Modaline)
        return false;
    *output = program.modaline.parameters.aspect;
    return true;
}

bool MakeModalineBodyProgramEdit(
    const protocol::PerformanceState& performance,
    uint8_t                           part,
    float                             requested_body,
    Program*                          output,
    float*                            applied_body)
{
    float current = 0.0f;
    if(output == nullptr || !std::isfinite(requested_body)
       || !ReadModalineBody(performance, part, &current))
        return false;

    (void)current;
    const float clamped
        = requested_body < kModalineBodyMinimum
              ? kModalineBodyMinimum
              : (requested_body > kModalineBodyMaximum
                     ? kModalineBodyMaximum
                     : requested_body);
    Program candidate = performance.programs[part];
    candidate.modaline.parameters.aspect = clamped;
    if(!protocol::IsValidProtocolProgram(candidate))
        return false;
    *output = candidate;
    if(applied_body != nullptr)
        *applied_body = clamped;
    return true;
}

} // namespace controller
} // namespace variasynth
