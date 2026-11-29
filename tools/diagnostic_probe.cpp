#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include "ready_file.hpp"

namespace
{

/**
 * Backend selection is explicit because the two reports overlap in
 * controller number but not in meaning. The analog backend sends CC 98--127
 * and reports complete-callback load on CC 100; the USB-audio backend sends
 * CC 99--127 and reports audio FIFO depth on that same controller. Defaulting
 * either way would let one backend's report be read with the other's field
 * labels, so the caller must name the backend it expects.
 */
enum class Backend : uint8_t
{
    Analog,
    Usb,
};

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
    const unsigned long parsed = std::strtoul(text, &end, 10);
    if(end == nullptr || *end != '\0' || parsed > 0xffffffffUL)
        return false;
    value = static_cast<uint32_t>(parsed);
    return true;
}

struct Options
{
    std::string device_name;
    std::string output_path;
    std::string ready_path;
    Backend     backend = Backend::Analog;
    bool        backend_selected = false;
    uint32_t    device_occurrence = 0U;
    uint32_t    seconds = 0U;
    uint32_t    minimum_reports = 2U;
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
        else if(std::strcmp(argv[index], "--backend") == 0)
        {
            if(index + 1 >= argc)
                return false;
            ++index;
            if(std::strcmp(argv[index], "analog") == 0)
                options.backend = Backend::Analog;
            else if(std::strcmp(argv[index], "usb") == 0)
                options.backend = Backend::Usb;
            else
                return false;
            options.backend_selected = true;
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
        else if(std::strcmp(argv[index], "--seconds") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], options.seconds)
               || options.seconds == 0U || options.seconds > 3600U)
                return false;
        }
        else if(std::strcmp(argv[index], "--minimum-reports") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], options.minimum_reports)
               || options.minimum_reports == 0U
               || options.minimum_reports > 3600U)
                return false;
        }
        else if(std::strcmp(argv[index], "--output") == 0)
        {
            if(index + 1 >= argc)
                return false;
            options.output_path = argv[++index];
        }
        else if(std::strcmp(argv[index], "--ready-file") == 0)
        {
            if(index + 1 >= argc)
                return false;
            options.ready_path = argv[++index];
            if(options.ready_path.empty())
                return false;
        }
        else
            return false;
    }
    return !options.device_name.empty() && options.backend_selected
           && options.device_occurrence != 0U && options.seconds != 0U
           && !options.output_path.empty();
}

class DiagnosticReceiver
{
  public:
    explicit DiagnosticReceiver(const Options& options)
    : options_(options), output_(options.output_path)
    {
    }

    ~DiagnosticReceiver()
    {
        if(input_port_ != 0)
        {
            if(source_ != 0)
                MIDIPortDisconnectSource(input_port_, source_);
            MIDIPortDispose(input_port_);
        }
        if(client_ != 0)
            MIDIClientDispose(client_);
    }

    bool Init()
    {
        if(!output_)
            return false;
        if(MIDIClientCreate(CFSTR("Variasynth Diagnostics"),
                            nullptr,
                            nullptr,
                            &client_)
           != noErr)
            return false;
        if(MIDIInputPortCreate(client_,
                               CFSTR("Variasynth Diagnostic Input"),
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
            if(matching_occurrence != options_.device_occurrence)
                continue;
            if(MIDIPortConnectSource(input_port_, endpoint, this) != noErr)
                return false;
            source_ = endpoint;
            std::cout << "Listening to diagnostic source: " << name
                      << " (matching occurrence " << matching_occurrence
                      << ", CoreMIDI index " << index << ", backend "
                      << BackendName() << ")\n";
            return true;
        }
        return false;
    }

    void Wait() const
    {
        std::this_thread::sleep_for(
            std::chrono::seconds(options_.seconds));
    }

    bool Report()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::cout << "backend=" << BackendName() << '\n';
        std::cout << "diagnostic_reports=" << complete_reports_ << '\n';
        std::cout << "incomplete_reports=" << incomplete_reports_ << '\n';

        if(options_.backend == Backend::Analog)
        {
            std::cout << "max_non_render_load=" << Maximum(98U) << '\n';
            std::cout << "max_callback_load=" << Maximum(100U) << '\n';
            std::cout << "max_queue_depth=" << Maximum(101U) << '\n';
            std::cout << "max_applied_batch=" << Maximum(122U) << '\n';
        }
        else
        {
            std::cout << "max_current_fifo_frames=" << Maximum(100U) << '\n';
            std::cout << "max_fifo_frames=" << Maximum(101U) << '\n';
            std::cout << "max_midi_batch=" << Maximum(122U) << '\n';
        }
        std::cout << "max_active_voices=" << Maximum(102U) << '\n';
        std::cout << "max_render_load=" << Maximum(103U) << '\n';
        std::cout << "max_voice_steals=" << Maximum(104U) << '\n';

        for(std::size_t index = 0; index < kFaultControllers.size(); ++index)
        {
            const unsigned controller
                = static_cast<unsigned>(kFaultControllers[index]);
            std::cout << "cc" << controller << "_start="
                      << fault_start_[index] << '\n';
            std::cout << "cc" << controller << "_end=" << fault_end_[index]
                      << '\n';
        }
        std::cout << "backend_mismatch_reports=" << backend_mismatch_reports_
                  << '\n';
        std::cout << "raw_output=" << options_.output_path << '\n';
        return complete_reports_ >= options_.minimum_reports
               && incomplete_reports_ == 0U
               && backend_mismatch_reports_ == 0U;
    }

