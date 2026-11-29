#include "engine/factory_defaults.hpp"
#include "protocol/device_endpoint.hpp"
#include "protocol/state_protocol.hpp"
#include "protocol/sysex_output_buffer.hpp"

#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace
{

namespace protocol = variasynth::protocol;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

protocol::PerformanceState MakePerformance()
{
    protocol::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    performance.stereo_motion.mix           = 0.21f;
    performance.stereo_motion.rate_hz       = 0.73f;
    performance.stereo_motion.depth_seconds = 0.0021f;
    performance.midi_channels[0] = 15U;
    performance.midi_channels[1] = 0U;
    performance.midi_channels[2] = 6U;
    performance.midi_channels[3] = 6U;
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

bool SamePerformance(const protocol::PerformanceState& first,
                     const protocol::PerformanceState& second)
{
    std::array<uint8_t, protocol::kPerformancePayloadBytes> first_bytes = {};
    std::array<uint8_t, protocol::kPerformancePayloadBytes> second_bytes = {};
    return protocol::EncodePerformance(
               first, first_bytes.data(), first_bytes.size())
           && protocol::EncodePerformance(
               second, second_bytes.data(), second_bytes.size())
           && first_bytes == second_bytes;
}

variasynth::Program MakeBoundaryProgram(bool maximum)
{
    auto program = variasynth::MakeRainplateFactoryProgram();
    program.structure_id = maximum ? variasynth::StructureId::Glassine
                                   : variasynth::StructureId::Modaline;
    program.pressure_depth = maximum ? 0.75f : -0.75f;

    auto& modal = program.modaline.parameters;
    modal.aspect           = maximum ? 1.85f : 0.65f;
    modal.rigidity         = maximum ? 0.12f : 0.0f;
    modal.decay_seconds    = maximum ? 6.0f : 0.08f;
    modal.damping_tilt     = maximum ? 1.0f : 0.0f;
    modal.contact_position = maximum ? 0.95f : 0.05f;
    modal.contact_seconds  = maximum ? 0.012f : 0.00025f;
    modal.noise_mix        = maximum ? 1.0f : 0.0f;
    modal.level            = maximum ? 1.0f : 0.0f;
    modal.pan              = maximum ? 1.0f : -1.0f;

    auto& phasine = program.phasine.parameters;
    phasine.distortion         = maximum ? 1.0f : 0.0f;
    phasine.distortion_floor   = maximum ? 1.0f : 0.0f;
    phasine.distortion_seconds = maximum ? 8.0f : 0.002f;
    phasine.resonance          = maximum ? 1.0f : 0.0f;
    phasine.resonance_ratio    = maximum ? 12.0f : 1.0f;
    phasine.attack_seconds     = maximum ? 4.0f : 0.0002f;
    phasine.decay_seconds      = maximum ? 8.0f : 0.002f;
    phasine.sustain_level      = maximum ? 1.0f : 0.0f;
    phasine.release_seconds    = maximum ? 8.0f : 0.002f;
    phasine.level              = maximum ? 1.0f : 0.0f;
    phasine.pan                = maximum ? 1.0f : -1.0f;

    auto& stringline = program.stringline.parameters;
    stringline.decay_seconds   = maximum ? 8.0f : 0.05f;
    stringline.damping         = maximum ? 1.0f : 0.0f;
    stringline.hardness        = maximum ? 1.0f : 0.0f;
    stringline.pickup_position = maximum ? 0.5f : 0.02f;
    stringline.noise_mix       = maximum ? 1.0f : 0.0f;
    stringline.inharmonicity   = maximum ? 1.0f : 0.0f;
    stringline.level           = maximum ? 1.0f : 0.0f;
    stringline.pan             = maximum ? 1.0f : -1.0f;

    auto& glassine = program.glassine.parameters;
    glassine.aspect        = maximum ? 1.85f : 0.65f;
    glassine.rigidity      = maximum ? 0.12f : 0.0f;
    glassine.pressure      = maximum ? 1.0f : 0.0f;
    glassine.speed         = maximum ? 1.0f : 0.0f;
    glassine.contact_point = maximum ? 0.95f : 0.05f;
    glassine.damping_tilt  = maximum ? 1.0f : 0.0f;
    glassine.decay_seconds = maximum ? 6.0f : 0.05f;
    glassine.level         = maximum ? 1.0f : 0.0f;
    glassine.pan           = maximum ? 1.0f : -1.0f;

    auto& filter = program.output_filter;
    filter.cutoff_hz = maximum
                           ? variasynth::dsp::kMaximumOutputFilterCutoffHz
                           : variasynth::dsp::kMinimumOutputFilterCutoffHz;
    filter.resonance       = maximum ? 1.0f : 0.0f;
    filter.contour_octaves = maximum ? 4.0f : -4.0f;
    filter.contour_seconds = maximum ? 4.0f : 0.005f;
    filter.key_tracking_q15 = maximum ? 32767 : -32768;
    filter.response_q7 = variasynth::dsp::kLowpassOutputFilterResponseQ7;
    filter.bypass = maximum;
    return program;
}

void TestCanonicalStateCodec()
{
    static_assert(protocol::kProgramPayloadBytes == 173U,
                  "Program schema size drifted");
    static_assert(protocol::kPerformancePayloadBytes == 708U,
                  "Performance schema size drifted");

    static constexpr uint32_t factory_program_crc32[4] = {
        0xc1300e74UL,
        0xa2454d25UL,
        0xbdebc846UL,
        0xac914f4fUL,
    };
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const auto source = variasynth::MakeFactoryDefaultProgram(part);
        std::array<uint8_t, protocol::kProgramPayloadBytes> bytes = {};
        variasynth::Program decoded;
        Expect(protocol::EncodeProgram(source, bytes.data(), bytes.size()),
               "factory Program must encode");
        Expect(protocol::DecodeProgram(bytes.data(), bytes.size(), &decoded),
               "factory Program must decode");
        Expect(SameProgram(source, decoded),
               "factory Program must round-trip canonically");
        Expect(protocol::Crc32(bytes.data(), bytes.size())
                   == factory_program_crc32[part],
               "factory Program canonical hash must remain stable");
    }

    for(bool maximum : {false, true})
    {
        const auto source = MakeBoundaryProgram(maximum);
        std::array<uint8_t, protocol::kProgramPayloadBytes> bytes = {};
        variasynth::Program decoded;
        Expect(protocol::EncodeProgram(source, bytes.data(), bytes.size())
                   && protocol::DecodeProgram(
                       bytes.data(), bytes.size(), &decoded)
                   && SameProgram(source, decoded),
               "every declared Program boundary must round-trip");
    }

    const auto performance = MakePerformance();
    std::array<uint8_t, protocol::kPerformancePayloadBytes> bytes = {};
    protocol::PerformanceState decoded;
    Expect(protocol::EncodePerformance(
               performance, bytes.data(), bytes.size()),
           "complete Performance must encode");
    Expect(protocol::DecodePerformance(
               bytes.data(), bytes.size(), &decoded),
           "complete Performance must decode");
    Expect(SamePerformance(performance, decoded),
           "complete Performance must round-trip canonically");
    protocol::PerformanceState legacy_decoded;
    Expect(protocol::DecodePerformance(
               bytes.data(),
               protocol::kLegacyPerformancePayloadBytes,
               &legacy_decoded),
           "schema-one Performance payload must migrate");
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(legacy_decoded.midi_channels[part] == part,
               "legacy Performance must acquire the default one-to-one MIDI map");
    }
    Expect(protocol::Crc32(
               reinterpret_cast<const uint8_t*>("123456789"), 9U)
               == 0xcbf43926UL,
           "CRC-32 must match the standard check vector");
    Expect(protocol::PerformanceFingerprint(performance) == 0xb0020e5cUL,
           "canonical Performance fingerprint must remain stable");

    auto invalid_performance = performance;
    invalid_performance.midi_channels[2] = 16U;
    Expect(!protocol::EncodePerformance(
               invalid_performance, bytes.data(), bytes.size()),
           "MIDI receive channels outside 1--16 must fail before encoding");

    std::array<uint8_t, protocol::kProgramPayloadBytes> invalid = {};
    Expect(protocol::EncodeProgram(
               performance.programs[0], invalid.data(), invalid.size()),
           "invalid-input fixture must begin canonical");
    invalid[0] = 0U;
    Expect(!protocol::DecodeProgram(
               invalid.data(), invalid.size(), &decoded.programs[0]),
           "unknown Structure identity must fail");

    protocol::EncodeProgram(
        performance.programs[0], invalid.data(), invalid.size());
    invalid[1] = 0U;
    invalid[2] = 0U;
    invalid[3] = 0U;
    invalid[4] = 0x80U;
    Expect(!protocol::DecodeProgram(
               invalid.data(), invalid.size(), &decoded.programs[0]),
           "negative zero must fail");

    protocol::EncodeProgram(
        performance.programs[0], invalid.data(), invalid.size());
    invalid[1] = 0U;
    invalid[2] = 0U;
    invalid[3] = 0x80U;
    invalid[4] = 0x7fU;
    Expect(!protocol::DecodeProgram(
               invalid.data(), invalid.size(), &decoded.programs[0]),
           "positive infinity must fail");

    protocol::EncodeProgram(
        performance.programs[0], invalid.data(), invalid.size());
    invalid[172] = 2U;
    Expect(!protocol::DecodeProgram(
               invalid.data(), invalid.size(), &decoded.programs[0]),
           "noncanonical boolean must fail");

    auto out_of_range = performance.programs[0];
    out_of_range.modaline.parameters.aspect = 2.0f;
    Expect(!protocol::EncodeProgram(
               out_of_range, invalid.data(), invalid.size()),
           "out-of-domain physical value must fail before encoding");
}

