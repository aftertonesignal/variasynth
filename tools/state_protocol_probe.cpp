#include "coremidi_duplex.hpp"
#include "engine/factory_defaults.hpp"
#include "protocol/device_endpoint.hpp"
#include "protocol_session.hpp"
#include "read_only_transport_probe.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>

namespace
{

namespace protocol = variasynth::protocol;
namespace controller = variasynth::controller;

struct Options
{
    std::string device_name;
    uint32_t    device_occurrence   = 0U;
    uint32_t    timeout_seconds     = 5U;
    bool        no_op_update          = false;
    bool        active_no_op_update   = false;
    bool        maximum_inbound_probe = false;
    bool        inbound_payload_probe = false;
    uint32_t    inbound_payload_bytes = 0U;
    bool        panic                 = false;
    bool        self_test             = false;
};

bool ParseUint32(const char* text, uint32_t* output)
{
    if(text == nullptr || output == nullptr || text[0] == '\0')
        return false;
    char* end = nullptr;
    const unsigned long value = std::strtoul(text, &end, 10);
    if(end == nullptr || *end != '\0' || value > 0xffffffffUL)
        return false;
    *output = static_cast<uint32_t>(value);
    return true;
}

bool ParseOptions(int argc, char** argv, Options* output)
{
    if(output == nullptr)
        return false;
    Options options;
    for(int index = 1; index < argc; ++index)
    {
        if(std::strcmp(argv[index], "--self-test") == 0)
            options.self_test = true;
        else if(std::strcmp(argv[index], "--device") == 0)
        {
            if(index + 1 >= argc)
                return false;
            options.device_name = argv[++index];
        }
        else if(std::strcmp(argv[index], "--device-occurrence") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], &options.device_occurrence)
               || options.device_occurrence == 0U
               || options.device_occurrence > 32U)
                return false;
        }
        else if(std::strcmp(argv[index], "--timeout") == 0)
        {
            if(index + 1 >= argc
               || !ParseUint32(argv[++index], &options.timeout_seconds)
               || options.timeout_seconds == 0U
               || options.timeout_seconds > 60U)
                return false;
        }
        else if(std::strcmp(argv[index], "--no-op-update") == 0)
        {
            if(index + 1 >= argc
               || std::strcmp(argv[++index], "CONFIRM_IDENTICAL_STATE") != 0)
                return false;
            options.no_op_update = true;
        }
        else if(std::strcmp(argv[index], "--active-no-op-update") == 0)
        {
            if(index + 1 >= argc
               || std::strcmp(argv[++index],
                              "CONFIRM_ACTIVE_IDENTICAL_STATE")
                      != 0)
                return false;
            options.active_no_op_update = true;
        }
        else if(std::strcmp(argv[index], "--maximum-inbound-probe") == 0)
        {
            if(index + 1 >= argc
               || std::strcmp(argv[++index],
                              "CONFIRM_READ_ONLY_MAXIMUM_FRAME")
                      != 0)
                return false;
            options.maximum_inbound_probe = true;
        }
        else if(std::strcmp(argv[index], "--inbound-payload-probe") == 0)
        {
            if(index + 2 >= argc
               || !ParseUint32(argv[++index],
                               &options.inbound_payload_bytes)
               || options.inbound_payload_bytes
                      > protocol::kMaximumPayloadBytes
               || std::strcmp(argv[++index],
                              "CONFIRM_READ_ONLY_PAYLOAD")
                      != 0)
                return false;
            options.inbound_payload_probe = true;
        }
        else if(std::strcmp(argv[index], "--panic") == 0)
            options.panic = true;
        else
            return false;
    }
    if(options.self_test)
    {
        if(argc != 2)
            return false;
    }
    else
    {
        const unsigned selected_modes
            = static_cast<unsigned>(options.no_op_update)
              + static_cast<unsigned>(options.active_no_op_update)
              + static_cast<unsigned>(options.maximum_inbound_probe)
              + static_cast<unsigned>(options.inbound_payload_probe)
              + static_cast<unsigned>(options.panic);
        if(options.device_name.empty() || options.device_occurrence == 0U
           || selected_modes > 1U)
            return false;
    }
    *output = options;
    return true;
}

