#include "plugin_processor.hpp"

#include "engine/factory_defaults.hpp"
#include "factory_library_content.hpp"
#include "plugin_editor.hpp"
#include "protocol/state_protocol.hpp"

#if JUCE_MAC
#include "standalone_state_client.hpp"
#endif

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

namespace
{

constexpr const char* kStateRoot = "VARIASYNTH_CONTROLLER_STATE";
constexpr const char* kSchemaVersionProperty = "schema_version";
constexpr const char* kPerformanceSchemaProperty = "performance_schema";
constexpr const char* kPerformancePayloadProperty = "project_performance";
constexpr const char* kPerformanceCrcProperty = "performance_crc32";
constexpr std::size_t kPreparedMidiBytes = 64U * 1024U;

uint32_t PackMidiChannelMap(const variasynth::PerformanceState& performance)
{
    uint32_t packed = 0U;
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        packed |= static_cast<uint32_t>(performance.midi_channels[part])
                  << (part * 8U);
    }
    return packed;
}

using variasynth::controller::MakeFactoryPerformance;

juce::String PerformanceCrcText(uint32_t crc)
{
    return juce::String::toHexString(static_cast<int64_t>(crc))
        .paddedLeft('0', 8);
}

bool EncodePerformanceBlock(
    const variasynth::PerformanceState& performance,
    juce::MemoryBlock* output)
{
    if(output == nullptr)
        return false;
    std::array<uint8_t,
               variasynth::protocol::kPerformancePayloadBytes> bytes = {};
    if(!variasynth::protocol::EncodePerformance(
           performance, bytes.data(), bytes.size()))
        return false;
    *output = juce::MemoryBlock(bytes.data(), bytes.size());
    return true;
}

bool SamePerformance(const variasynth::PerformanceState& first,
                     const variasynth::PerformanceState& second)
{
    std::array<uint8_t,
               variasynth::protocol::kPerformancePayloadBytes> first_bytes = {};
    std::array<uint8_t,
               variasynth::protocol::kPerformancePayloadBytes> second_bytes = {};
    return variasynth::protocol::EncodePerformance(
               first, first_bytes.data(), first_bytes.size())
           && variasynth::protocol::EncodePerformance(
               second, second_bytes.data(), second_bytes.size())
           && std::memcmp(first_bytes.data(),
                          second_bytes.data(),
                          first_bytes.size())
                  == 0;
}

bool HasSupportedRouteState(const juce::ValueTree& state)
{
    bool found_route = false;
    for(const auto& child : state)
    {
        if(!child.hasProperty("id") || !child.hasProperty("value"))
            return false;
        if(child["id"].toString()
               != VariasynthControlProcessor::kRoutePartParameterId
           || found_route)
            return false;

        const juce::String stored_value = child["value"].toString();
        const double value = stored_value.getDoubleValue();
        if(!std::isfinite(value) || value < 0.0 || value > 3.0
           || std::floor(value) != value
           || stored_value != juce::String(value, 1))
            return false;
        found_route = true;
    }
    return found_route && state.getNumChildren() == 1;
}

} // namespace

VariasynthControlProcessor::VariasynthControlProcessor()
    : juce::AudioProcessor(BusesProperties()),
      parameters_(*this,
                  nullptr,
                  kStateRoot,
                  CreateParameterLayout())
{
    parameters_.state.setProperty(kSchemaVersionProperty,
                                  kStateSchemaVersion,
                                  nullptr);
    project_performance_ = MakeFactoryPerformance();
    midi_channel_map_.store(PackMidiChannelMap(project_performance_),
                            std::memory_order_relaxed);
    route_part_parameter_
        = parameters_.getRawParameterValue(kRoutePartParameterId);
    jassert(route_part_parameter_ != nullptr);
#if JUCE_MAC
    if(juce::JUCEApplicationBase::isStandaloneApp())
    {
        standalone_state_client_ = std::make_unique<
            variasynth::controller::StandaloneStateClient>();
        standalone_state_client_->Start();
    }
#endif
}

VariasynthControlProcessor::~VariasynthControlProcessor() = default;

void VariasynthControlProcessor::prepareToPlay(double sample_rate,
                                               int maximum_block_size)
{
    juce::ignoreUnused(sample_rate, maximum_block_size);
    routed_midi_.ensureSize(kPreparedMidiBytes);
    routed_midi_.clear();
    routing_batch_.Clear();
    router_.Reset(SelectedPart(), SelectedMidiChannel());
    panic_requested_.store(false, std::memory_order_release);
    prepared_ = true;
}

void VariasynthControlProcessor::releaseResources()
{
    prepared_ = false;
    routed_midi_.clear();
    routing_batch_.Clear();
}