void TestFrameBoundary()
{
    protocol::Frame source;
    Expect(protocol::MakePerformanceStateResponse(
               77U, 9U, MakePerformance(), &source),
           "maximum frame fixture must build");
    protocol::EncodedFrame encoded;
    Expect(protocol::EncodeFrame(source, &encoded)
               && encoded.size == protocol::kMaximumFrameBytes,
           "maximum binary frame must be exactly 736 bytes");
    protocol::Frame decoded;
    Expect(protocol::DecodeFrame(
               encoded.bytes.data(), encoded.size, &decoded)
               == protocol::DecodeStatus::Ok,
           "maximum frame must decode");

    auto changed = encoded;
    changed.bytes[0] ^= 1U;
    Expect(protocol::DecodeFrame(
               changed.bytes.data(), changed.size, &decoded)
               == protocol::DecodeStatus::BadMagic,
           "wrong magic must fail");
    changed = encoded;
    changed.bytes[4] = 2U;
    Expect(protocol::DecodeFrame(
               changed.bytes.data(), changed.size, &decoded)
               == protocol::DecodeStatus::UnsupportedProtocol,
           "future protocol must fail");
    changed = encoded;
    changed.bytes[6] = 0xffU;
    Expect(protocol::DecodeFrame(
               changed.bytes.data(), changed.size, &decoded)
               == protocol::DecodeStatus::UnknownMessage,
           "unknown message must fail");
    changed = encoded;
    changed.bytes[7] = 1U;
    Expect(protocol::DecodeFrame(
               changed.bytes.data(), changed.size, &decoded)
               == protocol::DecodeStatus::ReservedNonZero,
           "future flags must fail closed");
    changed = encoded;
    changed.bytes[12] = 0U;
    changed.bytes[13] = 0U;
    changed.bytes[14] = 0U;
    changed.bytes[15] = 0U;
    Expect(protocol::DecodeFrame(
               changed.bytes.data(), changed.size, &decoded)
               == protocol::DecodeStatus::NonCanonical,
           "zero transaction must fail");
    changed = encoded;
    changed.bytes[20] ^= 1U;
    Expect(protocol::DecodeFrame(
               changed.bytes.data(), changed.size, &decoded)
               == protocol::DecodeStatus::CrcMismatch,
           "payload corruption must fail CRC");
    Expect(protocol::DecodeFrame(
               encoded.bytes.data(), encoded.size - 1U, &decoded)
               == protocol::DecodeStatus::LengthMismatch,
           "truncated payload must fail exact length");

    std::array<uint8_t, protocol::kMaximumFrameBytes + 1U> oversized = {};
    std::memcpy(oversized.data(), encoded.bytes.data(), encoded.size);
    Expect(protocol::DecodeFrame(
               oversized.data(), oversized.size(), &decoded)
               == protocol::DecodeStatus::Oversized,
           "extended maximum frame must fail its bound");

    protocol::Frame discovery;
    protocol::EncodedFrame short_frame;
    Expect(protocol::MakeDiscoverRequest(1U, &discovery)
               && protocol::EncodeFrame(discovery, &short_frame),
           "short frame fixture must build");
    Expect(protocol::DecodeFrame(
               short_frame.bytes.data(), short_frame.size - 1U, &decoded)
               == protocol::DecodeStatus::Truncated,
           "shorter-than-header input must fail as truncated");
}