static constexpr uint32_t kInitialAllNotesOffMilliseconds = 250U;
static constexpr uint32_t kPreUpdateHoldMilliseconds = 2250U;
static constexpr uint32_t kPostUpdateHoldMilliseconds = 3000U;
static constexpr uint32_t kCleanupMilliseconds = 2000U;
static constexpr uint32_t kActiveScheduledMilliseconds
    = kInitialAllNotesOffMilliseconds + kPreUpdateHoldMilliseconds
      + kPostUpdateHoldMilliseconds + kCleanupMilliseconds;

static_assert(kActiveScheduledMilliseconds == 7500U,
              "active publication schedule must remain exact");

void Pause(uint32_t milliseconds)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

template <typename Midi>
bool SendAllNotesOff(Midi& midi)
{
    static constexpr uint8_t messages[] = {
        0xb0U, 123U, 0U,
        0xb1U, 123U, 0U,
        0xb2U, 123U, 0U,
        0xb3U, 123U, 0U,
    };
    return midi.SendBytes(messages, sizeof(messages));
}

template <typename Midi>
bool SendActiveNotes(Midi& midi)
{
    static constexpr uint8_t messages[] = {
        0x90U, 48U, 104U,
        0x91U, 36U, 107U,
        0x92U, 67U, 110U,
        0x93U, 72U, 113U,
        0x90U, 60U, 104U,
        0x91U, 43U, 107U,
        0x92U, 74U, 110U,
        0x93U, 79U, 113U,
    };
    return midi.SendBytes(messages, sizeof(messages));
}

template <typename Midi>
bool SendGlobalPanic(Midi& midi)
{
    static constexpr uint8_t messages[] = {
        0xb0U, 120U, 0U,
        0xb0U, 123U, 0U,
        0xb1U, 123U, 0U,
        0xb2U, 123U, 0U,
        0xb3U, 123U, 0U,
    };
    return midi.SendBytes(messages, sizeof(messages));
}

template <typename Midi>
class PanicGuard
{
  public:
    explicit PanicGuard(Midi& midi) : midi_(&midi) {}

    ~PanicGuard()
    {
        if(armed_)
            SendGlobalPanic(*midi_);
    }

    void Arm() { armed_ = true; }

    bool Cleanup()
    {
        if(!armed_)
            return true;
        if(!SendGlobalPanic(*midi_))
            return false;
        armed_ = false;
        return true;
    }

  private:
    Midi* midi_ = nullptr;
    bool  armed_ = false;
};

bool Exchange(controller::ProtocolSession* session,
              protocol::DeviceEndpoint*    endpoint,
              const protocol::Frame&       request,
              protocol::Frame*             outgoing)
{
    protocol::Frame response;
    return session != nullptr && endpoint != nullptr && outgoing != nullptr
           && endpoint->HandleRequest(request, &response)
           && session->Handle(response, outgoing)
                  != controller::ProtocolSessionResult::Fault;
}

