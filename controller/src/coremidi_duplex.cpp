#include "coremidi_duplex.hpp"

#include <CoreFoundation/CoreFoundation.h>

#include <cstring>

namespace variasynth
{
namespace controller
{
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
    if(endpoint == 0
       || MIDIObjectGetStringProperty(
              endpoint, kMIDIPropertyDisplayName, &name)
              != noErr)
        return {};
    const std::string result = ToUtf8(name);
    CFRelease(name);
    return result;
}

uint32_t MatchingEndpointCount(bool source, const std::string& fragment)
{
    const ItemCount count = source ? MIDIGetNumberOfSources()
                                   : MIDIGetNumberOfDestinations();
    uint32_t matches = 0U;
    for(ItemCount index = 0U; index < count; ++index)
    {
        const MIDIEndpointRef endpoint
            = source ? MIDIGetSource(index) : MIDIGetDestination(index);
        if(endpoint != 0
           && EndpointName(endpoint).find(fragment) != std::string::npos)
            ++matches;
    }
    return matches;
}

MIDIEndpointRef FindEndpoint(bool source,
                             const std::string& fragment,
                             uint32_t wanted_occurrence,
                             std::string* found_name,
                             uint32_t* found_index)
{
    const ItemCount count = source ? MIDIGetNumberOfSources()
                                   : MIDIGetNumberOfDestinations();
    uint32_t occurrence = 0U;
    for(ItemCount index = 0U; index < count; ++index)
    {
        const MIDIEndpointRef endpoint
            = source ? MIDIGetSource(index) : MIDIGetDestination(index);
        const std::string name = EndpointName(endpoint);
        if(endpoint == 0 || name.find(fragment) == std::string::npos)
            continue;
        ++occurrence;
        if(occurrence != wanted_occurrence)
            continue;
        if(found_name != nullptr)
            *found_name = name;
        if(found_index != nullptr)
            *found_index = static_cast<uint32_t>(index);
        return endpoint;
    }
    return 0;
}

} // namespace

bool BuildCoreMidiPacketList(const uint8_t* bytes,
                             std::size_t size,
                             uint8_t* storage,
                             std::size_t storage_size,
                             MIDIPacketList** output)
{
    if(bytes == nullptr || size == 0U
       || size > kCoreMidiPacketStorageBytes || storage == nullptr
       || storage_size < sizeof(MIDIPacketList) || output == nullptr)
        return false;

    const bool system_exclusive = bytes[0] == 0xf0U;
    if(system_exclusive && bytes[size - 1U] != 0xf7U)
        return false;

    std::memset(storage, 0, storage_size);
    auto* packet_list = reinterpret_cast<MIDIPacketList*>(storage);
    packet_list->numPackets = 0U;
    MIDIPacket* packet = &packet_list->packet[0];
    std::size_t offset = 0U;
    while(offset < size)
    {
        const std::size_t remaining = size - offset;
        const std::size_t count
            = system_exclusive && remaining > kCoreMidiSysExChunkBytes
                  ? kCoreMidiSysExChunkBytes
                  : remaining;
        const auto* packet_bytes
            = reinterpret_cast<const uint8_t*>(packet);
        const std::size_t packet_offset
            = static_cast<std::size_t>(packet_bytes - storage);
        const std::size_t header_bytes = offsetof(MIDIPacket, data);
        if(packet_offset > storage_size
           || header_bytes > storage_size - packet_offset
           || count > storage_size - packet_offset - header_bytes)
            return false;

        packet->timeStamp = 0U;
        packet->length = static_cast<UInt16>(count);
        std::memcpy(packet->data, bytes + offset, count);
        ++packet_list->numPackets;
        offset += count;
        if(offset < size)
            packet = MIDIPacketNext(packet);
    }
    *output = packet_list;
    return true;
}

CoreMidiDuplex::~CoreMidiDuplex()
{
    Close();
}

CoreMidiOpenResult CoreMidiDuplex::Open(const std::string& device_name,
                                        uint32_t occurrence,
                                        bool require_unique,
                                        CoreMidiEndpointInfo* info)
{
    Close();
    if(device_name.empty() || occurrence == 0U)
        return CoreMidiOpenResult::InvalidSelection;

    const uint32_t source_matches
        = MatchingEndpointCount(true, device_name);
    const uint32_t destination_matches
        = MatchingEndpointCount(false, device_name);
    if(source_matches == 0U || destination_matches == 0U)
        return CoreMidiOpenResult::NoMatchingEndpoint;
    if(require_unique
       && (source_matches != 1U || destination_matches != 1U))
        return CoreMidiOpenResult::AmbiguousEndpoint;

    CoreMidiEndpointInfo resolved;
    source_ = FindEndpoint(true,
                           device_name,
                           occurrence,
                           &resolved.source_name,
                           &resolved.source_index);
    destination_ = FindEndpoint(false,
                                device_name,
                                occurrence,
                                &resolved.destination_name,
                                &resolved.destination_index);
    if(source_ == 0 || destination_ == 0)
    {
        Close();
        return CoreMidiOpenResult::NoMatchingEndpoint;
    }

    if(MIDIClientCreate(CFSTR("Variasynth State Transport"),
                        nullptr,
                        nullptr,
                        &client_)
           != noErr
       || MIDIInputPortCreate(client_,
                              CFSTR("Variasynth State Input"),
                              ReadCallback,
                              this,
                              &input_port_)
              != noErr
       || MIDIOutputPortCreate(client_,
                               CFSTR("Variasynth State Output"),
                               &output_port_)
              != noErr
       || MIDIPortConnectSource(input_port_, source_, this) != noErr)
    {
        Close();
        return CoreMidiOpenResult::PortFailure;
    }

    if(info != nullptr)
        *info = resolved;
    return CoreMidiOpenResult::Ready;
}

