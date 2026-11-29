#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "engine/performance_state.hpp"

namespace variasynth
{
namespace protocol
{

static constexpr uint8_t  kProtocolMajor = 1U;
static constexpr uint8_t  kProtocolMinor = 0U;
static constexpr uint16_t kProgramSchemaVersion = 1U;
static constexpr uint16_t kLegacyPerformanceSchemaVersion = 1U;
static constexpr uint16_t kPerformanceSchemaVersion = 2U;

static constexpr std::size_t kProgramPayloadBytes = 173U;
static constexpr std::size_t kLegacyPerformancePayloadBytes = 704U;
static constexpr std::size_t kPerformancePayloadBytes = 708U;
static constexpr std::size_t kMaximumPayloadBytes = 716U;
static constexpr std::size_t kFrameHeaderBytes = 20U;
static constexpr std::size_t kMaximumFrameBytes
    = kFrameHeaderBytes + kMaximumPayloadBytes;
static constexpr std::size_t kMaximumSysExBytes
    = 6U + kMaximumFrameBytes
      + (kMaximumFrameBytes + 6U) / 7U;

static constexpr uint8_t kDevelopmentSysExId = 0x7dU;
static constexpr uint8_t kSysExFamilyFirst   = 0x56U;
static constexpr uint8_t kSysExFamilySecond  = 0x53U;
static constexpr uint8_t kSysExEnvelopeVersion = 1U;

enum class MessageType : uint8_t
{
    DiscoverRequest           = 1U,
    CapabilitiesResponse      = 2U,
    QueryRequest              = 3U,
    ProgramStateResponse      = 4U,
    PerformanceStateResponse  = 5U,
    ProgramUpdateRequest      = 6U,
    PerformanceUpdateRequest  = 7U,
    Acknowledgement           = 8U,
    ErrorResponse             = 9U,
};

enum class ResourceKind : uint8_t
{
    Program     = 1U,
    Performance = 2U,
};

enum class ErrorCode : uint8_t
{
    UnsupportedSchema  = 1U,
    UnsupportedMessage = 2U,
    InvalidPayload      = 3U,
    InvalidResource     = 4U,
    RevisionConflict    = 5U,
    Busy                = 6U,
    Internal            = 7U,
};

enum class DecodeStatus : uint8_t
{
    Ok,
    InvalidArgument,
    Truncated,
    Oversized,
    BadMagic,
    UnsupportedProtocol,
    UnknownMessage,
    ReservedNonZero,
    LengthMismatch,
    CrcMismatch,
    NonCanonical,
};

enum class StreamResult : uint8_t
{
    Ignored,
    InProgress,
    Complete,
    Rejected,
};

enum CapabilityFlag : uint32_t
{
    kCapabilityQueryProgram          = 1UL << 0U,
    kCapabilityUpdateProgram         = 1UL << 1U,
    kCapabilityQueryPerformance      = 1UL << 2U,
    kCapabilityUpdatePerformance     = 1UL << 3U,
    kCapabilityGlobalPanic           = 1UL << 4U,
    kCapabilityPersistentPerformance = 1UL << 5U,
};

static constexpr uint32_t kRequiredControllerCapabilities
    = kCapabilityQueryProgram | kCapabilityUpdateProgram
      | kCapabilityQueryPerformance | kCapabilityUpdatePerformance;
static constexpr uint32_t kDefaultDeviceCapabilities
    = kRequiredControllerCapabilities | kCapabilityGlobalPanic;
static constexpr uint32_t kKnownDeviceCapabilities
    = kDefaultDeviceCapabilities | kCapabilityPersistentPerformance;

using PerformanceState = variasynth::PerformanceState;

struct Frame
{
    MessageType type           = MessageType::DiscoverRequest;
    uint16_t    schema_version = 0U;
    uint32_t    transaction_id = 0U;
    std::array<uint8_t, kMaximumPayloadBytes> payload = {};
    std::size_t payload_size = 0U;
};

struct EncodedFrame
{
    std::array<uint8_t, kMaximumFrameBytes> bytes = {};
    std::size_t size = 0U;
};

struct SysExMessage
{
    std::array<uint8_t, kMaximumSysExBytes> bytes = {};
    std::size_t size = 0U;
};

struct Capabilities
{
    uint8_t  part_count                 = 4U;
    uint8_t  voice_count                = 8U;
    uint8_t  structure_mask             = 0x0fU;
    uint32_t flags                      = kDefaultDeviceCapabilities;
    uint16_t maximum_frame_bytes        = kMaximumFrameBytes;
    uint16_t program_schema_version     = kProgramSchemaVersion;
    uint16_t performance_schema_version = kPerformanceSchemaVersion;
    uint64_t performance_revision       = 0U;
};

struct Query
{
    ResourceKind resource = ResourceKind::Performance;
    uint8_t      part     = 0U;
};

struct ProgramTransfer
{
    uint8_t  part     = 0U;
    uint64_t revision = 0U;
    Program  program;
};

struct PerformanceTransfer
{
    uint64_t         revision = 0U;
    PerformanceState performance;
};

struct Acknowledgement
{
    MessageType  acknowledged_type = MessageType::DiscoverRequest;
    ResourceKind resource           = ResourceKind::Performance;
    uint8_t      part               = 0U;
    uint64_t     revision           = 0U;
    uint32_t     performance_fingerprint = 0U;
};

struct ErrorResponse
{
    MessageType  failed_type     = MessageType::DiscoverRequest;
    ErrorCode    error           = ErrorCode::InvalidPayload;
    ResourceKind resource        = ResourceKind::Performance;
    uint8_t      part            = 0U;
    uint64_t     current_revision = 0U;
    uint32_t     detail           = 0U;
};

bool IsKnownMessageType(MessageType type);
bool IsValidProtocolProgram(const Program& program);
bool IsValidPerformanceState(const PerformanceState& performance);

uint32_t Crc32(const uint8_t* bytes, std::size_t size);
uint32_t PerformanceFingerprint(const PerformanceState& performance);

bool EncodeProgram(const Program& program,
                   uint8_t*       output,
                   std::size_t    capacity);
bool DecodeProgram(const uint8_t* bytes,
                   std::size_t    size,
                   Program*       output);
bool EncodePerformance(const PerformanceState& performance,
                       uint8_t*                output,
                       std::size_t             capacity);
bool DecodePerformance(const uint8_t* bytes,
                       std::size_t    size,
                       PerformanceState* output);

bool EncodeFrame(const Frame& frame, EncodedFrame* output);
DecodeStatus DecodeFrame(const uint8_t* bytes,
                         std::size_t    size,
                         Frame*         output);
bool EncodeSysEx(const Frame& frame, SysExMessage* output);

/**
 * Reads the message type out of one complete Variasynth SysEx message
 * (leading F0 included) without decoding or validating the frame.
 *
 * This is a routing aid for code that forwards MIDI and must decide cheaply
 * what a message is. It allocates nothing and is not a substitute for
 * DecodeFrame: a `true` result says only that the envelope is Variasynth's
 * and names a known type.
 */
bool PeekSysExMessageType(const uint8_t* bytes,
                          std::size_t    size,
                          MessageType*   output);

/** True for the messages only a device sends. */
bool IsDeviceReply(MessageType type);

bool MakeDiscoverRequest(uint32_t transaction_id, Frame* output);
bool MakeCapabilitiesResponse(uint32_t            transaction_id,
                              const Capabilities& capabilities,
                              Frame*              output);
bool ParseCapabilitiesResponse(const Frame& frame,
                               Capabilities* output);
bool MakeQueryRequest(uint32_t     transaction_id,
                      ResourceKind resource,
                      uint8_t      part,
                      Frame*       output);
bool ParseQueryRequest(const Frame& frame, Query* output);
bool MakeProgramStateResponse(uint32_t       transaction_id,
                              uint8_t        part,
                              uint64_t       revision,
                              const Program& program,
                              Frame*         output);
bool ParseProgramStateResponse(const Frame& frame,
                               ProgramTransfer* output);
bool MakePerformanceStateResponse(
    uint32_t                transaction_id,
    uint64_t                revision,
    const PerformanceState& performance,
    Frame*                  output);
bool ParsePerformanceStateResponse(const Frame& frame,
                                   PerformanceTransfer* output);
bool MakeProgramUpdateRequest(uint32_t       transaction_id,
                              uint8_t        part,
                              uint64_t       expected_revision,
                              const Program& program,
                              Frame*         output);
bool ParseProgramUpdateRequest(const Frame& frame,
                               ProgramTransfer* output);
bool MakePerformanceUpdateRequest(
    uint32_t                transaction_id,
    uint64_t                expected_revision,
    const PerformanceState& performance,
    Frame*                  output);
bool ParsePerformanceUpdateRequest(const Frame& frame,
                                   PerformanceTransfer* output);
bool MakeAcknowledgement(uint32_t               transaction_id,
                         const Acknowledgement& acknowledgement,
                         Frame*                 output);
bool ParseAcknowledgement(const Frame& frame,
                          Acknowledgement* output);
bool MakeErrorResponse(uint32_t             transaction_id,
                       const ErrorResponse& error,
                       Frame*               output);
bool ParseErrorResponse(const Frame& frame, ErrorResponse* output);

class SysExStreamDecoder
{
  public:
    SysExStreamDecoder() { Reset(); }

    void Reset();
    StreamResult Feed(uint8_t byte, Frame* completed_frame);
    DecodeStatus LastDecodeStatus() const { return last_decode_status_; }

  private:
    void Begin();
    StreamResult Reject();

    EncodedFrame encoded_;
    uint8_t envelope_index_ = 0U;
    uint8_t group_prefix_   = 0U;
    uint8_t group_data_count_ = 0U;
    bool    group_has_prefix_ = false;
    bool    active_         = false;
    DecodeStatus last_decode_status_ = DecodeStatus::Truncated;
};

static_assert(sizeof(float) == 4U,
              "protocol requires four-byte binary32 float storage");
static_assert(kMaximumFrameBytes <= 1024U,
              "version-one frame must remain a small fixed transaction");
static_assert(kMaximumSysExBytes <= 1024U,
              "version-one SysEx transaction must remain below one KiB");

} // namespace protocol
} // namespace variasynth