bool SelfTest()
{
    variasynth::PerformanceState state;
    for(uint8_t part = 0U; part < 4U; ++part)
        state.programs[part] = variasynth::MakeFactoryDefaultProgram(part);
    state.stereo_motion = {};

    protocol::DeviceEndpoint endpoint(state, 12U);
    controller::ProtocolSession session;
    protocol::Frame request;
    protocol::Frame outgoing;
    if(!session.Connect(&request)
       || !Exchange(&session, &endpoint, request, &outgoing)
       || !Exchange(&session, &endpoint, outgoing, &request)
       || session.State() != controller::ProtocolSessionState::Ready
       || session.Revision() != 12U
       || !session.BeginPerformanceUpdate(session.Snapshot(), &request)
       || !Exchange(&session, &endpoint, request, &outgoing)
       || session.State() != controller::ProtocolSessionState::Ready
       || session.Revision() != 13U
       || protocol::PerformanceFingerprint(session.Snapshot())
              != protocol::PerformanceFingerprint(state))
        return false;

    protocol::SysExMessage message;
    protocol::SysExStreamDecoder decoder;
    protocol::Frame decoded;
    if(!protocol::EncodeSysEx(request, &message))
        return false;
    protocol::StreamResult result = protocol::StreamResult::Ignored;
    for(std::size_t index = 0U; index < message.size; ++index)
        result = decoder.Feed(message.bytes[index], &decoded);
    if(result != protocol::StreamResult::Complete
       || decoded.transaction_id != request.transaction_id
       || decoded.type != request.type)
        return false;

    protocol::Frame maximum_probe;
    std::size_t maximum_probe_size = 0U;
    protocol::Frame maximum_response;
    const uint32_t maximum_transaction
        = controller::kReadOnlyTransportProbeTransaction;
    if(!controller::MakeReadOnlyInboundPayloadProbe(
           maximum_transaction,
           protocol::kMaximumPayloadBytes,
           &maximum_probe,
           &maximum_probe_size)
       || maximum_probe_size != protocol::kMaximumSysExBytes
       || !endpoint.HandleRequest(maximum_probe, &maximum_response)
       || !controller::IsExpectedReadOnlyInboundProbeResponse(
           maximum_response, maximum_transaction, endpoint.Revision())
       || endpoint.Revision() != 13U
       || protocol::PerformanceFingerprint(endpoint.State())
              != protocol::PerformanceFingerprint(state))
        return false;

    protocol::SysExMessage maximum_message;
    alignas(MIDIPacketList)
        uint8_t packet_storage[controller::kCoreMidiPacketStorageBytes] = {};
    MIDIPacketList* packet_list = nullptr;
    const bool maximum_encoded
        = protocol::EncodeSysEx(maximum_probe, &maximum_message);
    const bool packet_list_built
        = maximum_encoded
          && controller::BuildCoreMidiPacketList(maximum_message.bytes.data(),
                                                 maximum_message.size,
                                                 packet_storage,
                                                 sizeof(packet_storage),
                                                 &packet_list);
    if(!maximum_encoded || !packet_list_built || packet_list == nullptr
       || packet_list->numPackets != 4U)
    {
        std::cerr << "CoreMIDI packet-list self-test failed: encoded="
                  << maximum_encoded << " built=" << packet_list_built
                  << " packets="
                  << (packet_list == nullptr ? 0U
                                             : packet_list->numPackets)
                  << '\n';
        return false;
    }
    const MIDIPacket* packet = &packet_list->packet[0];
    std::size_t reconstructed = 0U;
    for(UInt32 index = 0U; index < packet_list->numPackets; ++index)
    {
        const UInt16 expected = index < 3U
                                    ? 255U
                                    : static_cast<UInt16>(
                                        protocol::kMaximumSysExBytes
                                        - 765U);
        if(packet->length != expected
           || std::memcmp(maximum_message.bytes.data() + reconstructed,
                          packet->data,
                          packet->length)
                  != 0)
        {
            std::cerr << "CoreMIDI packet-list chunk mismatch: index="
                      << index << " length=" << packet->length
                      << " expected=" << expected << '\n';
            return false;
        }
        reconstructed += packet->length;
        packet = MIDIPacketNext(packet);
    }
    if(reconstructed != maximum_message.size)
        return false;

    struct FakeMidi
    {
        bool SendBytes(const uint8_t* source, std::size_t source_size)
        {
            if(source == nullptr || source_size > sizeof(bytes))
                return false;
            std::memcpy(bytes, source, source_size);
            size = source_size;
            ++send_count;
            return true;
        }

        uint8_t     bytes[32] = {};
        std::size_t size = 0U;
        uint32_t    send_count = 0U;
    };

    FakeMidi fake;
    if(!SendAllNotesOff(fake) || fake.size != 12U || fake.bytes[0] != 0xb0U
       || fake.bytes[9] != 0xb3U || fake.bytes[10] != 123U)
        return false;
    if(!SendActiveNotes(fake) || fake.size != 24U
       || fake.bytes[0] != 0x90U || fake.bytes[1] != 48U
       || fake.bytes[21] != 0x93U || fake.bytes[22] != 79U)
        return false;
    if(!SendGlobalPanic(fake) || fake.size != 15U
       || fake.bytes[0] != 0xb0U || fake.bytes[1] != 120U
       || fake.bytes[12] != 0xb3U || fake.bytes[13] != 123U)
        return false;

    FakeMidi guarded;
    {
        PanicGuard<FakeMidi> guard(guarded);
        guard.Arm();
    }
    if(guarded.send_count != 1U || guarded.size != 15U
       || guarded.bytes[1] != 120U)
        return false;

    FakeMidi cleaned;
    {
        PanicGuard<FakeMidi> guard(cleaned);
        guard.Arm();
        if(!guard.Cleanup())
            return false;
    }
    if(cleaned.send_count != 1U || cleaned.size != 15U)
        return false;

    char program[] = "state_protocol_probe";
    char device_flag[] = "--device";
    char device[] = "Loopback";
    char occurrence_flag[] = "--device-occurrence";
    char occurrence[] = "1";
    char active_flag[] = "--active-no-op-update";
    char active_confirmation[] = "CONFIRM_ACTIVE_IDENTICAL_STATE";
    char* active_arguments[] = {
        program,
        device_flag,
        device,
        occurrence_flag,
        occurrence,
        active_flag,
        active_confirmation,
    };
    Options parsed;
    if(!ParseOptions(7, active_arguments, &parsed)
       || !parsed.active_no_op_update || parsed.no_op_update
       || parsed.maximum_inbound_probe || parsed.inbound_payload_probe
       || parsed.panic)
        return false;

    char wrong_confirmation[] = "CONFIRM_IDENTICAL_STATE";
    active_arguments[6] = wrong_confirmation;
    if(ParseOptions(7, active_arguments, &parsed))
        return false;

    char maximum_flag[] = "--maximum-inbound-probe";
    char maximum_confirmation[] = "CONFIRM_READ_ONLY_MAXIMUM_FRAME";
    char* maximum_arguments[] = {
        program,
        device_flag,
        device,
        occurrence_flag,
        occurrence,
        maximum_flag,
        maximum_confirmation,
    };
    if(!ParseOptions(7, maximum_arguments, &parsed)
       || !parsed.maximum_inbound_probe || parsed.no_op_update
       || parsed.active_no_op_update || parsed.inbound_payload_probe
       || parsed.panic)
        return false;

    char payload_flag[] = "--inbound-payload-probe";
    char payload_bytes[] = "255";
    char payload_confirmation[] = "CONFIRM_READ_ONLY_PAYLOAD";
    char* payload_arguments[] = {
        program,
        device_flag,
        device,
        occurrence_flag,
        occurrence,
        payload_flag,
        payload_bytes,
        payload_confirmation,
    };
    if(!ParseOptions(8, payload_arguments, &parsed)
       || !parsed.inbound_payload_probe
       || parsed.inbound_payload_bytes != 255U || parsed.no_op_update
       || parsed.active_no_op_update || parsed.maximum_inbound_probe
       || parsed.panic)
        return false;

    char no_op_flag[] = "--no-op-update";
    char no_op_confirmation[] = "CONFIRM_IDENTICAL_STATE";
    char panic_flag[] = "--panic";
    char* conflicting_arguments[] = {
        program,
        device_flag,
        device,
        occurrence_flag,
        occurrence,
        no_op_flag,
        no_op_confirmation,
        panic_flag,
    };
    return !ParseOptions(8, conflicting_arguments, &parsed);
}

