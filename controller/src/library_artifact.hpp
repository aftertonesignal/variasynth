#pragma once

#include "protocol/state_protocol.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace variasynth
{
namespace controller
{

enum class LibraryArtifactKind : uint8_t
{
    Patch       = 1U,
    Performance = 2U,
};

enum class LibraryArtifactDecodeStatus : uint8_t
{
    Ok,
    InvalidArgument,
    Truncated,
    Oversized,
    BadMagic,
    UnsupportedContainerVersion,
    UnknownKind,
    ReservedNonZero,
    UnsupportedPayloadSchema,
    LengthMismatch,
    CrcMismatch,
    InvalidMetadata,
    InvalidPayload,
};

/**
 * Host-library wrapper around one canonical Program or Performance payload.
 *
 * Metadata belongs to the librarian, not the render Engine. The selected
 * kind determines which state member is encoded; the other member is ignored.
 */
struct LibraryArtifact
{
    LibraryArtifactKind kind = LibraryArtifactKind::Patch;
    std::string identifier;
    std::string name;
    std::string author;
    Program program{};
    protocol::PerformanceState performance{};
};

static constexpr uint16_t kLibraryContainerVersion = 1U;
static constexpr std::size_t kLibraryHeaderBytes = 24U;
static constexpr std::size_t kMaximumLibraryIdentifierBytes = 63U;
static constexpr std::size_t kMaximumLibraryNameBytes = 96U;
static constexpr std::size_t kMaximumLibraryAuthorBytes = 64U;
static constexpr std::size_t kMaximumLibraryArtifactBytes
    = kLibraryHeaderBytes + kMaximumLibraryIdentifierBytes
      + kMaximumLibraryNameBytes + kMaximumLibraryAuthorBytes
      + protocol::kPerformancePayloadBytes;

bool EncodeLibraryArtifact(const LibraryArtifact& artifact,
                           std::vector<uint8_t>* output);

LibraryArtifactDecodeStatus DecodeLibraryArtifact(
    const uint8_t* bytes,
    std::size_t size,
    LibraryArtifact* output);

} // namespace controller
} // namespace variasynth
