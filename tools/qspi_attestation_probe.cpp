#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace
{

std::string ToUtf8(CFStringRef string)
{
    if(string == nullptr)
        return {};
    char buffer[256] = {};
    if(!CFStringGetCString(
           string, buffer, sizeof(buffer), kCFStringEncodingUTF8))
        return {};
    return buffer;
}

std::string EndpointName(MIDIEndpointRef endpoint)
{
    CFStringRef name = nullptr;
    if(MIDIObjectGetStringProperty(
           endpoint, kMIDIPropertyDisplayName, &name)
       != noErr)
        return {};
    const std::string result = ToUtf8(name);
    CFRelease(name);
    return result;
}

bool ParseUint32(const char* text, uint32_t& value)
{
    if(text == nullptr || text[0] == '\0')
        return false;
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(text, &end, 0);
    if(end == nullptr || *end != '\0' || parsed > 0xffffffffUL)
        return false;
    value = static_cast<uint32_t>(parsed);
    return true;
}

struct Options
{
    std::string device_name;
    uint32_t    expected_crc = 0U;
    uint32_t    device_occurrence = 0U;
    uint32_t    required_frames = 3U;
    uint32_t    timeout_seconds = 12U;
    bool        has_expected_crc = false;
};

bool ParseOptions(int argc, char** argv, Options& options)
{
    for(int index = 1; index < argc; ++index)
    {
        if(std::strcmp(argv[index], "--device") == 0)
        {
            if(index + 1 >= argc)
                return false;
            options.device_name = argv[++index];
        }
        else if(std::strcmp(argv[index], "--expected") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], options.expected_crc))
                return false;
            options.has_expected_crc = true;
        }
        else if(std::strcmp(argv[index], "--device-occurrence") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(
                   argv[++index], options.device_occurrence)
               || options.device_occurrence == 0U
               || options.device_occurrence > 32U)
                return false;
        }
        else if(std::strcmp(argv[index], "--frames") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], options.required_frames)
               || options.required_frames == 0U
               || options.required_frames > 32U)
                return false;
        }
        else if(std::strcmp(argv[index], "--timeout") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], options.timeout_seconds)
               || options.timeout_seconds == 0U
               || options.timeout_seconds > 120U)
                return false;
        }
        else
            return false;
    }
    return !options.device_name.empty() && options.has_expected_crc;
}

class AttestationReceiver
{
  public:
    explicit AttestationReceiver(const Options& options)
    : options_(options)
    {
    }

    ~AttestationReceiver()
    {
        if(input_port_ != 0)
        {
            for(const auto& source : sources_)
                MIDIPortDisconnectSource(input_port_, source->endpoint);
            MIDIPortDispose(input_port_);
        }
        if(client_ != 0)
            MIDIClientDispose(client_);
    }

    bool Init()
    {
        if(MIDIClientCreate(
               CFSTR("Variasynth QSPI Attestation"),
               nullptr,
               nullptr,
               &client_)
           != noErr)
            return false;
        if(MIDIInputPortCreate(client_,
                               CFSTR("Variasynth Attestation Input"),
                               ReadCallback,
                               this,
                               &input_port_)
           != noErr)
            return false;

        const ItemCount count = MIDIGetNumberOfSources();
        uint32_t matching_occurrence = 0U;
        for(ItemCount index = 0; index < count; ++index)
        {
            const MIDIEndpointRef endpoint = MIDIGetSource(index);
            if(endpoint == 0)
                continue;
            const std::string name = EndpointName(endpoint);
            if(name.find(options_.device_name) == std::string::npos)
                continue;
            ++matching_occurrence;
            if(options_.device_occurrence != 0U
               && matching_occurrence != options_.device_occurrence)
                continue;

            std::unique_ptr<SourceState> state(new SourceState);
            state->receiver = this;
            state->endpoint = endpoint;
            state->name     = name;
            if(MIDIPortConnectSource(
                   input_port_, endpoint, state.get())
               != noErr)
                return false;
            std::cout << "Listening to MIDI source: " << name
                      << " (matching occurrence " << matching_occurrence
                      << ", CoreMIDI index " << index << ")\n";
            sources_.push_back(std::move(state));
        }
        return !sources_.empty();
    }

    bool Wait()
    {
        std::unique_lock<std::mutex> lock(mutex_);
        return condition_.wait_for(
            lock,
            std::chrono::seconds(options_.timeout_seconds),
            [this] { return accepted_; });
    }