void TestSysExBoundary()
{
    protocol::Frame source;
    Expect(protocol::MakePerformanceStateResponse(
               91U, 12U, MakePerformance(), &source),
           "SysEx fixture must build");
    protocol::SysExMessage message;
    Expect(protocol::EncodeSysEx(source, &message)
               && message.size == protocol::kMaximumSysExBytes,
           "maximum SysEx message must be exactly 848 bytes");
    for(std::size_t index = 1U; index + 1U < message.size; ++index)
        Expect(message.bytes[index] < 0x80U,
               "every SysEx interior byte must be 7-bit clean");

    protocol::SysExStreamDecoder decoder;
    protocol::Frame completed;
    protocol::StreamResult result = protocol::StreamResult::Ignored;
    for(std::size_t index = 0U; index < message.size; ++index)
    {
        result = decoder.Feed(message.bytes[index], &completed);
        if(index > 4U && index + 1U < message.size)
            Expect(decoder.Feed(0xf8U, &completed)
                       == protocol::StreamResult::InProgress,
                   "real-time bytes must interleave without mutation");
    }
    Expect(result == protocol::StreamResult::Complete
               && completed.transaction_id == source.transaction_id
               && completed.type == source.type,
           "fragmented, real-time-interleaved SysEx must complete");

    decoder.Reset();
    protocol::Frame discovery;
    protocol::SysExMessage short_message;
    Expect(protocol::MakeDiscoverRequest(92U, &discovery)
               && protocol::EncodeSysEx(discovery, &short_message),
           "noncanonical packing fixture must build");
    short_message.bytes[short_message.size - 8U] |= 0x40U;
    for(std::size_t index = 0U; index < short_message.size; ++index)
        result = decoder.Feed(short_message.bytes[index], &completed);
    Expect(result == protocol::StreamResult::Rejected
               && decoder.LastDecodeStatus()
                      == protocol::DecodeStatus::NonCanonical,
           "unused final-group high bits must reject");

    decoder.Reset();
    Expect(decoder.Feed(0xf0U, &completed)
               == protocol::StreamResult::InProgress
               && decoder.Feed(0x7eU, &completed)
                      == protocol::StreamResult::Rejected,
           "foreign SysEx identity must reject");

    decoder.Reset();
    for(std::size_t index = 0U; index < message.size / 2U; ++index)
        decoder.Feed(message.bytes[index], &completed);
    for(std::size_t index = 0U; index < message.size; ++index)
        result = decoder.Feed(message.bytes[index], &completed);
    Expect(result == protocol::StreamResult::Complete,
           "new SysEx start must discard an interrupted predecessor");

    decoder.Reset();
    decoder.Feed(0xf0U, &completed);
    decoder.Feed(protocol::kDevelopmentSysExId, &completed);
    decoder.Feed(protocol::kSysExFamilyFirst, &completed);
    decoder.Feed(protocol::kSysExFamilySecond, &completed);
    decoder.Feed(protocol::kSysExEnvelopeVersion, &completed);
    for(std::size_t binary = 0U;
        binary <= protocol::kMaximumFrameBytes;
        ++binary)
    {
        if(binary % 7U == 0U)
            result = decoder.Feed(0U, &completed);
        if(result == protocol::StreamResult::Rejected)
            break;
        result = decoder.Feed(0U, &completed);
        if(result == protocol::StreamResult::Rejected)
            break;
    }
    Expect(result == protocol::StreamResult::Rejected
               && decoder.LastDecodeStatus()
                      == protocol::DecodeStatus::Oversized,
           "decoded binary overflow must reject at the fixed bound");

    decoder.Reset();
    Expect(decoder.Feed(0xf0U, &completed)
               == protocol::StreamResult::InProgress
               && decoder.Feed(protocol::kDevelopmentSysExId, &completed)
                      == protocol::StreamResult::InProgress
               && decoder.Feed(protocol::kSysExFamilyFirst, &completed)
                      == protocol::StreamResult::InProgress
               && decoder.Feed(protocol::kSysExFamilySecond, &completed)
                      == protocol::StreamResult::InProgress
               && decoder.Feed(protocol::kSysExEnvelopeVersion, &completed)
                      == protocol::StreamResult::InProgress
               && decoder.Feed(0xf7U, &completed)
                      == protocol::StreamResult::Rejected,
           "premature end must reject a partial transfer");
}

