#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "audio_capture_analysis.hpp"
#include "ready_file.hpp"

namespace
{

struct Options
{
    std::string device_name = "Variasynth Stereo";
    std::string output_path = "artifacts/coreaudio-capture.wav";
    std::string ready_path;
    uint32_t    seconds     = 30;
    bool        list_only   = false;
};

struct CallbackRecord
{
    uint32_t frames          = 0;
    uint32_t buffer_count    = 0;
    uint32_t input_flags     = 0;
    uint32_t now_flags       = 0;
    double   input_sample    = 0.0;
    uint64_t input_host      = 0;
    uint64_t now_host        = 0;
    float    first_left      = 0.0f;
    float    first_right     = 0.0f;
    float    last_left       = 0.0f;
    float    last_right      = 0.0f;
    float    max_within_left = 0.0f;
    float    max_within_right = 0.0f;
};

struct CaptureState
{
    AudioStreamBasicDescription format = {};
    std::vector<float>           samples;
    std::vector<CallbackRecord>  records;
    std::atomic<uint64_t>        sample_frames{0};
    std::atomic<uint64_t>        record_count{0};
    std::atomic<uint64_t>        dropped_frames{0};
    std::atomic<uint64_t>        dropped_records{0};
    std::atomic<uint64_t>        null_callbacks{0};
};

std::string ToUtf8(CFStringRef string)
{
    if(string == nullptr)
        return {};

    const CFIndex capacity
        = CFStringGetMaximumSizeForEncoding(
              CFStringGetLength(string), kCFStringEncodingUTF8)
          + 1;
    std::vector<char> buffer(static_cast<std::size_t>(capacity));
    if(!CFStringGetCString(
           string, buffer.data(), capacity, kCFStringEncodingUTF8))
        return {};
    return buffer.data();
}

std::string StatusText(OSStatus status)
{
    char code[5] = {
        static_cast<char>((static_cast<uint32_t>(status) >> 24U) & 0xffU),
        static_cast<char>((static_cast<uint32_t>(status) >> 16U) & 0xffU),
        static_cast<char>((static_cast<uint32_t>(status) >> 8U) & 0xffU),
        static_cast<char>(static_cast<uint32_t>(status) & 0xffU),
        '\0',
    };
    bool printable = true;
    for(unsigned index = 0; index < 4; ++index)
        printable = printable && code[index] >= 32 && code[index] <= 126;

    std::ostringstream stream;
    stream << status;
    if(printable)
        stream << " ('" << code << "')";
    return stream.str();
}

bool GetProperty(AudioObjectID                    object,
                 AudioObjectPropertySelector      selector,
                 AudioObjectPropertyScope         scope,
                 void*                            data,
                 UInt32&                          size)
{
    const AudioObjectPropertyAddress address = {
        selector,
        scope,
        kAudioObjectPropertyElementMain,
    };
    const OSStatus status
        = AudioObjectGetPropertyData(object, &address, 0, nullptr, &size, data);
    if(status != noErr)
    {
        std::cerr << "CoreAudio property " << selector
                  << " failed: " << StatusText(status) << '\n';
        return false;
    }
    return true;
}

bool GetPropertySize(AudioObjectID               object,
                     AudioObjectPropertySelector selector,
                     AudioObjectPropertyScope    scope,
                     UInt32&                     size)
{
    const AudioObjectPropertyAddress address = {
        selector,
        scope,
        kAudioObjectPropertyElementMain,
    };
    const OSStatus status
        = AudioObjectGetPropertyDataSize(
            object, &address, 0, nullptr, &size);
    if(status != noErr)
    {
        std::cerr << "CoreAudio property size " << selector
                  << " failed: " << StatusText(status) << '\n';
        return false;
    }
    return true;
}

std::string DeviceName(AudioDeviceID device)
{
    CFStringRef name = nullptr;
    UInt32      size = sizeof(name);
    if(!GetProperty(device,
                    kAudioObjectPropertyName,
                    kAudioObjectPropertyScopeGlobal,
                    &name,
                    size))
        return {};

    const std::string result = ToUtf8(name);
    if(name != nullptr)
        CFRelease(name);
    return result;
}

uint32_t InputChannelCount(AudioDeviceID device)
{
    UInt32 size = 0;
    if(!GetPropertySize(device,
                        kAudioDevicePropertyStreamConfiguration,
                        kAudioDevicePropertyScopeInput,
                        size))
        return 0;

    std::vector<uint8_t> storage(size);
    if(!GetProperty(device,
                    kAudioDevicePropertyStreamConfiguration,
                    kAudioDevicePropertyScopeInput,
                    storage.data(),
                    size))
        return 0;

    const auto* list
        = reinterpret_cast<const AudioBufferList*>(storage.data());
    uint32_t channels = 0;
    for(UInt32 index = 0; index < list->mNumberBuffers; ++index)
        channels += list->mBuffers[index].mNumberChannels;
    return channels;
}

std::vector<AudioDeviceID> AudioDevices()
{
    UInt32 size = 0;
    if(!GetPropertySize(kAudioObjectSystemObject,
                        kAudioHardwarePropertyDevices,
                        kAudioObjectPropertyScopeGlobal,
                        size))
        return {};

    std::vector<AudioDeviceID> devices(size / sizeof(AudioDeviceID));
    if(!GetProperty(kAudioObjectSystemObject,
                    kAudioHardwarePropertyDevices,
                    kAudioObjectPropertyScopeGlobal,
                    devices.data(),
                    size))
        return {};
    devices.resize(size / sizeof(AudioDeviceID));
    return devices;
}

void ListInputDevices()
{
    std::cout << "CoreAudio input devices:\n";
    for(const AudioDeviceID device : AudioDevices())
    {
        const uint32_t channels = InputChannelCount(device);
        if(channels == 0)
            continue;
        std::cout << "  " << DeviceName(device) << " (id " << device << ", "
                  << channels << " input channel"
                  << (channels == 1 ? "" : "s") << ")\n";
    }
}

AudioDeviceID FindInputDevice(const std::string& name_fragment)
{
    for(const AudioDeviceID device : AudioDevices())
    {
        if(InputChannelCount(device) == 0)
            continue;
        const std::string name = DeviceName(device);
        if(name.find(name_fragment) != std::string::npos)
        {
            std::cout << "CoreAudio device: " << name << " (id " << device
                      << ")\n";
            return device;
        }
    }
    return kAudioObjectUnknown;
}

bool ParsePositive(const char* text, uint32_t maximum, uint32_t& result)
{
    char* end = nullptr;
    const unsigned long value = std::strtoul(text, &end, 10);
    if(text[0] == '\0' || end == nullptr || *end != '\0' || value == 0
       || value > maximum)
        return false;
    result = static_cast<uint32_t>(value);
    return true;
}

void Usage(const char* executable)
{
    std::cout
        << "Usage: " << executable
        << " [--device NAME] [--seconds N] [--output PATH]"
           " [--ready-file PATH] [--list]\n"
        << "  --device NAME  Input-device name fragment (default: "
           "Variasynth Stereo)\n"
        << "  --seconds N    Capture duration, 1..3600 (default: 30)\n"
        << "  --output PATH  Float32 stereo WAV path\n"
        << "  --ready-file PATH  Create an exclusive marker after input starts\n"
        << "  --list         List CoreAudio input devices and exit\n";
}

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
        else if(std::strcmp(argv[index], "--seconds") == 0)
        {
            if(index + 1 >= argc
               || !ParsePositive(argv[++index], 3600, options.seconds))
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
        else if(std::strcmp(argv[index], "--list") == 0)
            options.list_only = true;
        else if(std::strcmp(argv[index], "--help") == 0
                || std::strcmp(argv[index], "-h") == 0)
        {
            Usage(argv[0]);
            std::exit(EXIT_SUCCESS);
        }
        else
            return false;
    }
    return !(options.list_only && !options.ready_path.empty());
}