  private:
    // Both backends reserve the same five controllers for integrity
    // counters, but CC 99 counts codec callback deadline misses in analog
    // mode and zero-length USB audio completions in USB mode.
    static constexpr std::array<uint8_t, 5> kFaultControllers{{
        99U, 105U, 106U, 107U, 114U,
    }};
    static constexpr uint8_t kLowestController = 98U;

    const char* BackendName() const
    {
        return options_.backend == Backend::Analog ? "analog" : "usb";
    }

    uint8_t FirstController() const
    {
        return options_.backend == Backend::Analog ? 98U : 99U;
    }

    uint32_t Maximum(uint8_t controller) const
    {
        return maxima_[controller - kLowestController];
    }

    static void ReadCallback(const MIDIPacketList* packet_list,
                             void*,
                             void* source_context)
    {
        if(packet_list == nullptr || source_context == nullptr)
            return;
        auto* receiver
            = static_cast<DiagnosticReceiver*>(source_context);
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
                    receiver->Observe(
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

    void Observe(uint8_t controller, uint8_t value)
    {
        const uint8_t first = FirstController();
        if(controller < kLowestController || controller > 127U)
            return;
        std::lock_guard<std::mutex> lock(mutex_);
        output_ << "ch 16 cc " << static_cast<unsigned>(controller)
                << ' ' << static_cast<unsigned>(value) << '\n';

        if(options_.backend == Backend::Usb && controller == 98U)
        {
            // Only the analog backend emits CC 98. Reaching here means the
            // selected backend does not match the device. Without this the
            // remaining CC 99--127 would form a structurally complete report
            // that silently relabels analog callback load as FIFO depth.
            ++backend_mismatch_reports_;
            collecting_ = false;
            return;
        }
        if(controller < first)
            return;

        if(controller == first)
        {
            if(collecting_)
                ++incomplete_reports_;
            collecting_ = true;
            expected_controller_ = static_cast<uint8_t>(first + 1U);
            report_[controller - kLowestController] = value;
            return;
        }
        if(!collecting_)
            return;
        if(controller != expected_controller_)
        {
            ++incomplete_reports_;
            collecting_ = false;
            return;
        }

        report_[controller - kLowestController] = value;
        if(controller != 127U)
        {
            ++expected_controller_;
            return;
        }

        collecting_ = false;
        ++complete_reports_;
        for(uint8_t field = first; field <= 127U; ++field)
        {
            const std::size_t slot = field - kLowestController;
            maxima_[slot] = std::max<uint32_t>(maxima_[slot], report_[slot]);
        }

        for(std::size_t index = 0; index < kFaultControllers.size(); ++index)
        {
            const uint8_t fault_value
                = report_[kFaultControllers[index] - kLowestController];
            if(complete_reports_ == 1U)
                fault_start_[index] = fault_value;
            fault_end_[index] = fault_value;
        }
    }

    Options options_;
    std::ofstream output_;
    MIDIClientRef client_ = 0;
    MIDIPortRef input_port_ = 0;
    MIDIEndpointRef source_ = 0;
    std::mutex mutex_;
    std::array<uint8_t, 30> report_{{}};
    std::array<uint32_t, 30> maxima_{{}};
    std::array<uint32_t, 5> fault_start_{{}};
    std::array<uint32_t, 5> fault_end_{{}};
    uint32_t complete_reports_ = 0U;
    uint32_t incomplete_reports_ = 0U;
    uint32_t backend_mismatch_reports_ = 0U;
    uint8_t expected_controller_ = 99U;
    bool collecting_ = false;
};

constexpr std::array<uint8_t, 5>
    DiagnosticReceiver::kFaultControllers;
constexpr uint8_t DiagnosticReceiver::kLowestController;

} // namespace

int main(int argc, char** argv)
{
    Options options;
    if(!ParseOptions(argc, argv, options))
    {
        std::cerr
            << "Usage: diagnostic_probe --device NAME --backend usb|analog"
               " --device-occurrence 1..32 --seconds 1..3600"
               " --output PATH [--minimum-reports 1..3600]"
               " [--ready-file PATH]\n";
        return EXIT_FAILURE;
    }

    DiagnosticReceiver receiver(options);
    if(!receiver.Init())
    {
        std::cerr << "Selected diagnostic MIDI source could not be opened\n";
        return EXIT_FAILURE;
    }
    if(!variasynth::tools::SignalReady(options.ready_path))
    {
        std::cerr << "Diagnostic readiness file could not be created\n";
        return EXIT_FAILURE;
    }
    receiver.Wait();
    if(!receiver.Report())
    {
        std::cerr << "Diagnostic capture gate failed\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