void TestSysExOutputBuffer()
{
    protocol::Frame frame;
    Expect(protocol::MakeDiscoverRequest(901U, &frame),
           "output-buffer fixture must create a frame");
    protocol::SysExMessage encoded;
    Expect(protocol::EncodeSysEx(frame, &encoded),
           "output-buffer fixture must create canonical SysEx");

    protocol::SysExOutputBuffer output;
    Expect(!output.Active() && output.Data() == nullptr
               && output.Remaining() == 0U && output.Queue(frame),
           "one fixed SysEx response must queue from idle");
    Expect(output.Active() && output.Remaining() == encoded.size
               && std::memcmp(
                      output.Data(), encoded.bytes.data(), encoded.size)
                      == 0,
           "queued response bytes must exactly match canonical encoding");
    Expect(!output.Queue(frame) && !output.Consume(0U)
               && !output.Consume(encoded.size + 1U),
           "active output must reject overlap and invalid progress");

    const std::size_t first_write = encoded.size / 2U;
    Expect(output.Consume(first_write)
               && output.Remaining() == encoded.size - first_write
               && output.Data()[0] == encoded.bytes[first_write],
           "partial transmit progress must retain the exact suffix");
    Expect(output.Consume(output.Remaining()) && !output.Active()
               && output.Data() == nullptr && output.Remaining() == 0U,
           "complete transmit progress must return buffer to idle");
    output.Reset();
    Expect(!output.Active() && !output.Consume(1U),
           "reset output must remain safely idle");
}