std::string FourCc(uint32_t value)
{
    char code[5] = {
        static_cast<char>((value >> 24U) & 0xffU),
        static_cast<char>((value >> 16U) & 0xffU),
        static_cast<char>((value >> 8U) & 0xffU),
        static_cast<char>(value & 0xffU),
        '\0',
    };
    return code;
}

bool IsSupportedPcm(const AudioStreamBasicDescription& format)
{
    if(format.mFormatID != kAudioFormatLinearPCM)
        return false;
    if((format.mFormatFlags & kAudioFormatFlagIsFloat) != 0)
        return format.mBitsPerChannel == 32
               || format.mBitsPerChannel == 64;
    if((format.mFormatFlags & kAudioFormatFlagIsSignedInteger) != 0)
        return format.mBitsPerChannel > 0
               && format.mBitsPerChannel <= 32;
    return false;
}

void PrintFormat(const AudioStreamBasicDescription& format,
                 uint32_t                           channels,
                 uint32_t                           buffer_frames)
{
    std::cout << std::fixed << std::setprecision(2)
              << "Nominal sample rate: " << format.mSampleRate << " Hz\n"
              << "Input channels: " << channels << '\n'
              << "HAL buffer size: " << buffer_frames << " frames\n"
              << "Stream format: " << FourCc(format.mFormatID) << ", "
              << format.mBitsPerChannel << " bits, "
              << format.mChannelsPerFrame << " channels, "
              << format.mBytesPerFrame << " bytes/frame, flags 0x"
              << std::hex << format.mFormatFlags << std::dec << '\n';
}

