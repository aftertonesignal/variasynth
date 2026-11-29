#include "protocol/state_protocol.hpp"

#include <cmath>
#include <cstring>
#include <limits>

namespace variasynth
{
namespace protocol
{

namespace
{

constexpr uint8_t kFrameMagic[4] = {0x56U, 0x53U, 0x50U, 0x31U};

bool InRange(float value, float minimum, float maximum)
{
    return std::isfinite(value) && value >= minimum && value <= maximum;
}

uint32_t UpdateCrc32(uint32_t crc, uint8_t byte)
{
    crc ^= byte;
    for(uint8_t bit = 0U; bit < 8U; ++bit)
    {
        const uint32_t reflected_polynomial
            = (crc & 1U) != 0U ? 0xedb88320UL : 0U;
        crc = (crc >> 1U) ^ reflected_polynomial;
    }
    return crc;
}

class Writer
{
  public:
    Writer(uint8_t* output, std::size_t capacity)
        : output_(output), capacity_(capacity), valid_(output != nullptr)
    {
    }

    bool PutU8(uint8_t value)
    {
        if(!Reserve(1U))
            return false;
        output_[position_++] = value;
        return true;
    }

    bool PutU16(uint16_t value)
    {
        return PutU8(static_cast<uint8_t>(value & 0xffU))
               && PutU8(static_cast<uint8_t>((value >> 8U) & 0xffU));
    }

    bool PutI16(int16_t value)
    {
        return PutU16(static_cast<uint16_t>(value));
    }

    bool PutU32(uint32_t value)
    {
        for(uint8_t byte = 0U; byte < 4U; ++byte)
        {
            if(!PutU8(static_cast<uint8_t>(value & 0xffU)))
                return false;
            value >>= 8U;
        }
        return true;
    }

    bool PutU64(uint64_t value)
    {
        for(uint8_t byte = 0U; byte < 8U; ++byte)
        {
            if(!PutU8(static_cast<uint8_t>(value & 0xffU)))
                return false;
            value >>= 8U;
        }
        return true;
    }

    bool PutFloat(float value)
    {
        if(!std::isfinite(value))
            return false;
        uint32_t bits = 0U;
        if(value != 0.0f)
            std::memcpy(&bits, &value, sizeof(bits));
        return PutU32(bits);
    }

    bool PutBool(bool value)
    {
        return PutU8(value ? 1U : 0U);
    }

    bool Valid() const { return valid_; }
    std::size_t Position() const { return position_; }

  private:
    bool Reserve(std::size_t size)
    {
        if(!valid_ || size > capacity_ - position_)
        {
            valid_ = false;
            return false;
        }
        return true;
    }

    uint8_t*    output_   = nullptr;
    std::size_t capacity_ = 0U;
    std::size_t position_ = 0U;
    bool        valid_    = false;
};

class Reader
{
  public:
    Reader(const uint8_t* bytes, std::size_t size)
        : bytes_(bytes), size_(size), valid_(bytes != nullptr || size == 0U)
    {
    }

    bool GetU8(uint8_t& value)
    {
        if(!Reserve(1U))
            return false;
        value = bytes_[position_++];
        return true;
    }

    bool GetU16(uint16_t& value)
    {
        uint8_t low = 0U;
        uint8_t high = 0U;
        if(!GetU8(low) || !GetU8(high))
            return false;
        value = static_cast<uint16_t>(low)
                | static_cast<uint16_t>(
                      static_cast<uint16_t>(high) << 8U);
        return true;
    }

    bool GetI16(int16_t& value)
    {
        uint16_t raw = 0U;
        if(!GetU16(raw))
            return false;
        const int32_t signed_value
            = raw <= 0x7fffU
                  ? static_cast<int32_t>(raw)
                  : static_cast<int32_t>(raw) - 0x10000L;
        value = static_cast<int16_t>(signed_value);
        return true;
    }

    bool GetU32(uint32_t& value)
    {
        value = 0U;
        for(uint8_t byte = 0U; byte < 4U; ++byte)
        {
            uint8_t next = 0U;
            if(!GetU8(next))
                return false;
            value |= static_cast<uint32_t>(next) << (byte * 8U);
        }
        return true;
    }

    bool GetU64(uint64_t& value)
    {
        value = 0U;
        for(uint8_t byte = 0U; byte < 8U; ++byte)
        {
            uint8_t next = 0U;
            if(!GetU8(next))
                return false;
            value |= static_cast<uint64_t>(next) << (byte * 8U);
        }
        return true;
    }

    bool GetFloat(float& value)
    {
        uint32_t bits = 0U;
        if(!GetU32(bits) || bits == 0x80000000UL)
            return false;
        std::memcpy(&value, &bits, sizeof(value));
        return std::isfinite(value);
    }

    bool GetI8(int8_t& value)
    {
        uint8_t raw = 0U;
        if(!GetU8(raw))
            return false;
        const int16_t signed_value
            = raw <= 0x7fU
                  ? static_cast<int16_t>(raw)
                  : static_cast<int16_t>(raw) - 0x100;
        value = static_cast<int8_t>(signed_value);
        return true;
    }

    bool GetBool(bool& value)
    {
        uint8_t raw = 0U;
        if(!GetU8(raw) || raw > 1U)
            return false;
        value = raw != 0U;
        return true;
    }

    bool Finished() const { return valid_ && position_ == size_; }
    std::size_t Position() const { return position_; }

  private:
    bool Reserve(std::size_t size)
    {
        if(!valid_ || size > size_ - position_)
        {
            valid_ = false;
            return false;
        }
        return true;
    }