void TestDeviceTransactions()
{
    const auto initial = MakePerformance();
    protocol::DeviceEndpoint endpoint(initial, 40U);
    Expect(endpoint.IsInitialized(), "valid device state must initialize");

    protocol::Frame request;
    protocol::Frame response;
    protocol::Capabilities capabilities;
    Expect(protocol::MakeDiscoverRequest(1U, &request)
               && endpoint.HandleRequest(request, &response)
               && protocol::ParseCapabilitiesResponse(
                   response, &capabilities)
               && capabilities.performance_revision == 40U
               && (capabilities.flags
                   & protocol::kCapabilityPersistentPerformance)
                      == 0U,
           "discovery must report current authority revision");

    protocol::DeviceEndpoint durable_endpoint;
    Expect(durable_endpoint.Init(
               initial,
               40U,
               protocol::kDefaultDeviceCapabilities
                   | protocol::kCapabilityPersistentPerformance)
               && protocol::MakeDiscoverRequest(101U, &request)
               && durable_endpoint.HandleRequest(request, &response)
               && protocol::ParseCapabilitiesResponse(
                   response, &capabilities)
               && (capabilities.flags
                   & protocol::kCapabilityPersistentPerformance)
                      != 0U,
           "durable endpoint must advertise persistent Performance");

    protocol::DeviceEndpoint invalid_capabilities;
    Expect(!invalid_capabilities.Init(initial, 40U, 1UL << 31U)
               && !invalid_capabilities.IsInitialized(),
           "endpoint must reject missing or unknown capability contracts");

    Expect(protocol::MakeQueryRequest(2U,
                                      protocol::ResourceKind::Performance,
                                      0U,
                                      &request)
               && endpoint.HandleRequest(request, &response),
           "complete Performance query must respond");
    protocol::PerformanceTransfer queried;
    Expect(protocol::ParsePerformanceStateResponse(response, &queried)
               && queried.revision == 40U
               && SamePerformance(queried.performance, initial),
           "query must return exact authoritative state");

    auto replacement = variasynth::MakeFrostbowFactoryProgram();
    replacement.glassine.parameters.pressure = 0.81f;
    Expect(protocol::MakeProgramUpdateRequest(
               3U, 1U, 40U, replacement, &request)
               && endpoint.HandleRequest(request, &response),
           "current-revision Program update must respond");
    protocol::Acknowledgement acknowledgement;
    Expect(protocol::ParseAcknowledgement(response, &acknowledgement)
               && acknowledgement.revision == 41U
               && acknowledgement.resource
                      == protocol::ResourceKind::Program
               && endpoint.Revision() == 41U
               && SameProgram(endpoint.State().programs[1], replacement),
           "accepted Program update must replace once and increment once");

    const uint32_t accepted_fingerprint
        = protocol::PerformanceFingerprint(endpoint.State());
    Expect(endpoint.HandleRequest(request, &response),
           "stale duplicate update must receive an error");
    protocol::ErrorResponse error;
    Expect(protocol::ParseErrorResponse(response, &error)
               && error.error == protocol::ErrorCode::RevisionConflict
               && endpoint.Revision() == 41U
               && protocol::PerformanceFingerprint(endpoint.State())
                      == accepted_fingerprint,
           "stale update must not mutate newer state");

    Expect(protocol::MakeProgramUpdateRequest(
               4U, 0U, 41U, initial.programs[0], &request),
           "invalid payload fixture must begin valid");
    request.payload[1] = 1U;
    Expect(endpoint.HandleRequest(request, &response)
               && protocol::ParseErrorResponse(response, &error)
               && error.error == protocol::ErrorCode::InvalidPayload
               && endpoint.Revision() == 41U,
           "reserved Program byte must reject without mutation");

    auto complete_replacement = endpoint.State();
    complete_replacement.stereo_motion.mix = 0.37f;
    Expect(protocol::MakePerformanceUpdateRequest(
               5U, 41U, complete_replacement, &request)
               && endpoint.HandleRequest(request, &response)
               && protocol::ParseAcknowledgement(
                   response, &acknowledgement)
               && acknowledgement.revision == 42U
               && SamePerformance(endpoint.State(), complete_replacement),
           "complete Performance update must commit atomically");

    Expect(protocol::MakeAcknowledgement(
               6U, acknowledgement, &request)
               && endpoint.HandleRequest(request, &response)
               && protocol::ParseErrorResponse(response, &error)
               && error.error == protocol::ErrorCode::UnsupportedMessage
               && endpoint.Revision() == 42U,
           "response message sent to device authority must fail closed");

    // The error just produced, sent back to the device, draws no answer.
    request = response;
    Expect(!endpoint.HandleRequest(request, &response)
               && endpoint.Revision() == 42U,
           "an error frame sent to device authority must draw no reply");

    protocol::ErrorResponse invalid_error;
    invalid_error.failed_type = protocol::MessageType::QueryRequest;
    invalid_error.error = static_cast<protocol::ErrorCode>(0U);
    Expect(!protocol::MakeErrorResponse(7U, invalid_error, &request),
           "encoder must reject unknown error identity");
}