uint32_t FramesInBufferList(const AudioBufferList*            data,
                            const AudioStreamBasicDescription& format)
{
    if(data == nullptr || data->mNumberBuffers == 0
       || format.mBytesPerFrame == 0)
        return 0;

    uint32_t frames = std::numeric_limits<uint32_t>::max();
    bool     found  = false;
    for(UInt32 index = 0; index < data->mNumberBuffers; ++index)
    {
        const AudioBuffer& buffer = data->mBuffers[index];
        if(buffer.mData == nullptr || buffer.mDataByteSize == 0)
            continue;
        frames = std::min(
            frames,
            static_cast<uint32_t>(
                buffer.mDataByteSize / format.mBytesPerFrame));
        found = true;
    }
    return found ? frames : 0;
}

float IntegerSample(const uint8_t* bytes,
                    uint32_t       container_bytes,
                    uint32_t       valid_bits,
                    bool           high_aligned)
{
    uint32_t raw = 0;
    if(container_bytes == 1)
        raw = bytes[0];
    else if(container_bytes == 2)
        std::memcpy(&raw, bytes, 2);
    else if(container_bytes == 3)
        raw = static_cast<uint32_t>(bytes[0])
              | (static_cast<uint32_t>(bytes[1]) << 8U)
              | (static_cast<uint32_t>(bytes[2]) << 16U);
    else
        std::memcpy(&raw, bytes, 4);

    const uint32_t container_bits = container_bytes * 8U;
    if(high_aligned && valid_bits < container_bits)
        raw >>= container_bits - valid_bits;

    const uint32_t sign_bit = 1U << (valid_bits - 1U);
    int32_t signed_value;
    if((raw & sign_bit) != 0U)
    {
        const uint32_t mask
            = valid_bits == 32U ? 0xffffffffU : (1U << valid_bits) - 1U;
        signed_value = static_cast<int32_t>(raw | ~mask);
    }
    else
        signed_value = static_cast<int32_t>(raw);

    return static_cast<float>(
        static_cast<double>(signed_value)
        / static_cast<double>(uint64_t{1} << (valid_bits - 1U)));
}

