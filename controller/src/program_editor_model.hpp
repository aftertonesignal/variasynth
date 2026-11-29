#pragma once

#include "protocol/state_protocol.hpp"

#include <cstddef>
#include <cstdint>

namespace variasynth
{
namespace controller
{

/**
 * Host-view identities for the functional editor.
 *
 * These values are neither wire IDs nor persisted plug-in parameter IDs. The
 * canonical Program schema remains the only device-state representation.
 */
enum class EditorControlId : uint8_t
{
    ModalineAspect,
    ModalineRigidity,
    ModalineDecay,
    ModalineDamping,
    ModalineStrikePosition,
    ModalineHardness,
    ModalineNoise,

    StringlineDecay,
    StringlineDamping,
    StringlineHardness,
    StringlinePickup,
    StringlineNoise,
    StringlineInharmonicity,

    PhasineAttack,
    PhasineDistortion,
    PhasineFloor,
    PhasineBrightnessDecay,
    PhasineResonance,
    PhasineRatio,
    PhasineAmplitudeDecay,
    PhasineSustain,
    PhasineRelease,

    GlassineAspect,
    GlassineRigidity,
    GlassinePressure,
    GlassineSpeed,
    GlassineContact,
    GlassineDamping,
    GlassineDecay,

    Level,
    Pan,
    PressureDepth,
    FilterEnabled,
    FilterCutoff,
    FilterResonance,
    FilterContour,
    FilterContourDecay,
    FilterKeyTracking,
    FilterResponse,
};

enum class EditorValueCurve : uint8_t
{
    Linear,
    Logarithmic,
};

enum class EditorLifecycle : uint8_t
{
    NextStrike,
    Live,
    Relationship,
};

enum class EditorControlFamily : uint8_t
{
    Excitation,
    Resonance,
    Output,
};

struct EditorControlDescriptor
{
    EditorControlId id;
    const char*     label;
    const char*     unit;
    float           minimum;
    float           maximum;
    float           step;
    float           display_scale;
    float           skew_midpoint;
    uint8_t         decimals;
    EditorValueCurve curve;
    EditorLifecycle  lifecycle;
    EditorControlFamily family;
};

struct EditorControlList
{
    const EditorControlId* data = nullptr;
    std::size_t            size = 0U;
};

const EditorControlDescriptor* FindEditorControlDescriptor(
    EditorControlId id);
EditorControlList MachineEditorControls(StructureId structure);
EditorControlList CommonEditorControls();

const char* EditorStructureName(StructureId structure);
const char* EditorStructureEyebrow(StructureId structure);
const char* EditorStructureStatement(StructureId structure);
const char* EditorStructureDescription(StructureId structure);
const char* EditorLifecycleText(EditorLifecycle lifecycle);
const char* EditorControlFamilyName(EditorControlFamily family);
const char* EditorControlFamilyDescription(EditorControlFamily family);

/** Snap a UI double onto the descriptor's physical grid before narrowing. */
bool CanonicalizeEditorValue(EditorControlId id,
                             double          requested,
                             float*          output);

bool ReadEditorControl(const Program& program,
                       EditorControlId id,
                       float*          output);

/**
 * Change one field on a complete Program copy. The operation is atomic: an
 * invalid proposal leaves the caller's Program untouched.
 */
bool WriteEditorControl(Program*         program,
                        EditorControlId id,
                        double          requested,
                        float*          applied = nullptr);

bool SetEditorStructure(Program* program, StructureId structure);

/** Canonical fieldwise equality; object padding never participates. */
bool SameEditorProgram(const Program& first, const Program& second);
bool SameEditorPerformance(const protocol::PerformanceState& first,
                           const protocol::PerformanceState& second);

enum class ApplyStepKind : uint8_t
{
    /** The draft already equals device state. */
    None,
    /** Replace one Part's Program. */
    Program,
    /** Replace the complete Performance. */
    Performance,
};

struct ApplyStep
{
    ApplyStepKind kind = ApplyStepKind::None;
    uint8_t       part = 0U;
};

/**
 * The next update that moves the device from `authoritative` toward `draft`.
 *
 * Every Part that differs is sent, not only the one on screen. Parts go one
 * Program at a time because a Program update leaves the other Parts' live
 * control gestures alone, where a complete Performance is a load and resets
 * all four. The complete Performance is used when the caller asks for one or
 * when the MIDI channel map or stereo motion differs, which no Program
 * update can express. Call again with the acknowledged state until `None`.
 */
ApplyStep NextApplyStep(const protocol::PerformanceState& draft,
                        const protocol::PerformanceState& authoritative,
                        bool complete_performance_requested);

} // namespace controller
} // namespace variasynth