bool VariasynthControlProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
           && layouts.getMainOutputChannelSet().isDisabled();
}

void VariasynthControlProcessor::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midi_messages)
{
    juce::ScopedNoDenormals no_denormals;
    jassert(buffer.getNumChannels() == 0);

    if(!prepared_)
        router_.Reset(SelectedPart(), SelectedMidiChannel());

    routed_midi_.clear();
    routing_batch_.Clear();
    if(router_.SetRoute(
           SelectedPart(), SelectedMidiChannel(), routing_batch_))
        AppendBatch(routing_batch_, routed_midi_, buffer.getNumSamples());

    if(panic_requested_.exchange(false, std::memory_order_acq_rel))
    {
        routing_batch_.Clear();
        if(router_.Panic(routing_batch_))
            AppendBatch(routing_batch_, routed_midi_, buffer.getNumSamples());
    }

    for(const auto metadata : midi_messages)
    {
        // Read the event in place. Building a juce::MidiMessage here would
        // allocate on the audio thread for every message longer than its
        // inline storage, which is every SysEx message.
        const int raw_size = metadata.numBytes;
        const auto* raw = metadata.data;

        if(raw_size >= 2 && raw_size <= 3 && raw != nullptr
           && raw[0] >= 0x80U && raw[0] < 0xf0U)
        {
            const variasynth::controller::ShortMidiMessage input = {
                raw[0],
                raw[1],
                raw_size == 3 ? raw[2] : static_cast<uint8_t>(0U),
                static_cast<uint8_t>(raw_size),
                static_cast<uint32_t>(metadata.samplePosition),
            };
            routing_batch_.Clear();
            if(router_.Process(input, routing_batch_))
            {
                AppendBatch(
                    routing_batch_, routed_midi_, buffer.getNumSamples());
                continue;
            }
        }

        // A device reply has no business travelling toward the device. A
        // host that routes the instrument's MIDI output back into this
        // track would otherwise hand the device its own replies, each of
        // which draws another.
        variasynth::protocol::MessageType state_message;
        if(raw != nullptr && raw_size > 0
           && variasynth::protocol::PeekSysExMessageType(
               raw, static_cast<std::size_t>(raw_size), &state_message)
           && variasynth::protocol::IsDeviceReply(state_message))
            continue;

        // Everything else that is not Part-addressed (system common,
        // real-time, and other SysEx data) passes through byte-for-byte.
        if(raw != nullptr && raw_size > 0)
            routed_midi_.addEvent(raw, raw_size, metadata.samplePosition);
    }

    midi_messages.swapWith(routed_midi_);
    prepared_ = true;
}

juce::AudioProcessorEditor* VariasynthControlProcessor::createEditor()
{
    return new VariasynthControlEditor(*this);
}

void VariasynthControlProcessor::getStateInformation(
    juce::MemoryBlock& destination)
{
    destination.reset();
    variasynth::PerformanceState performance;
    {
        const juce::ScopedLock lock(project_performance_lock_);
        performance = project_performance_;
    }
    juce::MemoryBlock performance_payload;
    if(!EncodePerformanceBlock(performance, &performance_payload))
    {
        jassertfalse;
        destination.reset();
        return;
    }

    auto state = parameters_.copyState();
    state.setProperty(kSchemaVersionProperty,
                      kStateSchemaVersion,
                      nullptr);
    state.setProperty(kPerformanceSchemaProperty,
                      variasynth::protocol::kPerformanceSchemaVersion,
                      nullptr);
    state.setProperty(kPerformancePayloadProperty,
                      juce::var(performance_payload),
                      nullptr);
    state.setProperty(
        kPerformanceCrcProperty,
        PerformanceCrcText(
            variasynth::protocol::PerformanceFingerprint(performance)),
        nullptr);
    if(const auto xml = state.createXml(); xml != nullptr)
        copyXmlToBinary(*xml, destination);
}

void VariasynthControlProcessor::setStateInformation(const void* data,
                                                     int size_in_bytes)
{
    const auto xml = getXmlFromBinary(data, size_in_bytes);
    if(xml == nullptr)
        return;

    const auto restored = juce::ValueTree::fromXml(*xml);
    variasynth::PerformanceState performance;
    if(!DecodeSupportedState(restored, &performance))
        return;
    parameters_.replaceState(restored);
    StoreProjectPerformanceForUi(performance);
}

VariasynthControlProcessor::ParameterState::ParameterLayout
VariasynthControlProcessor::CreateParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> parameters;
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{kRoutePartParameterId, 1},
        "Target Part",
        juce::StringArray{"Part 1", "Part 2", "Part 3", "Part 4"},
        0));
    return {parameters.begin(), parameters.end()};
}