float ReadSample(const AudioBufferList*             data,
                 const AudioStreamBasicDescription& format,
                 uint32_t                           frame,
                 uint32_t                           channel)
{
    if(data == nullptr)
        return 0.0f;

    const AudioBuffer* selected      = nullptr;
    uint32_t           local_channel = channel;
    for(UInt32 index = 0; index < data->mNumberBuffers; ++index)
    {
        const AudioBuffer& buffer = data->mBuffers[index];
        if(local_channel < buffer.mNumberChannels)
        {
            selected = &buffer;
            break;
        }
        local_channel -= buffer.mNumberChannels;
    }
    if(selected == nullptr || selected->mData == nullptr
       || selected->mNumberChannels == 0)
        return 0.0f;

    const bool noninterleaved
        = (format.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0;
    const uint32_t channels_in_frame
        = noninterleaved ? 1U : selected->mNumberChannels;
    const uint32_t container_bytes
        = format.mBytesPerFrame / channels_in_frame;
    const uint64_t offset
        = static_cast<uint64_t>(frame) * format.mBytesPerFrame
          + static_cast<uint64_t>(local_channel) * container_bytes;
    if(offset + container_bytes > selected->mDataByteSize)
        return 0.0f;

    const auto* bytes
        = static_cast<const uint8_t*>(selected->mData) + offset;
    if((format.mFormatFlags & kAudioFormatFlagIsFloat) != 0)
    {
        if(format.mBitsPerChannel == 32 && container_bytes >= 4)
        {
            float value = 0.0f;
            std::memcpy(&value, bytes, sizeof(value));
            return value;
        }
        if(format.mBitsPerChannel == 64 && container_bytes >= 8)
        {
            double value = 0.0;
            std::memcpy(&value, bytes, sizeof(value));
            return static_cast<float>(value);
        }
    }
    else if((format.mFormatFlags & kAudioFormatFlagIsSignedInteger) != 0
            && container_bytes <= 4)
    {
        return IntegerSample(
            bytes,
            container_bytes,
            format.mBitsPerChannel,
            (format.mFormatFlags & kAudioFormatFlagIsAlignedHigh) != 0);
    }
    return 0.0f;
}

OSStatus CaptureCallback(AudioObjectID,
                         const AudioTimeStamp*  now,
                         const AudioBufferList* input_data,
                         const AudioTimeStamp*  input_time,
                         AudioBufferList*,
                         const AudioTimeStamp*,
                         void* client_data)
{
    auto& state = *static_cast<CaptureState*>(client_data);
    const uint32_t frames
        = FramesInBufferList(input_data, state.format);
    if(frames == 0)
    {
        state.null_callbacks.fetch_add(1, std::memory_order_relaxed);
        return noErr;
    }

    const uint64_t frame_offset
        = state.sample_frames.load(std::memory_order_relaxed);
    const uint64_t capacity = state.samples.size() / 2U;
    const uint32_t copy_frames = static_cast<uint32_t>(
        std::min<uint64_t>(frames, capacity - std::min(capacity, frame_offset)));

    CallbackRecord record;
    record.frames       = copy_frames;
    record.buffer_count = input_data == nullptr ? 0 : input_data->mNumberBuffers;
    if(input_time != nullptr)
    {
        record.input_flags  = input_time->mFlags;
        record.input_sample = input_time->mSampleTime;
        record.input_host   = input_time->mHostTime;
    }
    if(now != nullptr)
    {
        record.now_flags = now->mFlags;
        record.now_host  = now->mHostTime;
    }

    float previous_left  = 0.0f;
    float previous_right = 0.0f;
    for(uint32_t frame = 0; frame < copy_frames; ++frame)
    {
        const float left = ReadSample(
            input_data, state.format, frame, 0);
        const float right
            = state.format.mChannelsPerFrame > 1
                  ? ReadSample(input_data, state.format, frame, 1)
                  : left;
        const uint64_t output = (frame_offset + frame) * 2U;
        state.samples[output]     = left;
        state.samples[output + 1] = right;

        if(frame == 0)
        {
            record.first_left  = left;
            record.first_right = right;
        }
        else
        {
            record.max_within_left
                = std::max(record.max_within_left,
                           std::fabs(left - previous_left));
            record.max_within_right
                = std::max(record.max_within_right,
                           std::fabs(right - previous_right));
        }
        previous_left  = left;
        previous_right = right;
    }
    if(copy_frames != 0)
    {
        record.last_left  = previous_left;
        record.last_right = previous_right;
    }

    state.sample_frames.store(
        frame_offset + copy_frames, std::memory_order_release);
    if(copy_frames < frames)
        state.dropped_frames.fetch_add(
            frames - copy_frames, std::memory_order_relaxed);
    if(copy_frames == 0)
        return noErr;

    const uint64_t record_index
        = state.record_count.load(std::memory_order_relaxed);
    if(record_index < state.records.size())
    {
        state.records[record_index] = record;
        state.record_count.store(
            record_index + 1U, std::memory_order_release);
    }
    else
        state.dropped_records.fetch_add(1, std::memory_order_relaxed);

    return noErr;
}

void WriteLe16(std::ostream& output, uint16_t value)
{
    const uint8_t bytes[2] = {
        static_cast<uint8_t>(value & 0xffU),
        static_cast<uint8_t>((value >> 8U) & 0xffU),
    };
    output.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void WriteLe32(std::ostream& output, uint32_t value)
{
    const uint8_t bytes[4] = {
        static_cast<uint8_t>(value & 0xffU),
        static_cast<uint8_t>((value >> 8U) & 0xffU),
        static_cast<uint8_t>((value >> 16U) & 0xffU),
        static_cast<uint8_t>((value >> 24U) & 0xffU),
    };
    output.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

bool WriteFloatWav(const std::string&        path,
                   const std::vector<float>& samples,
                   uint64_t                  frames,
                   uint32_t                  sample_rate)
{
    if(frames > (std::numeric_limits<uint32_t>::max() - 36U) / 8U)
    {
        std::cerr << "Capture is too large for a RIFF WAV file\n";
        return false;
    }

    std::ofstream output(path, std::ios::binary);
    if(!output)
    {
        std::cerr << "Cannot open WAV output: " << path << '\n';
        return false;
    }

    const uint32_t data_bytes = static_cast<uint32_t>(frames * 8U);
    output.write("RIFF", 4);
    WriteLe32(output, 36U + data_bytes);
    output.write("WAVE", 4);
    output.write("fmt ", 4);
    WriteLe32(output, 16);
    WriteLe16(output, 3);
    WriteLe16(output, 2);
    WriteLe32(output, sample_rate);
    WriteLe32(output, sample_rate * 8U);
    WriteLe16(output, 8);
    WriteLe16(output, 32);
    output.write("data", 4);
    WriteLe32(output, data_bytes);
    output.write(reinterpret_cast<const char*>(samples.data()), data_bytes);
    return static_cast<bool>(output);
}

uint64_t HostTicksToNanos(uint64_t ticks)
{
    mach_timebase_info_data_t info = {};
    mach_timebase_info(&info);
    const long double nanoseconds
        = static_cast<long double>(ticks) * info.numer / info.denom;
    return static_cast<uint64_t>(nanoseconds);
}

struct Analysis
{
    uint64_t sample_time_gaps       = 0;
    double   largest_sample_gap     = 0.0;
    double   largest_host_residual_us = 0.0;
    double   largest_now_residual_us = 0.0;
    float    maximum_boundary_left  = 0.0f;
    float    maximum_boundary_right = 0.0f;
    float    maximum_within_left    = 0.0f;
    float    maximum_within_right   = 0.0f;
    uint64_t boundary_over_002      = 0;
    uint64_t boundary_over_005      = 0;
    uint64_t boundary_over_010      = 0;
};

double HostResidualUs(uint64_t current,
                      uint64_t previous,
                      uint32_t previous_frames,
                      double   sample_rate)
{
    if(current == 0 || previous == 0 || current < previous)
        return 0.0;
    const double actual_us
        = static_cast<double>(HostTicksToNanos(current - previous)) / 1000.0;
    const double expected_us
        = static_cast<double>(previous_frames) * 1000000.0 / sample_rate;
    return actual_us - expected_us;
}

Analysis WriteCallbackCsv(const std::string&                 path,
                          const std::vector<CallbackRecord>& records,
                          uint64_t                           count,
                          double                             sample_rate)
{
    std::ofstream output(path);
    if(!output)
    {
        std::cerr << "Cannot open callback log: " << path << '\n';
        return {};
    }

    output
        << "index,frames,buffers,input_sample_time,sample_gap_frames,"
           "input_host_time,input_host_residual_us,now_host_time,"
           "now_host_residual_us,boundary_delta_left,boundary_delta_right,"
           "within_delta_left,within_delta_right,input_flags,now_flags\n";

    Analysis analysis;
    output << std::setprecision(12);
    for(uint64_t index = 0; index < count; ++index)
    {
        const CallbackRecord& current = records[index];
        double sample_gap = 0.0;
        double input_host_residual_us = 0.0;
        double now_host_residual_us   = 0.0;
        float  boundary_left          = 0.0f;
        float  boundary_right         = 0.0f;

        if(index != 0)
        {
            const CallbackRecord& previous = records[index - 1];
            const bool sample_times_valid
                = (current.input_flags & kAudioTimeStampSampleTimeValid) != 0
                  && (previous.input_flags
                      & kAudioTimeStampSampleTimeValid)
                         != 0;
            if(sample_times_valid)
            {
                sample_gap = current.input_sample
                             - (previous.input_sample + previous.frames);
                if(std::fabs(sample_gap) > 0.5)
                {
                    ++analysis.sample_time_gaps;
                    if(std::fabs(sample_gap)
                       > std::fabs(analysis.largest_sample_gap))
                        analysis.largest_sample_gap = sample_gap;
                }
            }

            input_host_residual_us = HostResidualUs(current.input_host,
                                                    previous.input_host,
                                                    previous.frames,
                                                    sample_rate);
            now_host_residual_us = HostResidualUs(current.now_host,
                                                  previous.now_host,
                                                  previous.frames,
                                                  sample_rate);
            analysis.largest_host_residual_us
                = std::max(analysis.largest_host_residual_us,
                           std::fabs(input_host_residual_us));
            analysis.largest_now_residual_us
                = std::max(analysis.largest_now_residual_us,
                           std::fabs(now_host_residual_us));

            boundary_left
                = std::fabs(current.first_left - previous.last_left);
            boundary_right
                = std::fabs(current.first_right - previous.last_right);
            analysis.maximum_boundary_left
                = std::max(analysis.maximum_boundary_left, boundary_left);
            analysis.maximum_boundary_right
                = std::max(analysis.maximum_boundary_right, boundary_right);
            const float boundary = std::max(boundary_left, boundary_right);
            if(boundary > 0.02f)
                ++analysis.boundary_over_002;
            if(boundary > 0.05f)
                ++analysis.boundary_over_005;
            if(boundary > 0.10f)
                ++analysis.boundary_over_010;
        }

        analysis.maximum_within_left
            = std::max(analysis.maximum_within_left,
                       current.max_within_left);
        analysis.maximum_within_right
            = std::max(analysis.maximum_within_right,
                       current.max_within_right);

        output << index << ',' << current.frames << ','
               << current.buffer_count << ',' << current.input_sample << ','
               << sample_gap << ',' << current.input_host << ','
               << input_host_residual_us << ',' << current.now_host << ','
               << now_host_residual_us << ',' << boundary_left << ','
               << boundary_right << ',' << current.max_within_left << ','
               << current.max_within_right << ",0x" << std::hex
               << current.input_flags << ",0x" << current.now_flags
               << std::dec << '\n';
    }
    return analysis;
}

int RunCapture(const Options& options)
{
    const AudioDeviceID device = FindInputDevice(options.device_name);
    if(device == kAudioObjectUnknown)
    {
        std::cerr << "No CoreAudio input device contains: "
                  << options.device_name << '\n';
        ListInputDevices();
        return EXIT_FAILURE;
    }

    Float64 nominal_sample_rate = 0.0;
    UInt32  size                = sizeof(nominal_sample_rate);
    if(!GetProperty(device,
                    kAudioDevicePropertyNominalSampleRate,
                    kAudioObjectPropertyScopeGlobal,
                    &nominal_sample_rate,
                    size))
        return EXIT_FAILURE;

    AudioStreamBasicDescription format = {};
    size = sizeof(format);
    if(!GetProperty(device,
                    kAudioDevicePropertyStreamFormat,
                    kAudioDevicePropertyScopeInput,
                    &format,
                    size))
        return EXIT_FAILURE;

    UInt32 buffer_frames = 0;
    size                 = sizeof(buffer_frames);
    if(!GetProperty(device,
                    kAudioDevicePropertyBufferFrameSize,
                    kAudioObjectPropertyScopeGlobal,
                    &buffer_frames,
                    size))
        return EXIT_FAILURE;

    const uint32_t input_channels = InputChannelCount(device);
    PrintFormat(format, input_channels, buffer_frames);
    if(input_channels == 0 || format.mChannelsPerFrame == 0)
    {
        std::cerr << "Selected device has no usable input channels\n";
        return EXIT_FAILURE;
    }
    if(!IsSupportedPcm(format))
    {
        std::cerr << "Only Float32, Float64, and signed integer linear PCM "
                     "are supported\n";
        return EXIT_FAILURE;
    }

    CaptureState state;
    state.format = format;
    constexpr uint32_t kTeardownMarginSeconds = 2;
    const uint64_t capacity_frames
        = static_cast<uint64_t>(
              std::ceil(nominal_sample_rate
                        * (options.seconds + kTeardownMarginSeconds)))
          + std::max<uint32_t>(buffer_frames * 8U, 8192U);
    state.samples.resize(
        static_cast<std::size_t>(capacity_frames * 2U), 0.0f);
    const uint64_t callback_capacity
        = static_cast<uint64_t>(options.seconds) * 4000U + 8192U;
    state.records.resize(static_cast<std::size_t>(callback_capacity));

    AudioDeviceIOProcID io_proc = nullptr;
    OSStatus status = AudioDeviceCreateIOProcID(
        device, CaptureCallback, &state, &io_proc);
    if(status != noErr)
    {
        std::cerr << "AudioDeviceCreateIOProcID failed: "
                  << StatusText(status) << '\n';
        return EXIT_FAILURE;
    }

    status = AudioDeviceStart(device, io_proc);
    if(status != noErr)
    {
        std::cerr << "AudioDeviceStart failed: " << StatusText(status)
                  << '\n';
        AudioDeviceDestroyIOProcID(device, io_proc);
        return EXIT_FAILURE;
    }

    if(!variasynth::tools::SignalReady(options.ready_path))
    {
        std::cerr << "Audio readiness file could not be created\n";
        AudioDeviceStop(device, io_proc);
        AudioDeviceDestroyIOProcID(device, io_proc);
        return EXIT_FAILURE;
    }

    std::cout << "Capturing for " << options.seconds
              << " seconds; no settings are being changed...\n";
    std::this_thread::sleep_for(std::chrono::seconds(options.seconds));

    const OSStatus stop_status = AudioDeviceStop(device, io_proc);
    const OSStatus destroy_status
        = AudioDeviceDestroyIOProcID(device, io_proc);
    if(stop_status != noErr)
        std::cerr << "AudioDeviceStop failed: " << StatusText(stop_status)
                  << '\n';
    if(destroy_status != noErr)
        std::cerr << "AudioDeviceDestroyIOProcID failed: "
                  << StatusText(destroy_status) << '\n';

    const uint64_t frames
        = state.sample_frames.load(std::memory_order_acquire);
    const uint64_t records
        = state.record_count.load(std::memory_order_acquire);
    const uint32_t wav_sample_rate
        = static_cast<uint32_t>(std::llround(nominal_sample_rate));
    if(!WriteFloatWav(
           options.output_path, state.samples, frames, wav_sample_rate))
        return EXIT_FAILURE;

    const std::string csv_path = options.output_path + ".callbacks.csv";
    const Analysis analysis = WriteCallbackCsv(
        csv_path, state.records, records, nominal_sample_rate);
    const auto sample_analysis = variasynth::tools::AnalyzeStereoCapture(
        state.samples.data(), frames);

    std::map<uint32_t, uint64_t> frame_counts;
    for(uint64_t index = 0; index < records; ++index)
        ++frame_counts[state.records[index].frames];

    std::cout << std::fixed << std::setprecision(6)
              << "Captured frames: " << frames << " ("
              << frames / nominal_sample_rate << " seconds)\n"
              << "Callbacks: " << records << '\n'
              << "Callback frame counts:";
    for(const auto& item : frame_counts)
        std::cout << ' ' << item.first << ':' << item.second;
    std::cout << '\n'
              << "Sample-time gaps (>0.5 frame): "
              << analysis.sample_time_gaps << ", largest signed gap "
              << analysis.largest_sample_gap << " frames\n"
              << "Largest input-timestamp residual: "
              << analysis.largest_host_residual_us << " us\n"
              << "Largest callback-wakeup residual: "
              << analysis.largest_now_residual_us << " us\n"
              << "Maximum within-callback delta L/R: "
              << analysis.maximum_within_left << " / "
              << analysis.maximum_within_right << '\n'
              << "Maximum callback-boundary delta L/R: "
              << analysis.maximum_boundary_left << " / "
              << analysis.maximum_boundary_right << '\n'
              << "Boundaries over 0.02 / 0.05 / 0.10: "
              << analysis.boundary_over_002 << " / "
              << analysis.boundary_over_005 << " / "
              << analysis.boundary_over_010 << '\n'
              << "Finite samples L/R: "
              << sample_analysis.left.finite_samples << " / "
              << sample_analysis.right.finite_samples << '\n'
              << "Non-finite samples L/R: "
              << sample_analysis.left.non_finite_samples << " / "
              << sample_analysis.right.non_finite_samples << '\n'
              << "Peak absolute L/R: "
              << sample_analysis.left.peak_absolute << " / "
              << sample_analysis.right.peak_absolute << '\n'
              << "RMS L/R: " << sample_analysis.left.rms << " / "
              << sample_analysis.right.rms << '\n'
              << "DC mean L/R: " << sample_analysis.left.dc_mean << " / "
              << sample_analysis.right.dc_mean << '\n'
              << "Capture-domain samples over 0.92 L/R: "
              << sample_analysis.left.over_092_samples << " / "
              << sample_analysis.right.over_092_samples << '\n'
              << "Full-scale samples (abs >= 1.0) L/R: "
              << sample_analysis.left.full_scale_samples << " / "
              << sample_analysis.right.full_scale_samples << '\n'
              << "Exact-zero samples L/R: "
              << sample_analysis.left.exact_zero_samples << " / "
              << sample_analysis.right.exact_zero_samples << '\n'
              << "Null callbacks: "
              << state.null_callbacks.load(std::memory_order_relaxed)
              << "; capture-overflow frames/records: "
              << state.dropped_frames.load(std::memory_order_relaxed) << " / "
              << state.dropped_records.load(std::memory_order_relaxed) << '\n'
              << "WAV: " << options.output_path << '\n'
              << "Callback log: " << csv_path << '\n';
    return stop_status == noErr && destroy_status == noErr ? EXIT_SUCCESS
                                                           : EXIT_FAILURE;
}

} // namespace

int main(int argc, char** argv)
{
    Options options;
    if(!ParseOptions(argc, argv, options))
    {
        Usage(argv[0]);
        return EXIT_FAILURE;
    }
    if(options.list_only)
    {
        ListInputDevices();
        return EXIT_SUCCESS;
    }
    return RunCapture(options);
}