void CoreMidiDuplex::Close()
{
    if(input_port_ != 0)
    {
        if(source_ != 0)
            MIDIPortDisconnectSource(input_port_, source_);
        MIDIPortDispose(input_port_);
    }
    if(output_port_ != 0)
        MIDIPortDispose(output_port_);
    if(client_ != 0)
        MIDIClientDispose(client_);

    client_ = 0;
    input_port_ = 0;
    output_port_ = 0;
    source_ = 0;
    destination_ = 0;
    decoder_.Reset();
    completed_.ConsumerDiscardAll();
    rejected_.store(0U, std::memory_order_release);
}

bool CoreMidiDuplex::EndpointsStillMatch(
    const std::string& device_name,
    uint32_t occurrence,
    bool require_unique) const
{
    if(!IsOpen() || device_name.empty() || occurrence == 0U)
        return false;
    if(require_unique
       && (MatchingEndpointCount(true, device_name) != 1U
           || MatchingEndpointCount(false, device_name) != 1U))
        return false;
    return FindEndpoint(true,
                        device_name,
                        occurrence,
                        nullptr,
                        nullptr)
               == source_
           && FindEndpoint(false,
                           device_name,
                           occurrence,
                           nullptr,
                           nullptr)
                  == destination_;
}

bool CoreMidiDuplex::Send(const protocol::Frame& frame)
{
    protocol::SysExMessage message;
    return protocol::EncodeSysEx(frame, &message)
           && SendBytes(message.bytes.data(), message.size);
}

bool CoreMidiDuplex::SendBytes(const uint8_t* bytes, std::size_t size)
{
    alignas(MIDIPacketList)
        uint8_t packet_storage[kCoreMidiPacketStorageBytes] = {};
    MIDIPacketList* packet_list = nullptr;
    return IsOpen()
           && BuildCoreMidiPacketList(bytes,
                                      size,
                                      packet_storage,
                                      sizeof(packet_storage),
                                      &packet_list)
           && MIDISend(output_port_, destination_, packet_list) == noErr;
}

bool CoreMidiDuplex::PopFrame(protocol::Frame* output)
{
    return output != nullptr && completed_.Pop(*output);
}

bool CoreMidiDuplex::WaitForFrame(
    protocol::Frame* output,
    const std::chrono::steady_clock::time_point& deadline)
{
    if(output == nullptr)
        return false;
    std::unique_lock<std::mutex> lock(wait_mutex_);
    while(!completed_.Pop(*output))
    {
        if(wake_.wait_until(lock, deadline) == std::cv_status::timeout
           && !completed_.Pop(*output))
            return false;
    }
    return true;
}

void CoreMidiDuplex::ReadCallback(const MIDIPacketList* packet_list,
                                  void*,
                                  void* source_context)
{
    if(packet_list == nullptr || source_context == nullptr)
        return;
    auto* receiver = static_cast<CoreMidiDuplex*>(source_context);
    const MIDIPacket* packet = &packet_list->packet[0];
    // Written only when Feed reports a complete frame, so one instance
    // serves the whole callback instead of being zeroed for every byte.
    protocol::Frame completed;
    for(UInt32 packet_index = 0U;
        packet_index < packet_list->numPackets;
        ++packet_index)
    {
        for(UInt16 byte_index = 0U; byte_index < packet->length; ++byte_index)
        {
            const auto result = receiver->decoder_.Feed(
                packet->data[byte_index], &completed);
            if(result == protocol::StreamResult::Complete)
            {
                bool queued = false;
                {
                    // Pair publication with WaitForFrame's mutex so a wake
                    // cannot be lost between its empty check and wait.
                    std::lock_guard<std::mutex> lock(receiver->wait_mutex_);
                    queued = receiver->completed_.Push(completed);
                }
                if(!queued)
                    receiver->rejected_.fetch_add(
                        1U, std::memory_order_relaxed);
                receiver->wake_.notify_one();
            }
            else if(result == protocol::StreamResult::Rejected)
                receiver->rejected_.fetch_add(1U,
                                              std::memory_order_relaxed);
        }
        packet = MIDIPacketNext(packet);
    }
}

} // namespace controller
} // namespace variasynth