bool VariasynthControlProcessor::DecodeSupportedState(
    const juce::ValueTree& state,
    variasynth::PerformanceState* performance)
{
    if(performance == nullptr || !state.isValid()
       || !state.hasType(kStateRoot)
       || !state.hasProperty(kSchemaVersionProperty)
       || !HasSupportedRouteState(state))
        return false;

    // JUCE's ValueTree XML representation restores attributes as strings.
    // Make the schema lexical form part of version one instead of accepting
    // permissive string-to-number conversions.
    const auto schema = state[kSchemaVersionProperty].toString();
    if(schema == juce::String(kLegacyStateSchemaVersion))
    {
        if(state.getNumProperties() != 1)
            return false;
        *performance = MakeFactoryPerformance();
        return true;
    }
    if(schema != juce::String(kStateSchemaVersion)
       || state.getNumProperties() != 4
       || !state.hasProperty(kPerformanceSchemaProperty)
       || !state.hasProperty(kPerformancePayloadProperty)
       || !state.hasProperty(kPerformanceCrcProperty))
        return false;

    const auto performance_schema
        = state[kPerformanceSchemaProperty].toString();
    const bool current_performance
        = performance_schema
          == juce::String(
              variasynth::protocol::kPerformanceSchemaVersion);
    const bool legacy_performance
        = performance_schema
          == juce::String(
              variasynth::protocol::kLegacyPerformanceSchemaVersion);
    if(!current_performance && !legacy_performance)
        return false;

    const auto payload = state.getProperty(kPerformancePayloadProperty);
    const auto* bytes = payload.getBinaryData();
    const std::size_t expected_payload_bytes
        = legacy_performance
              ? variasynth::protocol::kLegacyPerformancePayloadBytes
              : variasynth::protocol::kPerformancePayloadBytes;
    if(bytes == nullptr || bytes->getSize() != expected_payload_bytes)
        return false;
    const auto* raw = static_cast<const uint8_t*>(bytes->getData());
    const uint32_t crc = variasynth::protocol::Crc32(
        raw, bytes->getSize());
    if(state[kPerformanceCrcProperty].toString()
       != PerformanceCrcText(crc))
        return false;

    variasynth::PerformanceState candidate;
    if(!variasynth::protocol::DecodePerformance(
           raw, bytes->getSize(), &candidate))
        return false;
    *performance = candidate;
    return true;
}

void VariasynthControlProcessor::AppendBatch(
    const variasynth::controller::MidiBatch& batch,
    juce::MidiBuffer& destination,
    int block_sample_count)
{
    for(std::size_t index = 0U; index < batch.Size(); ++index)
    {
        const auto& source = batch[index];
        const uint8_t bytes[3] = {
            source.status,
            source.data_one,
            source.data_two,
        };
        const int maximum_offset = juce::jmax(0, block_sample_count - 1);
        const int offset = juce::jlimit(
            0, maximum_offset, static_cast<int>(source.sample_offset));
        destination.addEvent(
            juce::MidiMessage(bytes, source.size, 0.0), offset);
    }
}

uint8_t VariasynthControlProcessor::SelectedPart() const
{
    if(route_part_parameter_ == nullptr)
        return 0U;
    return static_cast<uint8_t>(juce::jlimit(
        0, 3, juce::roundToInt(route_part_parameter_->load())));
}

uint8_t VariasynthControlProcessor::SelectedMidiChannel() const
{
    const uint8_t part = SelectedPart();
    const uint32_t packed
        = midi_channel_map_.load(std::memory_order_acquire);
    return static_cast<uint8_t>((packed >> (part * 8U)) & 0xffU);
}

void VariasynthControlProcessor::SelectPartForUi(uint8_t part)
{
    if(part >= 4U)
        return;
    if(auto* parameter
       = parameters_.getParameter(kRoutePartParameterId))
    {
        // Hosts record a parameter move only between these two calls.
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(
            parameter->convertTo0to1(static_cast<float>(part)));
        parameter->endChangeGesture();
    }
}

bool VariasynthControlProcessor::HasStandaloneStateTransport() const
{
#if JUCE_MAC
    return standalone_state_client_ != nullptr;
#else
    return false;
#endif
}

bool VariasynthControlProcessor::DeviceStateReadyForUi() const
{
#if JUCE_MAC
    return standalone_state_client_ != nullptr
           && standalone_state_client_->CurrentStatus()
                  == variasynth::controller::StandaloneStateClient::Status::Ready;
#else
    return false;
#endif
}

bool VariasynthControlProcessor::DeviceStateTransactionActiveForUi() const
{
#if JUCE_MAC
    if(standalone_state_client_ == nullptr)
        return false;
    using Status
        = variasynth::controller::StandaloneStateClient::Status;
    const auto status = standalone_state_client_->CurrentStatus();
    return status == Status::UpdatingProgram
           || status == Status::UpdatingPerformance
           || status == Status::Reconciling;
#else
    return false;
#endif
}

