#pragma once

#include <cstdint>

#include "engine/structure_program.hpp"

namespace variasynth
{

static constexpr uint8_t kStructureSelectController = 119U;

/**
 * Decode the four product MIDI bands used by the catalog engine.
 *
 * The retired low band is absorbed into Modaline. The four established
 * product representatives remain unchanged, so existing product fixtures and
 * DAW automation keep their meanings without retaining a retired Structure.
 */
constexpr StructureId StructureFromMidiSelection(uint8_t value)
{
    return value < 52U
               ? StructureId::Modaline
               : (value < 78U
                      ? StructureId::Phasine
                      : (value < 104U ? StructureId::Stringline
                                      : StructureId::Glassine));
}

/** One unambiguous interior value for a known Structure fixture or host test. */
constexpr uint8_t RepresentativeMidiSelection(StructureId structure_id)
{
    return structure_id == StructureId::Modaline
               ? 38U
               : (structure_id == StructureId::Phasine
                      ? 64U
                      : (structure_id == StructureId::Stringline
                             ? 90U
                             : (structure_id == StructureId::Glassine ? 116U
                                                                      : 0U)));
}

static_assert(StructureFromMidiSelection(0U) == StructureId::Modaline,
              "selection must begin with Modaline");
static_assert(StructureFromMidiSelection(51U) == StructureId::Modaline,
              "Modaline selection band must end at 51");
static_assert(StructureFromMidiSelection(52U) == StructureId::Phasine,
              "Phasine selection band must begin at 52");
static_assert(StructureFromMidiSelection(77U) == StructureId::Phasine,
              "Phasine selection band must end at 77");
static_assert(StructureFromMidiSelection(78U) == StructureId::Stringline,
              "Stringline selection band must begin at 78");
static_assert(StructureFromMidiSelection(103U) == StructureId::Stringline,
              "Stringline selection band must end at 103");
static_assert(StructureFromMidiSelection(104U) == StructureId::Glassine,
              "Glassine selection band must begin at 104");
static_assert(StructureFromMidiSelection(127U) == StructureId::Glassine,
              "selection must end with Glassine");

static_assert(RepresentativeMidiSelection(StructureId::Invalid) == 0U,
              "invalid StructureId must not gain a fixture representative");
static_assert(RepresentativeMidiSelection(StructureId::Modaline) == 38U,
              "Modaline fixture value must remain stable");
static_assert(RepresentativeMidiSelection(StructureId::Phasine) == 64U,
              "Phasine fixture value must remain stable");
static_assert(RepresentativeMidiSelection(StructureId::Stringline) == 90U,
              "Stringline fixture value must remain stable");
static_assert(RepresentativeMidiSelection(StructureId::Glassine) == 116U,
              "Glassine fixture value must remain stable");

static_assert(
    StructureFromMidiSelection(
        RepresentativeMidiSelection(StructureId::Modaline))
        == StructureId::Modaline,
    "Modaline representative must round-trip");
static_assert(
    StructureFromMidiSelection(
        RepresentativeMidiSelection(StructureId::Phasine))
        == StructureId::Phasine,
    "Phasine representative must round-trip");
static_assert(
    StructureFromMidiSelection(
        RepresentativeMidiSelection(StructureId::Stringline))
        == StructureId::Stringline,
    "Stringline representative must round-trip");
static_assert(
    StructureFromMidiSelection(
        RepresentativeMidiSelection(StructureId::Glassine))
        == StructureId::Glassine,
    "Glassine representative must round-trip");

} // namespace variasynth