int Run(const Options& options)
{
    controller::CoreMidiDuplex midi;
    controller::CoreMidiEndpointInfo endpoint;
    if(midi.Open(options.device_name,
                 options.device_occurrence,
                 false,
                 &endpoint)
       != controller::CoreMidiOpenResult::Ready)
    {
        std::cerr << "Unable to open matching CoreMIDI source and destination\n";
        return EXIT_FAILURE;
    }
    std::cout << "MIDI source: " << endpoint.source_name
              << " (CoreMIDI index " << endpoint.source_index << ")\n"
              << "MIDI destination: " << endpoint.destination_name
              << " (CoreMIDI index " << endpoint.destination_index << ")\n";

    if(options.panic)
    {
        if(!SendGlobalPanic(midi))
        {
            std::cerr << "Unable to send four-Part panic\n";
            return EXIT_FAILURE;
        }
        Pause(kInitialAllNotesOffMilliseconds);
        std::cout << "panic_sent=1\n";
        return EXIT_SUCCESS;
    }

    controller::ProtocolSession session;
    PanicGuard<controller::CoreMidiDuplex> panic_guard(midi);
    protocol::Frame outgoing;
    if(!session.Connect(&outgoing) || !midi.Send(outgoing))
    {
        std::cerr << "Unable to send discovery\n";
        return EXIT_FAILURE;
    }

    bool update_sent = false;
    bool recovering   = false;
    bool inbound_probe_sent = false;
    std::size_t inbound_probe_size = 0U;
    std::size_t inbound_probe_payload_size = 0U;
    uint64_t update_base_revision = 0U;
    uint32_t expected_fingerprint = 0U;
    auto deadline = std::chrono::steady_clock::now()
                    + std::chrono::seconds(options.timeout_seconds);
    while(true)
    {
        protocol::Frame incoming;
        if(!midi.WaitForFrame(&incoming, deadline))
        {
            if(update_sent && !recovering && !options.active_no_op_update
               && session.RecoverInterruptedTransfer(&outgoing)
               && midi.Send(outgoing))
            {
                recovering = true;
                deadline = std::chrono::steady_clock::now()
                           + std::chrono::seconds(options.timeout_seconds);
                continue;
            }
            std::cerr << "Protocol response timeout\n";
            return EXIT_FAILURE;
        }

        if(inbound_probe_sent)
        {
            const bool accepted
                = controller::IsExpectedReadOnlyInboundProbeResponse(
                      incoming,
                      controller::kReadOnlyTransportProbeTransaction,
                      session.Revision())
                  && midi.RejectedTransfers() == 0U;
            std::cout << "inbound_payload_probe="
                      << (accepted ? "pass" : "FAIL")
                      << "\npayload_bytes=" << inbound_probe_payload_size
                      << "\nencoded_sysex_bytes=" << inbound_probe_size
                      << "\nrevision=" << session.Revision()
                      << "\npersistent_performance="
                      << (session.SupportsPersistentPerformance() ? 1 : 0)
                      << "\nperformance_fingerprint=0x" << std::hex
                      << protocol::PerformanceFingerprint(session.Snapshot())
                      << std::dec << "\nrejected_transfers="
                      << midi.RejectedTransfers() << '\n';
            return accepted ? EXIT_SUCCESS : EXIT_FAILURE;
        }

        const auto result = session.Handle(incoming, &outgoing);
        if(result == controller::ProtocolSessionResult::Outgoing)
        {
            if(!midi.Send(outgoing))
                return EXIT_FAILURE;
            deadline = std::chrono::steady_clock::now()
                       + std::chrono::seconds(options.timeout_seconds);
            continue;
        }
        if(result == controller::ProtocolSessionResult::Fault)
        {
            std::cerr << "Protocol session entered Fault\n";
            return EXIT_FAILURE;
        }
        if(result != controller::ProtocolSessionResult::Ready)
            continue;

        if(options.maximum_inbound_probe || options.inbound_payload_probe)
        {
            inbound_probe_payload_size
                = options.maximum_inbound_probe
                      ? protocol::kMaximumPayloadBytes
                      : options.inbound_payload_bytes;
            if(!controller::MakeReadOnlyInboundPayloadProbe(
                   controller::kReadOnlyTransportProbeTransaction,
                   inbound_probe_payload_size,
                   &outgoing,
                   &inbound_probe_size)
               || !midi.Send(outgoing))
                return EXIT_FAILURE;
            inbound_probe_sent = true;
            deadline = std::chrono::steady_clock::now()
                       + std::chrono::seconds(options.timeout_seconds);
            continue;
        }
        if(!options.no_op_update && !options.active_no_op_update)
        {
            std::cout << "protocol_ready=1\nrevision=" << session.Revision()
                      << "\npersistent_performance="
                      << (session.SupportsPersistentPerformance() ? 1 : 0)
                      << "\nperformance_fingerprint=0x" << std::hex
                      << protocol::PerformanceFingerprint(session.Snapshot())
                      << std::dec << "\nrejected_transfers="
                      << midi.RejectedTransfers() << '\n';
            return midi.RejectedTransfers() == 0U ? EXIT_SUCCESS
                                                   : EXIT_FAILURE;
        }
        if(!update_sent)
        {
            update_base_revision = session.Revision();
            expected_fingerprint
                = protocol::PerformanceFingerprint(session.Snapshot());
            if(options.active_no_op_update)
            {
                if(!SendAllNotesOff(midi))
                    return EXIT_FAILURE;
                Pause(kInitialAllNotesOffMilliseconds);
                panic_guard.Arm();
                if(!SendActiveNotes(midi))
                    return EXIT_FAILURE;
                std::cout << "active_notes_started=1\n"
                          << "active_note_count=8\n"
                          << "pre_update_hold_ms="
                          << kPreUpdateHoldMilliseconds << '\n';
                Pause(kPreUpdateHoldMilliseconds);
            }
            if(!session.BeginPerformanceUpdate(session.Snapshot(), &outgoing)
               || !midi.Send(outgoing))
                return EXIT_FAILURE;
            update_sent = true;
            deadline = std::chrono::steady_clock::now()
                       + std::chrono::seconds(options.timeout_seconds);
            continue;
        }

        const bool committed
            = session.Revision() == update_base_revision + 1U
              && protocol::PerformanceFingerprint(session.Snapshot())
                     == expected_fingerprint;
        if(options.active_no_op_update && committed
           && midi.RejectedTransfers() == 0U)
        {
            std::cout << "active_update_acknowledged=1\n"
                      << "post_update_hold_ms="
                      << kPostUpdateHoldMilliseconds << '\n';
            Pause(kPostUpdateHoldMilliseconds);
            if(!panic_guard.Cleanup())
                return EXIT_FAILURE;
            std::cout << "panic_sent=1\ncleanup_ms="
                      << kCleanupMilliseconds << '\n';
            Pause(kCleanupMilliseconds);
        }
        std::cout << "protocol_ready=1\nno_op_update_committed="
                  << (committed ? 1 : 0) << "\nrevision="
                  << session.Revision() << "\npersistent_performance="
                  << (session.SupportsPersistentPerformance() ? 1 : 0)
                  << "\nperformance_fingerprint=0x"
                  << std::hex
                  << protocol::PerformanceFingerprint(session.Snapshot())
                  << std::dec << "\nrecovered_after_timeout="
                  << (recovering ? 1 : 0) << "\nrejected_transfers="
                  << midi.RejectedTransfers() << '\n';
        return committed && midi.RejectedTransfers() == 0U ? EXIT_SUCCESS
                                                            : EXIT_FAILURE;
    }
}

} // namespace

int main(int argc, char** argv)
{
    Options options;
    if(!ParseOptions(argc, argv, &options))
    {
        std::cerr
            << "Usage: state_protocol_probe --device NAME "
               "--device-occurrence N [--timeout SECONDS] "
               "[--no-op-update CONFIRM_IDENTICAL_STATE | "
               "--active-no-op-update CONFIRM_ACTIVE_IDENTICAL_STATE | "
               "--maximum-inbound-probe CONFIRM_READ_ONLY_MAXIMUM_FRAME | "
               "--inbound-payload-probe BYTES "
               "CONFIRM_READ_ONLY_PAYLOAD | "
               "--panic]\n"
               "       state_protocol_probe --self-test\n";
        return EXIT_FAILURE;
    }
    if(options.self_test)
    {
        const bool passed = SelfTest();
        std::cout << "state_protocol_probe self-test: "
                  << (passed ? "pass" : "FAIL") << '\n';
        return passed ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    return Run(options);
}