juce::String VariasynthControlProcessor::DeviceStateStatusText() const
{
#if JUCE_MAC
    using Client = variasynth::controller::StandaloneStateClient;
    if(standalone_state_client_ == nullptr)
        return "VST3 device return path not enabled";

    switch(standalone_state_client_->CurrentStatus())
    {
        case Client::Status::Stopped:
            return "Stopped";
        case Client::Status::Searching:
            return "Searching for one Variasynth Analog";
        case Client::Status::Connecting:
            return "Querying device authority";
        case Client::Status::VerifyingMaximumFrame:
            return "Verifying 848-byte outbound frame";
        case Client::Status::Ready:
        {
            const auto revision = static_cast<int64_t>(
                standalone_state_client_->Revision());
            const auto fingerprint = juce::String::toHexString(
                static_cast<int64_t>(
                    standalone_state_client_->Fingerprint()))
                                         .paddedLeft('0', 8);
            return "Ready - revision " + juce::String(revision)
                   + " - fingerprint 0x" + fingerprint;
        }
        case Client::Status::UpdatingProgram:
            return "Updating Part - awaiting device";
        case Client::Status::UpdatingPerformance:
            return "Updating Performance - awaiting device";
        case Client::Status::Reconciling:
            return "Reacquiring device authority";
        case Client::Status::NoDevice:
            return "No Variasynth Analog endpoint";
        case Client::Status::AmbiguousDevice:
            return "Multiple Variasynth Analog endpoints - refused";
        case Client::Status::TransportError:
            return "CoreMIDI transport error";
        case Client::Status::ProtocolError:
            return "State protocol rejected or malformed";
        case Client::Status::TimedOut:
            return "State query timed out";
    }
#endif
    return "State transport unavailable";
}

bool VariasynthControlProcessor::ReadSelectedProgram(
    variasynth::Program* output) const
{
#if JUCE_MAC
    return standalone_state_client_ != nullptr
           && standalone_state_client_->ReadProgram(
               SelectedPart(), output);
#else
    juce::ignoreUnused(output);
    return false;
#endif
}

bool VariasynthControlProcessor::RequestSelectedProgram(
    const variasynth::Program& proposal)
{
    return RequestProgramForUi(SelectedPart(), proposal);
}

bool VariasynthControlProcessor::RequestProgramForUi(
    uint8_t part,
    const variasynth::Program& proposal)
{
#if JUCE_MAC
    return standalone_state_client_ != nullptr
           && standalone_state_client_->RequestProgram(part, proposal);
#else
    juce::ignoreUnused(part, proposal);
    return false;
#endif
}

bool VariasynthControlProcessor::ReadPerformanceForUi(
    variasynth::PerformanceState* output) const
{
#if JUCE_MAC
    return standalone_state_client_ != nullptr
           && standalone_state_client_->ReadPerformance(output);
#else
    juce::ignoreUnused(output);
    return false;
#endif
}

bool VariasynthControlProcessor::RequestPerformanceForUi(
    const variasynth::PerformanceState& proposal)
{
#if JUCE_MAC
    return standalone_state_client_ != nullptr
           && standalone_state_client_->RequestPerformance(proposal);
#else
    juce::ignoreUnused(proposal);
    return false;
#endif
}

bool VariasynthControlProcessor::ReadProjectPerformanceForUi(
    variasynth::PerformanceState* output) const
{
    if(output == nullptr)
        return false;
    const juce::ScopedLock lock(project_performance_lock_);
    *output = project_performance_;
    return true;
}

bool VariasynthControlProcessor::StoreProjectPerformanceForUi(
    const variasynth::PerformanceState& performance)
{
    if(!variasynth::protocol::IsValidPerformanceState(performance))
        return false;
    {
        const juce::ScopedLock lock(project_performance_lock_);
        if(SamePerformance(project_performance_, performance))
            return true;
        project_performance_ = performance;
    }
    midi_channel_map_.store(PackMidiChannelMap(performance),
                            std::memory_order_release);
    project_performance_generation_.fetch_add(
        1U, std::memory_order_release);
    return true;
}

void VariasynthControlProcessor::RequestDeviceStateReconnect()
{
#if JUCE_MAC
    if(standalone_state_client_ != nullptr)
        standalone_state_client_->Reconnect();
#endif
}

bool VariasynthControlProcessor::StandaloneStatePacketizationSelfTest()
{
#if JUCE_MAC
    return variasynth::controller::StandaloneStateClient::
        PacketizationSelfTest();
#else
    return true;
#endif
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VariasynthControlProcessor();
}