    uint32_t AcceptedFrames() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return accepted_frames_;
    }

  private:
    struct SourceState
    {
        AttestationReceiver* receiver = nullptr;
        MIDIEndpointRef      endpoint = 0;
        std::string          name;
        std::array<uint8_t, 5> values{{0U, 0U, 0U, 0U, 0U}};
        uint8_t              received_mask = 0U;
        bool                 collecting = false;
    };

    static void ReadCallback(const MIDIPacketList* packet_list,
                             void*,
                             void* source_context)
    {
        if(packet_list == nullptr || source_context == nullptr)
            return;
        auto* state = static_cast<SourceState*>(source_context);
        const MIDIPacket* packet = &packet_list->packet[0];
        for(UInt32 packet_index = 0U;
            packet_index < packet_list->numPackets;
            ++packet_index)
        {
            for(UInt16 byte_index = 0U;
                byte_index + 2U < packet->length;)
            {
                const uint8_t status = packet->data[byte_index];
                if((status & 0xf0U) == 0xb0U
                   && (status & 0x0fU) == 0x0fU)
                {
                    state->receiver->Observe(
                        *state,
                        packet->data[byte_index + 1U] & 0x7fU,
                        packet->data[byte_index + 2U] & 0x7fU);
                    byte_index = static_cast<UInt16>(byte_index + 3U);
                }
                else
                    ++byte_index;
            }
            packet = MIDIPacketNext(packet);
        }
    }

    void Observe(SourceState& state, uint8_t controller, uint8_t value)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if(controller == 92U)
        {
            state.collecting   = value == 66U;
            state.received_mask = 0U;
            return;
        }
        if(!state.collecting || controller < 93U || controller > 97U)
            return;

        const uint8_t index = static_cast<uint8_t>(controller - 93U);
        state.values[index] = value;
        state.received_mask |= static_cast<uint8_t>(1U << index);
        if(state.received_mask != 0x1fU)
            return;

        const uint32_t measured
            = static_cast<uint32_t>(state.values[0])
              | (static_cast<uint32_t>(state.values[1]) << 7U)
              | (static_cast<uint32_t>(state.values[2]) << 14U)
              | (static_cast<uint32_t>(state.values[3]) << 21U)
              | (static_cast<uint32_t>(state.values[4]) << 28U);
        state.collecting    = false;
        state.received_mask = 0U;

        if(measured == options_.expected_crc)
        {
            ++accepted_frames_;
            std::cout << "Attestation frame " << accepted_frames_ << " / "
                      << options_.required_frames << " matched from "
                      << state.name << ": 0x" << std::hex << std::setw(8)
                      << std::setfill('0') << measured << std::dec << '\n';
            if(accepted_frames_ >= options_.required_frames)
            {
                accepted_ = true;
                condition_.notify_all();
            }
        }
        else
        {
            accepted_frames_ = 0U;
            std::cerr << "Attestation mismatch from " << state.name
                      << ": expected 0x" << std::hex << std::setw(8)
                      << std::setfill('0') << options_.expected_crc
                      << ", measured 0x" << std::setw(8) << measured
                      << std::dec << '\n';
        }
    }

    Options options_;
    MIDIClientRef client_ = 0;
    MIDIPortRef input_port_ = 0;
    std::vector<std::unique_ptr<SourceState>> sources_;
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    uint32_t accepted_frames_ = 0U;
    bool accepted_ = false;
};

} // namespace

int main(int argc, char** argv)
{
    Options options;
    if(!ParseOptions(argc, argv, options))
    {
        std::cerr
            << "Usage: qspi_attestation_probe --device NAME"
               " [--device-occurrence 1..32]"
               " --expected 0xCRC [--frames 1..32]"
               " [--timeout 1..120]\n";
        return EXIT_FAILURE;
    }

    AttestationReceiver receiver(options);
    if(!receiver.Init())
    {
        std::cerr << "No matching CoreMIDI source could be opened\n";
        return EXIT_FAILURE;
    }
    if(!receiver.Wait())
    {
        std::cerr << "Timed out after " << options.timeout_seconds
                  << " seconds with " << receiver.AcceptedFrames()
                  << " consecutive matching attestation frames\n";
        return EXIT_FAILURE;
    }

    std::cout << "QSPI application attestation passed\n";
    return EXIT_SUCCESS;
}