void TestSysExClassification()
{
    // A MIDI forwarder must be able to tell a device reply from a request
    // without decoding it. Every type is checked against the real encoder so
    // the shortcut cannot drift from the wire format.
    for(uint8_t raw = 1U; raw <= 9U; ++raw)
    {
        protocol::Frame frame;
        frame.type           = static_cast<protocol::MessageType>(raw);
        frame.transaction_id = 0x80808080UL | raw;
        protocol::SysExMessage message;
        protocol::MessageType peeked = protocol::MessageType::DiscoverRequest;
        Expect(protocol::EncodeSysEx(frame, &message)
                   && protocol::PeekSysExMessageType(
                       message.bytes.data(), message.size, &peeked)
                   && peeked == frame.type,
               "the peeked type must match the encoded frame");
        const bool reply = raw == 2U || raw == 4U || raw == 5U || raw == 8U
                           || raw == 9U;
        Expect(protocol::IsDeviceReply(peeked) == reply,
               "only responses, acknowledgements and errors are replies");

        protocol::MessageType untouched = protocol::MessageType::QueryRequest;
        Expect(!protocol::PeekSysExMessageType(
                   message.bytes.data(), 12U, &untouched)
                   && untouched == protocol::MessageType::QueryRequest,
               "a message cut before its type must not be classified");
        message.bytes[12] = 0x7fU;
        Expect(!protocol::PeekSysExMessageType(
                   message.bytes.data(), message.size, &untouched),
               "an unknown type must not be classified");
    }

    const uint8_t identity_request[] = {0xf0U, 0x7eU, 0x7fU, 0x06U, 0x01U,
                                        0xf7U, 0U,    0U,    0U,    0U,
                                        0U,    0U,    0U,    0U};
    protocol::MessageType type = protocol::MessageType::DiscoverRequest;
    Expect(!protocol::PeekSysExMessageType(
               identity_request, sizeof(identity_request), &type)
               && !protocol::PeekSysExMessageType(nullptr, 64U, &type)
               && !protocol::PeekSysExMessageType(
                   identity_request, sizeof(identity_request), nullptr),
           "foreign SysEx and null arguments must not be classified");
}

} // namespace

int main()
{
    TestCanonicalStateCodec();
    TestFrameBoundary();
    TestSysExBoundary();
    TestSysExClassification();
    TestSysExOutputBuffer();
    TestDeviceTransactions();
    std::cout << "state_protocol_tests: pass; performance_fingerprint=0x"
              << std::hex
              << protocol::PerformanceFingerprint(MakePerformance())
              << std::dec << '\n';
    return 0;
}