    const uint8_t* bytes_ = nullptr;
    std::size_t    size_ = 0U;
    std::size_t    position_ = 0U;
    bool           valid_ = false;
};

bool PutModaline(Writer& writer, const ModalineParameters& parameters)
{
    return writer.PutFloat(parameters.aspect)
           && writer.PutFloat(parameters.rigidity)
           && writer.PutFloat(parameters.decay_seconds)
           && writer.PutFloat(parameters.damping_tilt)
           && writer.PutFloat(parameters.contact_position)
           && writer.PutFloat(parameters.contact_seconds)
           && writer.PutFloat(parameters.noise_mix)
           && writer.PutFloat(parameters.level)
           && writer.PutFloat(parameters.pan);
}

bool GetModaline(Reader& reader, ModalineParameters& parameters)
{
    return reader.GetFloat(parameters.aspect)
           && reader.GetFloat(parameters.rigidity)
           && reader.GetFloat(parameters.decay_seconds)
           && reader.GetFloat(parameters.damping_tilt)
           && reader.GetFloat(parameters.contact_position)
           && reader.GetFloat(parameters.contact_seconds)
           && reader.GetFloat(parameters.noise_mix)
           && reader.GetFloat(parameters.level)
           && reader.GetFloat(parameters.pan);
}

bool PutPhasine(Writer& writer, const PhasineParameters& parameters)
{
    return writer.PutFloat(parameters.distortion)
           && writer.PutFloat(parameters.distortion_floor)
           && writer.PutFloat(parameters.distortion_seconds)
           && writer.PutFloat(parameters.resonance)
           && writer.PutFloat(parameters.resonance_ratio)
           && writer.PutFloat(parameters.attack_seconds)
           && writer.PutFloat(parameters.decay_seconds)
           && writer.PutFloat(parameters.sustain_level)
           && writer.PutFloat(parameters.release_seconds)
           && writer.PutFloat(parameters.level)
           && writer.PutFloat(parameters.pan);
}

bool GetPhasine(Reader& reader, PhasineParameters& parameters)
{
    return reader.GetFloat(parameters.distortion)
           && reader.GetFloat(parameters.distortion_floor)
           && reader.GetFloat(parameters.distortion_seconds)
           && reader.GetFloat(parameters.resonance)
           && reader.GetFloat(parameters.resonance_ratio)
           && reader.GetFloat(parameters.attack_seconds)
           && reader.GetFloat(parameters.decay_seconds)
           && reader.GetFloat(parameters.sustain_level)
           && reader.GetFloat(parameters.release_seconds)
           && reader.GetFloat(parameters.level)
           && reader.GetFloat(parameters.pan);
}

bool PutStringline(Writer& writer, const StringlineParameters& parameters)
{
    return writer.PutFloat(parameters.decay_seconds)
           && writer.PutFloat(parameters.damping)
           && writer.PutFloat(parameters.hardness)
           && writer.PutFloat(parameters.pickup_position)
           && writer.PutFloat(parameters.noise_mix)
           && writer.PutFloat(parameters.inharmonicity)
           && writer.PutFloat(parameters.level)
           && writer.PutFloat(parameters.pan);
}

bool GetStringline(Reader& reader, StringlineParameters& parameters)
{
    return reader.GetFloat(parameters.decay_seconds)
           && reader.GetFloat(parameters.damping)
           && reader.GetFloat(parameters.hardness)
           && reader.GetFloat(parameters.pickup_position)
           && reader.GetFloat(parameters.noise_mix)
           && reader.GetFloat(parameters.inharmonicity)
           && reader.GetFloat(parameters.level)
           && reader.GetFloat(parameters.pan);
}

bool PutGlassine(Writer& writer, const GlassineParameters& parameters)
{
    return writer.PutFloat(parameters.aspect)
           && writer.PutFloat(parameters.rigidity)
           && writer.PutFloat(parameters.pressure)
           && writer.PutFloat(parameters.speed)
           && writer.PutFloat(parameters.contact_point)
           && writer.PutFloat(parameters.damping_tilt)
           && writer.PutFloat(parameters.decay_seconds)
           && writer.PutFloat(parameters.level)
           && writer.PutFloat(parameters.pan);
}

bool GetGlassine(Reader& reader, GlassineParameters& parameters)
{
    return reader.GetFloat(parameters.aspect)
           && reader.GetFloat(parameters.rigidity)
           && reader.GetFloat(parameters.pressure)
           && reader.GetFloat(parameters.speed)
           && reader.GetFloat(parameters.contact_point)
           && reader.GetFloat(parameters.damping_tilt)
           && reader.GetFloat(parameters.decay_seconds)
           && reader.GetFloat(parameters.level)
           && reader.GetFloat(parameters.pan);
}

bool InitializeFrame(MessageType type,
                     uint16_t    schema_version,
                     uint32_t    transaction_id,
                     Frame*      output)
{
    if(output == nullptr || transaction_id == 0U
       || !IsKnownMessageType(type))
        return false;
    *output = {};
    output->type           = type;
    output->schema_version = schema_version;
    output->transaction_id = transaction_id;
    return true;
}

uint32_t ComputeFrameCrc(const uint8_t* bytes, std::size_t size)
{
    if(bytes == nullptr || size < kFrameHeaderBytes)
        return 0U;
    uint32_t crc = 0xffffffffUL;
    for(std::size_t index = 4U; index < 16U; ++index)
        crc = UpdateCrc32(crc, bytes[index]);
    for(std::size_t index = kFrameHeaderBytes; index < size; ++index)
        crc = UpdateCrc32(crc, bytes[index]);
    return crc ^ 0xffffffffUL;
}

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

bool IsKnownResource(ResourceKind resource)
{
    return resource == ResourceKind::Program
           || resource == ResourceKind::Performance;
}

bool IsUpdateType(MessageType type)
{
    return type == MessageType::ProgramUpdateRequest
           || type == MessageType::PerformanceUpdateRequest;
}

bool IsKnownErrorCode(ErrorCode error)
{
    return error >= ErrorCode::UnsupportedSchema
           && error <= ErrorCode::Internal;
}

bool MakeProgramTransfer(MessageType    type,
                         uint32_t       transaction_id,
                         uint8_t        part,
                         uint64_t       revision,
                         const Program& program,
                         Frame*         output)
{
    if(part >= 4U || !IsValidProtocolProgram(program)
       || !InitializeFrame(
           type, kProgramSchemaVersion, transaction_id, output))
        return false;
    Writer writer(output->payload.data(), output->payload.size());
    if(!writer.PutU8(part) || !writer.PutU8(0U)
       || !writer.PutU8(0U) || !writer.PutU8(0U)
       || !writer.PutU64(revision)
       || !EncodeProgram(program,
                         output->payload.data() + writer.Position(),
                         output->payload.size() - writer.Position()))
        return false;
    output->payload_size = writer.Position() + kProgramPayloadBytes;
    return output->payload_size == 185U;
}

bool ParseProgramTransfer(const Frame& frame,
                          MessageType expected_type,
                          ProgramTransfer* output)
{
    if(output == nullptr || frame.type != expected_type
       || frame.schema_version != kProgramSchemaVersion
       || frame.transaction_id == 0U || frame.payload_size != 185U)
        return false;
    Reader reader(frame.payload.data(), frame.payload_size);
    ProgramTransfer candidate;
    uint8_t reserved[3] = {};
    if(!reader.GetU8(candidate.part)
       || !reader.GetU8(reserved[0])
       || !reader.GetU8(reserved[1])
       || !reader.GetU8(reserved[2])
       || candidate.part >= 4U || reserved[0] != 0U
       || reserved[1] != 0U || reserved[2] != 0U
       || !reader.GetU64(candidate.revision)
       || !DecodeProgram(frame.payload.data() + reader.Position(),
                         kProgramPayloadBytes,
                         &candidate.program))
        return false;
    *output = candidate;
    return true;
}

bool MakePerformanceTransfer(MessageType             type,
                             uint32_t                transaction_id,
                             uint64_t                revision,
                             const PerformanceState& performance,
                             Frame*                  output)
{
    if(!IsValidPerformanceState(performance)
       || !InitializeFrame(
           type, kPerformanceSchemaVersion, transaction_id, output))
        return false;
    Writer writer(output->payload.data(), output->payload.size());
    if(!writer.PutU64(revision)
       || !EncodePerformance(
           performance,
           output->payload.data() + writer.Position(),
           output->payload.size() - writer.Position()))
        return false;
    output->payload_size = writer.Position() + kPerformancePayloadBytes;
    return output->payload_size == kMaximumPayloadBytes;
}

bool ParsePerformanceTransfer(const Frame& frame,
                              MessageType expected_type,
                              PerformanceTransfer* output)
{
    if(output == nullptr || frame.type != expected_type
       || frame.schema_version != kPerformanceSchemaVersion
       || frame.transaction_id == 0U
       || frame.payload_size != kMaximumPayloadBytes)
        return false;
    Reader reader(frame.payload.data(), frame.payload_size);
    PerformanceTransfer candidate;
    if(!reader.GetU64(candidate.revision)
       || !DecodePerformance(
           frame.payload.data() + reader.Position(),
           kPerformancePayloadBytes,
           &candidate.performance))
        return false;
    *output = candidate;
    return true;
}

} // namespace

bool IsKnownMessageType(MessageType type)
{
    switch(type)
    {
        case MessageType::DiscoverRequest:
        case MessageType::CapabilitiesResponse:
        case MessageType::QueryRequest:
        case MessageType::ProgramStateResponse:
        case MessageType::PerformanceStateResponse:
        case MessageType::ProgramUpdateRequest:
        case MessageType::PerformanceUpdateRequest:
        case MessageType::Acknowledgement:
        case MessageType::ErrorResponse: return true;
    }
    return false;
}

bool IsValidProtocolProgram(const Program& program)
{
    const auto& modaline   = program.modaline.parameters;
    const auto& phasine    = program.phasine.parameters;
    const auto& stringline = program.stringline.parameters;
    const auto& glassine   = program.glassine.parameters;
    const auto& filter     = program.output_filter;

    return IsKnownStructureId(program.structure_id)
           && InRange(program.pressure_depth, -0.75f, 0.75f)
           && InRange(modaline.aspect, 0.65f, 1.85f)
           && InRange(modaline.rigidity, 0.0f, 0.12f)
           && InRange(modaline.decay_seconds, 0.08f, 6.0f)
           && InRange(modaline.damping_tilt, 0.0f, 1.0f)
           && InRange(modaline.contact_position, 0.05f, 0.95f)
           && InRange(modaline.contact_seconds, 0.00025f, 0.012f)
           && InRange(modaline.noise_mix, 0.0f, 1.0f)
           && InRange(modaline.level, 0.0f, 1.0f)
           && InRange(modaline.pan, -1.0f, 1.0f)
           && InRange(phasine.distortion, 0.0f, 1.0f)
           && InRange(phasine.distortion_floor, 0.0f, 1.0f)
           && InRange(phasine.distortion_seconds, 0.002f, 8.0f)
           && InRange(phasine.resonance, 0.0f, 1.0f)
           && InRange(phasine.resonance_ratio, 1.0f, 12.0f)
           && InRange(phasine.attack_seconds, 0.0002f, 4.0f)
           && InRange(phasine.decay_seconds, 0.002f, 8.0f)
           && InRange(phasine.sustain_level, 0.0f, 1.0f)
           && InRange(phasine.release_seconds, 0.002f, 8.0f)
           && InRange(phasine.level, 0.0f, 1.0f)
           && InRange(phasine.pan, -1.0f, 1.0f)
           && InRange(stringline.decay_seconds, 0.05f, 8.0f)
           && InRange(stringline.damping, 0.0f, 1.0f)
           && InRange(stringline.hardness, 0.0f, 1.0f)
           && InRange(stringline.pickup_position, 0.02f, 0.5f)
           && InRange(stringline.noise_mix, 0.0f, 1.0f)
           && InRange(stringline.inharmonicity, 0.0f, 1.0f)
           && InRange(stringline.level, 0.0f, 1.0f)
           && InRange(stringline.pan, -1.0f, 1.0f)
           && InRange(glassine.aspect, 0.65f, 1.85f)
           && InRange(glassine.rigidity, 0.0f, 0.12f)
           && InRange(glassine.pressure, 0.0f, 1.0f)
           && InRange(glassine.speed, 0.0f, 1.0f)
           && InRange(glassine.contact_point, 0.05f, 0.95f)
           && InRange(glassine.damping_tilt, 0.0f, 1.0f)
           && InRange(glassine.decay_seconds, 0.05f, 6.0f)
           && InRange(glassine.level, 0.0f, 1.0f)
           && InRange(glassine.pan, -1.0f, 1.0f)
           && InRange(filter.cutoff_hz,
                      dsp::kMinimumOutputFilterCutoffHz,
                      dsp::kMaximumOutputFilterCutoffHz)
           && InRange(filter.resonance, 0.0f, 1.0f)
           && InRange(filter.contour_octaves, -4.0f, 4.0f)
           && InRange(filter.contour_seconds, 0.005f, 4.0f)
           && dsp::IsValidOutputFilterResponse(filter.response_q7);
}

bool IsValidPerformanceState(const PerformanceState& performance)
{
    if(!IsValidMidiChannelMap(performance.midi_channels))
        return false;
    for(const auto& program : performance.programs)
    {
        if(!IsValidProtocolProgram(program))
            return false;
    }
    return InRange(performance.stereo_motion.mix, 0.0f, 0.5f)
           && InRange(performance.stereo_motion.rate_hz, 0.05f, 2.0f)
           && InRange(performance.stereo_motion.depth_seconds,
                      0.0f,
                      0.003f);
}

uint32_t Crc32(const uint8_t* bytes, std::size_t size)
{
    if(bytes == nullptr && size != 0U)
        return 0U;
    uint32_t crc = 0xffffffffUL;
    for(std::size_t index = 0U; index < size; ++index)
        crc = UpdateCrc32(crc, bytes[index]);
    return crc ^ 0xffffffffUL;
}

uint32_t PerformanceFingerprint(const PerformanceState& performance)
{
    std::array<uint8_t, kPerformancePayloadBytes> bytes = {};
    if(!EncodePerformance(performance, bytes.data(), bytes.size()))
        return 0U;
    return Crc32(bytes.data(), bytes.size());
}

bool EncodeProgram(const Program& program,
                   uint8_t*       output,
                   std::size_t    capacity)
{
    if(output == nullptr || capacity < kProgramPayloadBytes
       || !IsValidProtocolProgram(program))
        return false;
    Writer writer(output, kProgramPayloadBytes);
    const auto& filter = program.output_filter;
    return writer.PutU8(static_cast<uint8_t>(program.structure_id))
           && writer.PutFloat(program.pressure_depth)
           && PutModaline(writer, program.modaline.parameters)
           && PutPhasine(writer, program.phasine.parameters)
           && PutStringline(writer, program.stringline.parameters)
           && PutGlassine(writer, program.glassine.parameters)
           && writer.PutFloat(filter.cutoff_hz)
           && writer.PutFloat(filter.resonance)
           && writer.PutFloat(filter.contour_octaves)
           && writer.PutFloat(filter.contour_seconds)
           && writer.PutI16(filter.key_tracking_q15)
           && writer.PutU8(static_cast<uint8_t>(filter.response_q7))
           && writer.PutBool(filter.bypass)
           && writer.Valid()
           && writer.Position() == kProgramPayloadBytes;
}

bool DecodeProgram(const uint8_t* bytes,
                   std::size_t    size,
                   Program*       output)
{
    if(bytes == nullptr || output == nullptr
       || size != kProgramPayloadBytes)
        return false;
    Reader reader(bytes, size);
    Program candidate;
    uint8_t structure = 0U;
    int8_t response = 0;
    if(!reader.GetU8(structure)
       || !reader.GetFloat(candidate.pressure_depth)
       || !GetModaline(reader, candidate.modaline.parameters)
       || !GetPhasine(reader, candidate.phasine.parameters)
       || !GetStringline(reader, candidate.stringline.parameters)
       || !GetGlassine(reader, candidate.glassine.parameters)
       || !reader.GetFloat(candidate.output_filter.cutoff_hz)
       || !reader.GetFloat(candidate.output_filter.resonance)
       || !reader.GetFloat(candidate.output_filter.contour_octaves)
       || !reader.GetFloat(candidate.output_filter.contour_seconds)
       || !reader.GetI16(candidate.output_filter.key_tracking_q15)
       || !reader.GetI8(response)
       || !reader.GetBool(candidate.output_filter.bypass)
       || !reader.Finished())
        return false;
    candidate.structure_id = static_cast<StructureId>(structure);
    candidate.output_filter.response_q7 = response;
    if(!IsValidProtocolProgram(candidate))
        return false;
    *output = candidate;
    return true;
}

bool EncodePerformance(const PerformanceState& performance,
                       uint8_t*                output,
                       std::size_t             capacity)
{
    if(output == nullptr || capacity < kPerformancePayloadBytes
       || !IsValidPerformanceState(performance))
        return false;
    std::size_t offset = 0U;
    for(const auto& program : performance.programs)
    {
        if(!EncodeProgram(
               program, output + offset, capacity - offset))
            return false;
        offset += kProgramPayloadBytes;
    }
    Writer writer(output + offset, capacity - offset);
    return writer.PutFloat(performance.stereo_motion.mix)
           && writer.PutFloat(performance.stereo_motion.rate_hz)
           && writer.PutFloat(performance.stereo_motion.depth_seconds)
           && writer.PutU8(performance.midi_channels[0])
           && writer.PutU8(performance.midi_channels[1])
           && writer.PutU8(performance.midi_channels[2])
           && writer.PutU8(performance.midi_channels[3])
           && writer.Valid()
           && offset + writer.Position() == kPerformancePayloadBytes;
}

bool DecodePerformance(const uint8_t* bytes,
                       std::size_t    size,
                       PerformanceState* output)
{
    if(bytes == nullptr || output == nullptr
       || (size != kPerformancePayloadBytes
           && size != kLegacyPerformancePayloadBytes))
        return false;
    PerformanceState candidate;
    std::size_t offset = 0U;
    for(auto& program : candidate.programs)
    {
        if(!DecodeProgram(
               bytes + offset, kProgramPayloadBytes, &program))
            return false;
        offset += kProgramPayloadBytes;
    }
    Reader reader(bytes + offset, size - offset);
    if(!reader.GetFloat(candidate.stereo_motion.mix)
       || !reader.GetFloat(candidate.stereo_motion.rate_hz)
       || !reader.GetFloat(candidate.stereo_motion.depth_seconds))
        return false;
    if(size == kPerformancePayloadBytes)
    {
        for(uint8_t part = 0U; part < 4U; ++part)
        {
            if(!reader.GetU8(candidate.midi_channels[part]))
                return false;
        }
    }
    else
    {
        for(uint8_t part = 0U; part < 4U; ++part)
            candidate.midi_channels[part]
                = DefaultMidiChannelForPart(part);
    }
    if(!reader.Finished() || !IsValidPerformanceState(candidate))
        return false;
    *output = candidate;
    return true;
}

bool EncodeFrame(const Frame& frame, EncodedFrame* output)
{
    if(output == nullptr || !IsKnownMessageType(frame.type)
       || frame.transaction_id == 0U
       || frame.payload_size > kMaximumPayloadBytes)
        return false;
    EncodedFrame candidate;
    candidate.size = kFrameHeaderBytes + frame.payload_size;
    std::memcpy(candidate.bytes.data(), kFrameMagic, sizeof(kFrameMagic));
    candidate.bytes[4] = kProtocolMajor;
    candidate.bytes[5] = kProtocolMinor;
    candidate.bytes[6] = static_cast<uint8_t>(frame.type);
    candidate.bytes[7] = 0U;
    StoreU16(candidate.bytes.data() + 8U, frame.schema_version);
    StoreU16(candidate.bytes.data() + 10U,
             static_cast<uint16_t>(frame.payload_size));
    StoreU32(candidate.bytes.data() + 12U, frame.transaction_id);
    StoreU32(candidate.bytes.data() + 16U, 0U);
    if(frame.payload_size != 0U)
    {
        std::memcpy(candidate.bytes.data() + kFrameHeaderBytes,
                    frame.payload.data(),
                    frame.payload_size);
    }
    StoreU32(candidate.bytes.data() + 16U,
             ComputeFrameCrc(candidate.bytes.data(), candidate.size));
    *output = candidate;
    return true;
}

DecodeStatus DecodeFrame(const uint8_t* bytes,
                         std::size_t    size,
                         Frame*         output)
{
    if(bytes == nullptr || output == nullptr)
        return DecodeStatus::InvalidArgument;
    if(size < kFrameHeaderBytes)
        return DecodeStatus::Truncated;
    if(size > kMaximumFrameBytes)
        return DecodeStatus::Oversized;
    if(std::memcmp(bytes, kFrameMagic, sizeof(kFrameMagic)) != 0)
        return DecodeStatus::BadMagic;
    if(bytes[4] != kProtocolMajor || bytes[5] != kProtocolMinor)
        return DecodeStatus::UnsupportedProtocol;

    const MessageType type = static_cast<MessageType>(bytes[6]);
    if(!IsKnownMessageType(type))
        return DecodeStatus::UnknownMessage;
    if(bytes[7] != 0U)
        return DecodeStatus::ReservedNonZero;

    const std::size_t payload_size = LoadU16(bytes + 10U);
    if(payload_size > kMaximumPayloadBytes)
        return DecodeStatus::Oversized;
    if(kFrameHeaderBytes + payload_size != size)
        return DecodeStatus::LengthMismatch;
    const uint32_t transaction_id = LoadU32(bytes + 12U);
    if(transaction_id == 0U)
        return DecodeStatus::NonCanonical;
    if(LoadU32(bytes + 16U) != ComputeFrameCrc(bytes, size))
        return DecodeStatus::CrcMismatch;

    Frame candidate;
    candidate.type           = type;
    candidate.schema_version = LoadU16(bytes + 8U);
    candidate.transaction_id = transaction_id;
    candidate.payload_size   = payload_size;
    if(payload_size != 0U)
    {
        std::memcpy(candidate.payload.data(),
                    bytes + kFrameHeaderBytes,
                    payload_size);
    }
    *output = candidate;
    return DecodeStatus::Ok;
}

bool EncodeSysEx(const Frame& frame, SysExMessage* output)
{
    if(output == nullptr)
        return false;
    EncodedFrame encoded;
    if(!EncodeFrame(frame, &encoded))
        return false;

    SysExMessage candidate;
    std::size_t destination = 0U;
    candidate.bytes[destination++] = 0xf0U;
    candidate.bytes[destination++] = kDevelopmentSysExId;
    candidate.bytes[destination++] = kSysExFamilyFirst;
    candidate.bytes[destination++] = kSysExFamilySecond;
    candidate.bytes[destination++] = kSysExEnvelopeVersion;

    std::size_t source = 0U;
    while(source < encoded.size)
    {
        const std::size_t count
            = (encoded.size - source) > 7U
                  ? 7U
                  : encoded.size - source;
        if(destination + 1U + count >= candidate.bytes.size())
            return false;
        const std::size_t prefix_index = destination++;
        uint8_t prefix = 0U;
        for(std::size_t index = 0U; index < count; ++index)
        {
            const uint8_t byte = encoded.bytes[source++];
            prefix |= static_cast<uint8_t>(
                ((byte >> 7U) & 1U) << index);
            candidate.bytes[destination++] = byte & 0x7fU;
        }
        candidate.bytes[prefix_index] = prefix;
    }
    candidate.bytes[destination++] = 0xf7U;
    candidate.size = destination;
    *output = candidate;
    return true;
}

bool PeekSysExMessageType(const uint8_t* bytes,
                          std::size_t    size,
                          MessageType*   output)
{
    // The envelope is five bytes, then groups of one high-bit prefix and up
    // to seven payload bytes. The type is frame byte 6, the last byte of the
    // first group, so its high bit is prefix bit 6.
    static constexpr std::size_t kPrefixIndex = 5U;
    static constexpr std::size_t kTypeIndex   = kPrefixIndex + 1U + 6U;
    if(bytes == nullptr || output == nullptr || size <= kTypeIndex
       || bytes[0] != 0xf0U || bytes[1] != kDevelopmentSysExId
       || bytes[2] != kSysExFamilyFirst || bytes[3] != kSysExFamilySecond
       || bytes[4] != kSysExEnvelopeVersion)
        return false;
    const MessageType type = static_cast<MessageType>(
        (bytes[kTypeIndex] & 0x7fU)
        | (((bytes[kPrefixIndex] >> 6U) & 1U) << 7U));
    if(!IsKnownMessageType(type))
        return false;
    *output = type;
    return true;
}

bool IsDeviceReply(MessageType type)
{
    switch(type)
    {
        case MessageType::CapabilitiesResponse:
        case MessageType::ProgramStateResponse:
        case MessageType::PerformanceStateResponse:
        case MessageType::Acknowledgement:
        case MessageType::ErrorResponse: return true;
        case MessageType::DiscoverRequest:
        case MessageType::QueryRequest:
        case MessageType::ProgramUpdateRequest:
        case MessageType::PerformanceUpdateRequest: return false;
    }
    return false;
}

bool MakeDiscoverRequest(uint32_t transaction_id, Frame* output)
{
    return InitializeFrame(
        MessageType::DiscoverRequest, 0U, transaction_id, output);
}

bool MakeCapabilitiesResponse(uint32_t            transaction_id,
                              const Capabilities& capabilities,
                              Frame*              output)
{
    if(capabilities.part_count == 0U
       || capabilities.voice_count == 0U
       || capabilities.structure_mask == 0U
       || capabilities.maximum_frame_bytes < kFrameHeaderBytes
       || capabilities.maximum_frame_bytes > kMaximumFrameBytes
       || capabilities.program_schema_version == 0U
       || capabilities.performance_schema_version == 0U
       || !InitializeFrame(MessageType::CapabilitiesResponse,
                           0U,
                           transaction_id,
                           output))
        return false;
    Writer writer(output->payload.data(), output->payload.size());
    if(!writer.PutU8(capabilities.part_count)
       || !writer.PutU8(capabilities.voice_count)
       || !writer.PutU8(capabilities.structure_mask)
       || !writer.PutU8(0U)
       || !writer.PutU32(capabilities.flags)
       || !writer.PutU16(capabilities.maximum_frame_bytes)
       || !writer.PutU16(capabilities.program_schema_version)
       || !writer.PutU16(capabilities.performance_schema_version)
       || !writer.PutU16(0U)
       || !writer.PutU64(capabilities.performance_revision))
        return false;
    output->payload_size = writer.Position();
    return output->payload_size == 24U;
}

bool ParseCapabilitiesResponse(const Frame& frame,
                               Capabilities* output)
{
    if(output == nullptr
       || frame.type != MessageType::CapabilitiesResponse
       || frame.schema_version != 0U || frame.transaction_id == 0U
       || frame.payload_size != 24U)
        return false;
    Reader reader(frame.payload.data(), frame.payload_size);
    Capabilities candidate;
    uint8_t reserved_byte = 0U;
    uint16_t reserved_word = 0U;
    if(!reader.GetU8(candidate.part_count)
       || !reader.GetU8(candidate.voice_count)
       || !reader.GetU8(candidate.structure_mask)
       || !reader.GetU8(reserved_byte)
       || !reader.GetU32(candidate.flags)
       || !reader.GetU16(candidate.maximum_frame_bytes)
       || !reader.GetU16(candidate.program_schema_version)
       || !reader.GetU16(candidate.performance_schema_version)
       || !reader.GetU16(reserved_word)
       || !reader.GetU64(candidate.performance_revision)
       || !reader.Finished() || reserved_byte != 0U
       || reserved_word != 0U || candidate.part_count == 0U
       || candidate.voice_count == 0U
       || candidate.structure_mask == 0U
       || candidate.maximum_frame_bytes < kFrameHeaderBytes
       || candidate.maximum_frame_bytes > kMaximumFrameBytes
       || candidate.program_schema_version == 0U
       || candidate.performance_schema_version == 0U)
        return false;
    *output = candidate;
    return true;
}

bool MakeQueryRequest(uint32_t     transaction_id,
                      ResourceKind resource,
                      uint8_t      part,
                      Frame*       output)
{
    if(!IsKnownResource(resource)
       || (resource == ResourceKind::Program && part >= 4U)
       || (resource == ResourceKind::Performance && part != 0U)
       || !InitializeFrame(
           MessageType::QueryRequest, 0U, transaction_id, output))
        return false;
    Writer writer(output->payload.data(), output->payload.size());
    if(!writer.PutU8(static_cast<uint8_t>(resource))
       || !writer.PutU8(part) || !writer.PutU16(0U))
        return false;
    output->payload_size = writer.Position();
    return output->payload_size == 4U;
}

bool ParseQueryRequest(const Frame& frame, Query* output)
{
    if(output == nullptr || frame.type != MessageType::QueryRequest
       || frame.schema_version != 0U || frame.transaction_id == 0U
       || frame.payload_size != 4U)
        return false;
    Reader reader(frame.payload.data(), frame.payload_size);
    Query candidate;
    uint8_t resource = 0U;
    uint16_t reserved = 0U;
    if(!reader.GetU8(resource) || !reader.GetU8(candidate.part)
       || !reader.GetU16(reserved) || !reader.Finished()
       || reserved != 0U)
        return false;
    candidate.resource = static_cast<ResourceKind>(resource);
    if(!IsKnownResource(candidate.resource)
       || (candidate.resource == ResourceKind::Program
           && candidate.part >= 4U)
       || (candidate.resource == ResourceKind::Performance
           && candidate.part != 0U))
        return false;
    *output = candidate;
    return true;
}

bool MakeProgramStateResponse(uint32_t       transaction_id,
                              uint8_t        part,
                              uint64_t       revision,
                              const Program& program,
                              Frame*         output)
{
    return MakeProgramTransfer(MessageType::ProgramStateResponse,
                               transaction_id,
                               part,
                               revision,
                               program,
                               output);
}

bool ParseProgramStateResponse(const Frame& frame,
                               ProgramTransfer* output)
{
    return ParseProgramTransfer(
        frame, MessageType::ProgramStateResponse, output);
}

bool MakePerformanceStateResponse(
    uint32_t                transaction_id,
    uint64_t                revision,
    const PerformanceState& performance,
    Frame*                  output)
{
    return MakePerformanceTransfer(MessageType::PerformanceStateResponse,
                                   transaction_id,
                                   revision,
                                   performance,
                                   output);
}

bool ParsePerformanceStateResponse(const Frame& frame,
                                   PerformanceTransfer* output)
{
    return ParsePerformanceTransfer(
        frame, MessageType::PerformanceStateResponse, output);
}

bool MakeProgramUpdateRequest(uint32_t       transaction_id,
                              uint8_t        part,
                              uint64_t       expected_revision,
                              const Program& program,
                              Frame*         output)
{
    return MakeProgramTransfer(MessageType::ProgramUpdateRequest,
                               transaction_id,
                               part,
                               expected_revision,
                               program,
                               output);
}

bool ParseProgramUpdateRequest(const Frame& frame,
                               ProgramTransfer* output)
{
    return ParseProgramTransfer(
        frame, MessageType::ProgramUpdateRequest, output);
}

bool MakePerformanceUpdateRequest(
    uint32_t                transaction_id,
    uint64_t                expected_revision,
    const PerformanceState& performance,
    Frame*                  output)
{
    return MakePerformanceTransfer(MessageType::PerformanceUpdateRequest,
                                   transaction_id,
                                   expected_revision,
                                   performance,
                                   output);
}

bool ParsePerformanceUpdateRequest(const Frame& frame,
                                   PerformanceTransfer* output)
{
    return ParsePerformanceTransfer(
        frame, MessageType::PerformanceUpdateRequest, output);
}

bool MakeAcknowledgement(uint32_t               transaction_id,
                         const Acknowledgement& acknowledgement,
                         Frame*                 output)
{
    if(!IsUpdateType(acknowledgement.acknowledged_type)
       || !IsKnownResource(acknowledgement.resource)
       || (acknowledgement.resource == ResourceKind::Program
           && acknowledgement.part >= 4U)
       || (acknowledgement.resource == ResourceKind::Performance
           && acknowledgement.part != 0U)
       || !InitializeFrame(MessageType::Acknowledgement,
                           0U,
                           transaction_id,
                           output))
        return false;
    Writer writer(output->payload.data(), output->payload.size());
    if(!writer.PutU8(
           static_cast<uint8_t>(acknowledgement.acknowledged_type))
       || !writer.PutU8(
           static_cast<uint8_t>(acknowledgement.resource))
       || !writer.PutU8(acknowledgement.part) || !writer.PutU8(0U)
       || !writer.PutU64(acknowledgement.revision)
       || !writer.PutU32(
           acknowledgement.performance_fingerprint))
        return false;
    output->payload_size = writer.Position();
    return output->payload_size == 16U;
}

bool ParseAcknowledgement(const Frame& frame,
                          Acknowledgement* output)
{
    if(output == nullptr || frame.type != MessageType::Acknowledgement
       || frame.schema_version != 0U || frame.transaction_id == 0U
       || frame.payload_size != 16U)
        return false;
    Reader reader(frame.payload.data(), frame.payload_size);
    Acknowledgement candidate;
    uint8_t type = 0U;
    uint8_t resource = 0U;
    uint8_t reserved = 0U;
    if(!reader.GetU8(type) || !reader.GetU8(resource)
       || !reader.GetU8(candidate.part) || !reader.GetU8(reserved)
       || !reader.GetU64(candidate.revision)
       || !reader.GetU32(candidate.performance_fingerprint)
       || !reader.Finished() || reserved != 0U)
        return false;
    candidate.acknowledged_type = static_cast<MessageType>(type);
    candidate.resource = static_cast<ResourceKind>(resource);
    if(!IsUpdateType(candidate.acknowledged_type)
       || !IsKnownResource(candidate.resource)
       || (candidate.resource == ResourceKind::Program
           && candidate.part >= 4U)
       || (candidate.resource == ResourceKind::Performance
           && candidate.part != 0U))
        return false;
    *output = candidate;
    return true;
}

bool MakeErrorResponse(uint32_t             transaction_id,
                       const ErrorResponse& error,
                       Frame*               output)
{
    if(!IsKnownMessageType(error.failed_type)
       || !IsKnownErrorCode(error.error)
       || !IsKnownResource(error.resource)
       || (error.resource == ResourceKind::Program && error.part >= 4U)
       || (error.resource == ResourceKind::Performance && error.part != 0U)
       || !InitializeFrame(
           MessageType::ErrorResponse, 0U, transaction_id, output))
        return false;
    Writer writer(output->payload.data(), output->payload.size());
    if(!writer.PutU8(static_cast<uint8_t>(error.failed_type))
       || !writer.PutU8(static_cast<uint8_t>(error.error))
       || !writer.PutU8(static_cast<uint8_t>(error.resource))
       || !writer.PutU8(error.part)
       || !writer.PutU64(error.current_revision)
       || !writer.PutU32(error.detail))
        return false;
    output->payload_size = writer.Position();
    return output->payload_size == 16U;
}

bool ParseErrorResponse(const Frame& frame, ErrorResponse* output)
{
    if(output == nullptr || frame.type != MessageType::ErrorResponse
       || frame.schema_version != 0U || frame.transaction_id == 0U
       || frame.payload_size != 16U)
        return false;
    Reader reader(frame.payload.data(), frame.payload_size);
    ErrorResponse candidate;
    uint8_t type = 0U;
    uint8_t error = 0U;
    uint8_t resource = 0U;
    if(!reader.GetU8(type) || !reader.GetU8(error)
       || !reader.GetU8(resource) || !reader.GetU8(candidate.part)
       || !reader.GetU64(candidate.current_revision)
       || !reader.GetU32(candidate.detail) || !reader.Finished())
        return false;
    candidate.failed_type = static_cast<MessageType>(type);
    candidate.error       = static_cast<ErrorCode>(error);
    candidate.resource    = static_cast<ResourceKind>(resource);
    if(!IsKnownMessageType(candidate.failed_type)
       || !IsKnownErrorCode(candidate.error)
       || !IsKnownResource(candidate.resource)
       || (candidate.resource == ResourceKind::Program
           && candidate.part >= 4U)
       || (candidate.resource == ResourceKind::Performance
           && candidate.part != 0U))
        return false;
    *output = candidate;
    return true;
}

void SysExStreamDecoder::Reset()
{
    encoded_             = {};
    envelope_index_      = 0U;
    group_prefix_        = 0U;
    group_data_count_    = 0U;
    group_has_prefix_    = false;
    active_              = false;
    last_decode_status_  = DecodeStatus::Truncated;
}

void SysExStreamDecoder::Begin()
{
    encoded_          = {};
    envelope_index_   = 0U;
    group_prefix_     = 0U;
    group_data_count_ = 0U;
    group_has_prefix_ = false;
    active_           = true;
    last_decode_status_ = DecodeStatus::Truncated;
}

StreamResult SysExStreamDecoder::Reject()
{
    encoded_          = {};
    envelope_index_   = 0U;
    group_prefix_     = 0U;
    group_data_count_ = 0U;
    group_has_prefix_ = false;
    active_           = false;
    return StreamResult::Rejected;
}

StreamResult SysExStreamDecoder::Feed(uint8_t byte,
                                      Frame*  completed_frame)
{
    if(byte == 0xf0U)
    {
        Begin();
        return StreamResult::InProgress;
    }
    if(!active_)
        return StreamResult::Ignored;
    if(byte >= 0xf8U)
        return StreamResult::InProgress;

    static constexpr uint8_t envelope[4] = {
        kDevelopmentSysExId,
        kSysExFamilyFirst,
        kSysExFamilySecond,
        kSysExEnvelopeVersion,
    };
    if(envelope_index_ < sizeof(envelope))
    {
        if(byte != envelope[envelope_index_])
            return Reject();
        ++envelope_index_;
        return StreamResult::InProgress;
    }

    if(byte == 0xf7U)
    {
        if(encoded_.size == 0U
           || (group_has_prefix_ && group_data_count_ == 0U)
           || (group_has_prefix_
               && (group_prefix_ >> group_data_count_) != 0U)
           || completed_frame == nullptr)
        {
            last_decode_status_ = DecodeStatus::NonCanonical;
            return Reject();
        }
        const DecodeStatus status = DecodeFrame(
            encoded_.bytes.data(), encoded_.size, completed_frame);
        last_decode_status_ = status;
        const StreamResult result
            = status == DecodeStatus::Ok
                  ? StreamResult::Complete
                  : StreamResult::Rejected;
        encoded_          = {};
        envelope_index_   = 0U;
        group_prefix_     = 0U;
        group_data_count_ = 0U;
        group_has_prefix_ = false;
        active_           = false;
        return result;
    }

    if(byte >= 0x80U)
    {
        last_decode_status_ = DecodeStatus::NonCanonical;
        return Reject();
    }

    if(!group_has_prefix_)
    {
        group_prefix_     = byte;
        group_data_count_ = 0U;
        group_has_prefix_ = true;
        return StreamResult::InProgress;
    }

    if(encoded_.size >= encoded_.bytes.size())
    {
        last_decode_status_ = DecodeStatus::Oversized;
        return Reject();
    }
    const uint8_t high_bit = static_cast<uint8_t>(
        ((group_prefix_ >> group_data_count_) & 1U) << 7U);
    encoded_.bytes[encoded_.size++] = byte | high_bit;
    ++group_data_count_;
    if(group_data_count_ == 7U)
    {
        group_prefix_     = 0U;
        group_data_count_ = 0U;
        group_has_prefix_ = false;
    }
    return StreamResult::InProgress;
}

static_assert(std::numeric_limits<float>::is_iec559,
              "protocol requires IEEE-754 binary32 semantics");

// The Performance payload names every field it carries. A field added to one
// of these structures would otherwise compile, run, and be silently dropped
// from the wire format, the controller, and the persistence journal. Growing
// a structure must come with a schema decision.
static_assert(sizeof(ModalineParameters) == 9U * sizeof(float),
              "a Modaline parameter was added without a schema decision");
static_assert(sizeof(PhasineParameters) == 11U * sizeof(float),
              "a Phasine parameter was added without a schema decision");
static_assert(sizeof(StringlineParameters) == 8U * sizeof(float),
              "a Stringline parameter was added without a schema decision");
static_assert(sizeof(GlassineParameters) == 9U * sizeof(float),
              "a Glassine parameter was added without a schema decision");
static_assert(sizeof(StereoMotionProgram) == 3U * sizeof(float),
              "a stereo motion field was added without a schema decision");
static_assert(sizeof(OutputFilterProgram) == 20U,
              "an output filter field was added without a schema decision");

} // namespace protocol
} // namespace variasynth
