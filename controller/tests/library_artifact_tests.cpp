#include "engine/factory_defaults.hpp"
#include "library_artifact.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

namespace
{

namespace controller = variasynth::controller;
namespace protocol = variasynth::protocol;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

void StoreU32(uint8_t* bytes, uint32_t value)
{
    for(uint8_t index = 0U; index < 4U; ++index)
    {
        bytes[index] = static_cast<uint8_t>(value & 0xffU);
        value >>= 8U;
    }
}

void RefreshCrc(std::vector<uint8_t>& bytes)
{
    StoreU32(bytes.data() + 20U, 0U);
    StoreU32(bytes.data() + 20U,
             protocol::Crc32(bytes.data(), bytes.size()));
}

protocol::PerformanceState MakeFactoryPerformance()
{
    protocol::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    performance.stereo_motion.mix           = 0.18f;
    performance.stereo_motion.rate_hz       = 0.64f;
    performance.stereo_motion.depth_seconds = 0.0019f;
    return performance;
}

bool SameProgram(const variasynth::Program& first,
                 const variasynth::Program& second)
{
    std::array<uint8_t, protocol::kProgramPayloadBytes> first_bytes = {};
    std::array<uint8_t, protocol::kProgramPayloadBytes> second_bytes = {};
    return protocol::EncodeProgram(
               first, first_bytes.data(), first_bytes.size())
           && protocol::EncodeProgram(
               second, second_bytes.data(), second_bytes.size())
           && first_bytes == second_bytes;
}

void TestPatchRoundTrip()
{
    controller::LibraryArtifact source;
    source.kind = controller::LibraryArtifactKind::Patch;
    source.identifier = "factory.modaline.rainplate";
    source.name = "Rainplate";
    source.author = "Variasynth";
    source.program = variasynth::MakeRainplateFactoryProgram();

    std::vector<uint8_t> first;
    std::vector<uint8_t> second;
    controller::LibraryArtifact decoded;
    Expect(controller::EncodeLibraryArtifact(source, &first)
               && controller::EncodeLibraryArtifact(source, &second)
               && first == second,
           "identical Patch artifacts must encode deterministically");
    Expect(controller::DecodeLibraryArtifact(
               first.data(), first.size(), &decoded)
               == controller::LibraryArtifactDecodeStatus::Ok
               && decoded.kind == source.kind
               && decoded.identifier == source.identifier
               && decoded.name == source.name
               && decoded.author == source.author
               && SameProgram(decoded.program, source.program),
           "Patch artifact must round-trip exact canonical Program state");
}

void TestPerformanceRoundTrip()
{
    controller::LibraryArtifact source;
    source.kind = controller::LibraryArtifactKind::Performance;
    source.identifier = "factory.performance.default";
    source.name = "Factory Performance";
    source.performance = MakeFactoryPerformance();

    std::vector<uint8_t> encoded;
    controller::LibraryArtifact decoded;
    Expect(controller::EncodeLibraryArtifact(source, &encoded)
               && controller::DecodeLibraryArtifact(
                      encoded.data(), encoded.size(), &decoded)
                      == controller::LibraryArtifactDecodeStatus::Ok
               && protocol::PerformanceFingerprint(decoded.performance)
                      == protocol::PerformanceFingerprint(source.performance),
           "Performance artifact must round-trip exact canonical state");
    Expect(encoded.size()
               <= controller::kMaximumLibraryArtifactBytes,
           "largest version-one artifact must remain below its ceiling");
}

void TestMalformedArtifactsFailClosed()
{
    controller::LibraryArtifact source;
    source.kind = controller::LibraryArtifactKind::Patch;
    source.identifier = "user.stringline.test";
    source.name = "Test String";
    source.program = variasynth::MakeTautwireFactoryProgram();
    std::vector<uint8_t> encoded;
    Expect(controller::EncodeLibraryArtifact(source, &encoded),
           "malformed fixtures need one valid encoded Patch");

    controller::LibraryArtifact decoded;
    auto corrupted = encoded;
    corrupted.back() ^= 0x01U;
    Expect(controller::DecodeLibraryArtifact(
               corrupted.data(), corrupted.size(), &decoded)
               == controller::LibraryArtifactDecodeStatus::CrcMismatch,
           "one corrupted payload byte must fail integrity validation");

    Expect(controller::DecodeLibraryArtifact(
               encoded.data(), encoded.size() - 1U, &decoded)
               == controller::LibraryArtifactDecodeStatus::LengthMismatch,
           "truncated complete artifact must fail exact length validation");

    auto future = encoded;
    future[4U] = 2U;
    RefreshCrc(future);
    Expect(controller::DecodeLibraryArtifact(
               future.data(), future.size(), &decoded)
               == controller::LibraryArtifactDecodeStatus::UnsupportedContainerVersion,
           "future container version must reject rather than partially load");

    auto future_payload = encoded;
    future_payload[8U] = 2U;
    RefreshCrc(future_payload);
    Expect(controller::DecodeLibraryArtifact(
               future_payload.data(), future_payload.size(), &decoded)
               == controller::LibraryArtifactDecodeStatus::UnsupportedPayloadSchema,
           "future state schema must reject rather than reinterpret payload");

    auto reserved = encoded;
    reserved[7U] = 1U;
    RefreshCrc(reserved);
    Expect(controller::DecodeLibraryArtifact(
               reserved.data(), reserved.size(), &decoded)
               == controller::LibraryArtifactDecodeStatus::ReservedNonZero,
           "nonzero version-one flags must fail closed");
}

void TestInvalidSourceRejected()
{
    controller::LibraryArtifact source;
    source.kind = controller::LibraryArtifactKind::Patch;
    source.identifier = "../not-a-library-id";
    source.name = "Unsafe";
    source.program = variasynth::MakeRainplateFactoryProgram();
    std::vector<uint8_t> encoded;
    Expect(!controller::EncodeLibraryArtifact(source, &encoded),
           "path-like artifact identity must be rejected");

    source.identifier = "user.safe";
    source.name = "   ";
    Expect(!controller::EncodeLibraryArtifact(source, &encoded),
           "blank Patch name must be rejected");

    source.name = "Broken";
    source.program.structure_id = variasynth::StructureId::Invalid;
    Expect(!controller::EncodeLibraryArtifact(source, &encoded),
           "invalid Program must not enter the library format");
}

} // namespace

int main()
{
    TestPatchRoundTrip();
    TestPerformanceRoundTrip();
    TestMalformedArtifactsFailClosed();
    TestInvalidSourceRejected();
    std::cout << "variasynth_library_artifact_tests: pass\n";
    return 0;
}
