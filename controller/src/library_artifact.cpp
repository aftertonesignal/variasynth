#include "library_artifact.hpp"

#include <algorithm>
#include <cstring>

namespace variasynth
{
namespace controller
{
namespace
{

constexpr uint8_t kLibraryMagic[4] = {0x56U, 0x53U, 0x4cU, 0x31U};
constexpr std::size_t kCrcOffset = 20U;

void StoreU16(uint8_t* bytes, uint16_t value)
{
    bytes[0] = static_cast<uint8_t>(value & 0xffU);
    bytes[1] = static_cast<uint8_t>((value >> 8U) & 0xffU);
}

void StoreU32(uint8_t* bytes, uint32_t value)
{
    for(uint8_t index = 0U; index < 4U; ++index)
    {
        bytes[index] = static_cast<uint8_t>(value & 0xffU);
        value >>= 8U;
    }
}

uint16_t LoadU16(const uint8_t* bytes)
{
    return static_cast<uint16_t>(bytes[0])
           | static_cast<uint16_t>(
               static_cast<uint16_t>(bytes[1]) << 8U);
}

uint32_t LoadU32(const uint8_t* bytes)
{
    uint32_t value = 0U;
    for(uint8_t index = 0U; index < 4U; ++index)
        value |= static_cast<uint32_t>(bytes[index]) << (index * 8U);
    return value;
}

bool IsIdentifierCharacter(uint8_t value)
{
    return (value >= static_cast<uint8_t>('a')
            && value <= static_cast<uint8_t>('z'))
           || (value >= static_cast<uint8_t>('A')
               && value <= static_cast<uint8_t>('Z'))
           || (value >= static_cast<uint8_t>('0')
               && value <= static_cast<uint8_t>('9'))
           || value == static_cast<uint8_t>('.')
           || value == static_cast<uint8_t>('-')
           || value == static_cast<uint8_t>('_');
}

bool IsValidIdentifier(const std::string& value)
{
    if(value.empty() || value.size() > kMaximumLibraryIdentifierBytes)
        return false;
    return std::all_of(value.begin(), value.end(), [](char character) {
        return IsIdentifierCharacter(static_cast<uint8_t>(character));
    });
}

bool IsContinuation(uint8_t value)
{
    return (value & 0xc0U) == 0x80U;
}

bool IsValidUtf8Text(const std::string& value,
                     std::size_t maximum,
                     bool require_non_space)
{
    if(value.size() > maximum
       || (require_non_space && value.empty()))
        return false;

    bool has_non_space = false;
    std::size_t index = 0U;
    while(index < value.size())
    {
        const uint8_t first = static_cast<uint8_t>(value[index]);
        uint32_t codepoint = 0U;
        std::size_t following = 0U;
        if(first < 0x80U)
        {
            codepoint = first;
        }
        else if(first >= 0xc2U && first <= 0xdfU)
        {
            codepoint = first & 0x1fU;
            following = 1U;
        }
        else if(first >= 0xe0U && first <= 0xefU)
        {
            codepoint = first & 0x0fU;
            following = 2U;
        }
        else if(first >= 0xf0U && first <= 0xf4U)
        {
            codepoint = first & 0x07U;
            following = 3U;
        }
        else
        {
            return false;
        }

        if(index + following >= value.size())
            return false;
        for(std::size_t offset = 1U; offset <= following; ++offset)
        {
            const uint8_t next
                = static_cast<uint8_t>(value[index + offset]);
            if(!IsContinuation(next))
                return false;
            codepoint = (codepoint << 6U) | (next & 0x3fU);
        }

        if((following == 1U && codepoint < 0x80U)
           || (following == 2U && codepoint < 0x800U)
           || (following == 3U && codepoint < 0x10000U)
           || codepoint > 0x10ffffU
           || (codepoint >= 0xd800U && codepoint <= 0xdfffU)
           || codepoint == 0U
           || (codepoint < 0x20U)
           || codepoint == 0x7fU)
            return false;

        // A name is shown in lists and used to tell sounds apart. C1
        // controls, line and paragraph separators, and the bidirectional
        // embedding, override, and isolate controls can make one name render
        // as another, so a shared file carrying them is refused.
        if((codepoint >= 0x80U && codepoint <= 0x9fU)
           || (codepoint >= 0x2028U && codepoint <= 0x202eU)
           || (codepoint >= 0x2066U && codepoint <= 0x2069U))
            return false;

        if(codepoint != static_cast<uint32_t>(' ')
           && codepoint != static_cast<uint32_t>('\t'))
            has_non_space = true;
        index += following + 1U;
    }
    return !require_non_space || has_non_space;
}

bool IsKnownKind(LibraryArtifactKind kind)
{
    return kind == LibraryArtifactKind::Patch
           || kind == LibraryArtifactKind::Performance;
}

uint16_t PayloadSchema(LibraryArtifactKind kind)
{
    return kind == LibraryArtifactKind::Patch
               ? protocol::kProgramSchemaVersion
               : protocol::kPerformanceSchemaVersion;
}

std::size_t PayloadBytes(LibraryArtifactKind kind)
{
    return kind == LibraryArtifactKind::Patch
               ? protocol::kProgramPayloadBytes
               : protocol::kPerformancePayloadBytes;
}

bool IsSupportedPayloadSchema(LibraryArtifactKind kind, uint16_t schema)
{
    if(kind == LibraryArtifactKind::Patch)
        return schema == protocol::kProgramSchemaVersion;
    return kind == LibraryArtifactKind::Performance
           && (schema == protocol::kPerformanceSchemaVersion
               || schema == protocol::kLegacyPerformanceSchemaVersion);
}

std::size_t PayloadBytesForSchema(LibraryArtifactKind kind,
                                  uint16_t schema)
{
    if(kind == LibraryArtifactKind::Patch)
        return protocol::kProgramPayloadBytes;
    return schema == protocol::kLegacyPerformanceSchemaVersion
               ? protocol::kLegacyPerformancePayloadBytes
               : protocol::kPerformancePayloadBytes;
}

bool EncodePayload(const LibraryArtifact& artifact, uint8_t* output)
{
    if(artifact.kind == LibraryArtifactKind::Patch)
        return protocol::EncodeProgram(
            artifact.program, output, protocol::kProgramPayloadBytes);
    if(artifact.kind == LibraryArtifactKind::Performance)
        return protocol::EncodePerformance(
            artifact.performance,
            output,
            protocol::kPerformancePayloadBytes);
    return false;
}

} // namespace

bool EncodeLibraryArtifact(const LibraryArtifact& artifact,
                           std::vector<uint8_t>* output)
{
    if(output == nullptr || !IsKnownKind(artifact.kind)
       || !IsValidIdentifier(artifact.identifier)
       || !IsValidUtf8Text(
           artifact.name, kMaximumLibraryNameBytes, true)
       || !IsValidUtf8Text(
           artifact.author, kMaximumLibraryAuthorBytes, false))
        return false;

    const std::size_t payload_size = PayloadBytes(artifact.kind);
    const std::size_t total_size
        = kLibraryHeaderBytes + artifact.identifier.size()
          + artifact.name.size() + artifact.author.size() + payload_size;
    if(total_size > kMaximumLibraryArtifactBytes)
        return false;

    std::vector<uint8_t> candidate(total_size, 0U);
    std::memcpy(candidate.data(), kLibraryMagic, sizeof(kLibraryMagic));
    StoreU16(candidate.data() + 4U, kLibraryContainerVersion);
    candidate[6U] = static_cast<uint8_t>(artifact.kind);
    candidate[7U] = 0U;
    StoreU16(candidate.data() + 8U, PayloadSchema(artifact.kind));
    StoreU16(candidate.data() + 10U,
             static_cast<uint16_t>(artifact.identifier.size()));
    StoreU16(candidate.data() + 12U,
             static_cast<uint16_t>(artifact.name.size()));
    StoreU16(candidate.data() + 14U,
             static_cast<uint16_t>(artifact.author.size()));
    StoreU32(candidate.data() + 16U,
             static_cast<uint32_t>(payload_size));

    std::size_t offset = kLibraryHeaderBytes;
    std::memcpy(candidate.data() + offset,
                artifact.identifier.data(),
                artifact.identifier.size());
    offset += artifact.identifier.size();
    std::memcpy(candidate.data() + offset,
                artifact.name.data(),
                artifact.name.size());
    offset += artifact.name.size();
    if(!artifact.author.empty())
    {
        std::memcpy(candidate.data() + offset,
                    artifact.author.data(),
                    artifact.author.size());
        offset += artifact.author.size();
    }
    if(!EncodePayload(artifact, candidate.data() + offset))
        return false;

    StoreU32(candidate.data() + kCrcOffset, 0U);
    const uint32_t crc
        = protocol::Crc32(candidate.data(), candidate.size());
    StoreU32(candidate.data() + kCrcOffset, crc);
    *output = candidate;
    return true;
}

LibraryArtifactDecodeStatus DecodeLibraryArtifact(
    const uint8_t* bytes,
    std::size_t size,
    LibraryArtifact* output)
{
    if(bytes == nullptr || output == nullptr)
        return LibraryArtifactDecodeStatus::InvalidArgument;
    if(size < kLibraryHeaderBytes)
        return LibraryArtifactDecodeStatus::Truncated;
    if(size > kMaximumLibraryArtifactBytes)
        return LibraryArtifactDecodeStatus::Oversized;
    if(std::memcmp(bytes, kLibraryMagic, sizeof(kLibraryMagic)) != 0)
        return LibraryArtifactDecodeStatus::BadMagic;
    if(LoadU16(bytes + 4U) != kLibraryContainerVersion)
        return LibraryArtifactDecodeStatus::UnsupportedContainerVersion;

    const auto kind = static_cast<LibraryArtifactKind>(bytes[6U]);
    if(!IsKnownKind(kind))
        return LibraryArtifactDecodeStatus::UnknownKind;
    if(bytes[7U] != 0U)
        return LibraryArtifactDecodeStatus::ReservedNonZero;
    const uint16_t payload_schema = LoadU16(bytes + 8U);
    if(!IsSupportedPayloadSchema(kind, payload_schema))
        return LibraryArtifactDecodeStatus::UnsupportedPayloadSchema;

    const std::size_t identifier_size = LoadU16(bytes + 10U);
    const std::size_t name_size = LoadU16(bytes + 12U);
    const std::size_t author_size = LoadU16(bytes + 14U);
    const std::size_t payload_size = LoadU32(bytes + 16U);
    if(identifier_size > kMaximumLibraryIdentifierBytes
       || name_size > kMaximumLibraryNameBytes
       || author_size > kMaximumLibraryAuthorBytes
       || payload_size != PayloadBytesForSchema(kind, payload_schema))
        return LibraryArtifactDecodeStatus::LengthMismatch;
    const std::size_t expected_size
        = kLibraryHeaderBytes + identifier_size + name_size
          + author_size + payload_size;
    if(expected_size != size)
        return LibraryArtifactDecodeStatus::LengthMismatch;

    std::vector<uint8_t> crc_fixture(bytes, bytes + size);
    const uint32_t expected_crc = LoadU32(bytes + kCrcOffset);
    StoreU32(crc_fixture.data() + kCrcOffset, 0U);
    if(protocol::Crc32(crc_fixture.data(), crc_fixture.size())
       != expected_crc)
        return LibraryArtifactDecodeStatus::CrcMismatch;

    std::size_t offset = kLibraryHeaderBytes;
    LibraryArtifact candidate;
    candidate.kind = kind;
    candidate.identifier.assign(
        reinterpret_cast<const char*>(bytes + offset), identifier_size);
    offset += identifier_size;
    candidate.name.assign(
        reinterpret_cast<const char*>(bytes + offset), name_size);
    offset += name_size;
    candidate.author.assign(
        reinterpret_cast<const char*>(bytes + offset), author_size);
    offset += author_size;
    if(!IsValidIdentifier(candidate.identifier)
       || !IsValidUtf8Text(
           candidate.name, kMaximumLibraryNameBytes, true)
       || !IsValidUtf8Text(
           candidate.author, kMaximumLibraryAuthorBytes, false))
        return LibraryArtifactDecodeStatus::InvalidMetadata;

    const bool decoded
        = kind == LibraryArtifactKind::Patch
              ? protocol::DecodeProgram(
                  bytes + offset, payload_size, &candidate.program)
              : protocol::DecodePerformance(
                  bytes + offset, payload_size, &candidate.performance);
    if(!decoded)
        return LibraryArtifactDecodeStatus::InvalidPayload;
    *output = candidate;
    return LibraryArtifactDecodeStatus::Ok;
}

} // namespace controller
} // namespace variasynth
