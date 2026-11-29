#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>

#include "engine/structure_selection.hpp"
#include "platform/midi_event.hpp"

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

MIDIEndpointRef FindDestination(const std::string& name_fragment,
                                uint32_t           wanted_occurrence)
{
    const ItemCount count = MIDIGetNumberOfDestinations();
    uint32_t        occurrence = 0U;
    for(ItemCount index = 0; index < count; ++index)
    {
        const MIDIEndpointRef endpoint = MIDIGetDestination(index);
        if(endpoint == 0)
            continue;

        CFStringRef name = nullptr;
        if(MIDIObjectGetStringProperty(
               endpoint, kMIDIPropertyDisplayName, &name)
           != noErr)
            continue;

        const std::string endpoint_name = ToUtf8(name);
        CFRelease(name);
        if(endpoint_name.find(name_fragment) != std::string::npos)
        {
            ++occurrence;
            if(occurrence == wanted_occurrence)
            {
                std::cout << "MIDI destination: " << endpoint_name
                          << " (matching occurrence " << occurrence
                          << ", CoreMIDI index " << index << ")\n";
                return endpoint;
            }
        }
    }
    return 0;
}

bool EncodeChannelPressure(uint8_t channel,
                           uint8_t value,
                           uint8_t output[2])
{
    if(output == nullptr || channel >= 4U || value > 127U)
        return false;
    output[0] = static_cast<uint8_t>(0xd0U | channel);
    output[1] = value;
    return true;
}

class MidiSender
{
  public:
    ~MidiSender()
    {
        if(port_ != 0)
            MIDIPortDispose(port_);
        if(client_ != 0)
            MIDIClientDispose(client_);
    }

    bool Init(MIDIEndpointRef destination)
    {
        destination_ = destination;
        if(MIDIClientCreate(
               CFSTR("Variasynth Probe"), nullptr, nullptr, &client_)
           != noErr)
            return false;
        return MIDIOutputPortCreate(
                   client_, CFSTR("Variasynth Probe Output"), &port_)
               == noErr;
    }

    bool Send(uint8_t status, uint8_t data_one, uint8_t data_two)
    {
        alignas(MIDIPacketList) uint8_t packet_storage[64] = {};
        auto* packet_list
            = reinterpret_cast<MIDIPacketList*>(packet_storage);
        MIDIPacket* packet = MIDIPacketListInit(packet_list);

        const uint8_t message[3] = {status, data_one, data_two};
        packet = MIDIPacketListAdd(packet_list,
                                   sizeof(packet_storage),
                                   packet,
                                   0,
                                   sizeof(message),
                                   message);
        return packet != nullptr
               && MIDISend(port_, destination_, packet_list) == noErr;
    }

    bool SendMessages(const uint8_t* messages, std::size_t byte_count)
    {
        if(messages == nullptr || byte_count == 0U || byte_count > 512U)
            return false;

        alignas(MIDIPacketList) uint8_t packet_storage[1024] = {};
        auto* packet_list
            = reinterpret_cast<MIDIPacketList*>(packet_storage);
        MIDIPacket* packet = MIDIPacketListInit(packet_list);
        packet = MIDIPacketListAdd(
            packet_list,
            sizeof(packet_storage),
            packet,
            0,
            static_cast<ByteCount>(byte_count),
            messages);
        return packet != nullptr
               && MIDISend(port_, destination_, packet_list) == noErr;
    }

    bool NoteOn(uint8_t channel, uint8_t note, uint8_t velocity)
    {
        return Send(
            static_cast<uint8_t>(0x90U | channel), note, velocity);
    }

    bool NoteOff(uint8_t channel, uint8_t note)
    {
        return Send(static_cast<uint8_t>(0x80U | channel), note, 0);
    }

    bool ControlChange(uint8_t channel, uint8_t controller, uint8_t value)
    {
        return Send(
            static_cast<uint8_t>(0xb0U | channel), controller, value);
    }

    bool ChannelPressure(uint8_t channel, uint8_t value)
    {
        uint8_t message[2] = {};
        return EncodeChannelPressure(channel, value, message)
               && SendMessages(message, sizeof(message));
    }

  private:
    MIDIClientRef   client_      = 0;
    MIDIPortRef     port_        = 0;
    MIDIEndpointRef destination_ = 0;
};

void Pause(uint32_t milliseconds)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

bool AllNotesOff(MidiSender& midi)
{
    for(uint8_t channel = 0; channel < 4; ++channel)
    {
        if(!midi.ControlChange(channel, 123, 0))
            return false;
    }
    return true;
}

bool GlobalPanic(MidiSender& midi)
{
    // CC 120 owns the current firmware's hard-silence contract. Follow it with
    // the historical four-Part lifecycle cleanup so this operator action also
    // remains effective against an installed pre-CC-120 image.
    return midi.ControlChange(0U, 120U, 0U) && AllNotesOff(midi);
}

const char* CatalogStructureName(variasynth::StructureId structure_id)
{
    switch(structure_id)
    {
        case variasynth::StructureId::Invalid: return "invalid";
        case variasynth::StructureId::Modaline: return "Modaline";
        case variasynth::StructureId::Phasine: return "Phasine";
        case variasynth::StructureId::Stringline: return "Stringline";
        case variasynth::StructureId::Glassine: return "Glassine";
    }
    return "unknown";
}

variasynth::StructureId BurstPreselection(const std::string& kind)
{
    return kind == "cc16" ? variasynth::StructureId::Phasine
                           : variasynth::StructureId::Invalid;
}

static constexpr variasynth::StructureId kCatalogStructures[] = {
    variasynth::StructureId::Modaline,
    variasynth::StructureId::Stringline,
    variasynth::StructureId::Phasine,
    variasynth::StructureId::Glassine,
};

static constexpr std::size_t kCatalogStructureCount
    = sizeof(kCatalogStructures) / sizeof(kCatalogStructures[0]);
static constexpr uint32_t kCatalogPairCount
    = static_cast<uint32_t>(kCatalogStructureCount
                            * kCatalogStructureCount);

struct ControlSetting
{
    uint8_t controller;
    uint8_t value;
};

struct MusicalCheckpointMachine
{
    variasynth::StructureId structure;
    const char*              name;
    uint8_t                  notes[3];
};

static constexpr MusicalCheckpointMachine kMusicalCheckpointMachines[] = {
    {variasynth::StructureId::Modaline, "Modaline", {60U, 64U, 67U}},
    {variasynth::StructureId::Stringline, "Stringline", {48U, 55U, 60U}},
    {variasynth::StructureId::Phasine, "Phasine", {67U, 70U, 74U}},
    {variasynth::StructureId::Glassine, "Glassine", {60U, 67U, 72U}},
};

static constexpr ControlSetting kAuditionSetupControls[] = {
    {7U, 102U},
    {10U, 64U},
    {24U, 127U},
    {25U, 0U},
    {26U, 64U},
};
static constexpr ControlSetting kAuditionCenteredLowControls[] = {
    {10U, 64U},
    {7U, 64U},
};
static constexpr ControlSetting kAuditionFilteredControls[] = {
    {7U, 102U},
    {24U, 80U},
    {25U, 64U},
};
static constexpr ControlSetting kAuditionContourControls[] = {
    {26U, 100U},
    {27U, 64U},
};
static constexpr ControlSetting kAuditionFilterResetControls[] = {
    {24U, 127U},
    {25U, 0U},
    {26U, 64U},
};
static constexpr ControlSetting kAuditionMotionControls[] = {
    {28U, 64U},
    {29U, 67U},
    {30U, 96U},
};
static constexpr ControlSetting kAuditionFasterMotionControls[] = {
    {29U, 100U},
    {30U, 127U},
};
static constexpr ControlSetting kMotionResetControls[] = {
    {28U, 0U},
    {29U, 67U},
    {30U, 64U},
};

static constexpr ControlSetting kLoadLevelPanControls[] = {
    {7U, 102U},
    {10U, 64U},
};
static constexpr ControlSetting kLoadFilterControls[] = {
    {24U, 80U},
    {25U, 64U},
};
static constexpr ControlSetting kLoadContourControls[] = {
    {26U, 64U},
    {27U, 64U},
};
static constexpr ControlSetting kLoadMaximumMotionControls[] = {
    {28U, 127U},
    {29U, 127U},
    {30U, 127U},
};
static constexpr uint8_t kLoadMovingControllers[] = {
    24U, 24U, 24U, 24U,
    25U, 25U, 25U, 25U,
    29U, 28U, 30U,
};
static constexpr uint8_t kLoadMovingParts[] = {
    0U, 1U, 2U, 3U,
    0U, 1U, 2U, 3U,
    0U, 0U, 0U,
};
static constexpr uint32_t kLoadPartOffsets[] = {0U, 31U, 63U, 95U};
static constexpr uint32_t kLoadRateOffset  = 17U;
static constexpr uint32_t kLoadMixOffset   = 59U;
static constexpr uint32_t kLoadDepthOffset = 101U;

static constexpr uint8_t  kAuditionVelocity = 110U;
static constexpr uint32_t kAuditionInitialMilliseconds = 2000U;
static constexpr uint32_t kAuditionSetupMilliseconds = 200U;
static constexpr uint32_t kAuditionDryMilliseconds = 750U;
static constexpr uint32_t kAuditionControlMilliseconds = 400U;
static constexpr uint32_t kAuditionFilteredMilliseconds = 600U;
static constexpr uint32_t kAuditionContourMilliseconds = 1500U;
static constexpr uint32_t kAuditionMotionInitialMilliseconds = 1000U;
static constexpr uint32_t kAuditionMotionChangedMilliseconds = 1500U;
static constexpr uint32_t kAuditionSettleMilliseconds = 1500U;
static constexpr uint32_t kAuditionFinalMilliseconds = 3000U;
static constexpr uint32_t kAuditionCellMilliseconds
    = kAuditionSetupMilliseconds + kAuditionDryMilliseconds
      + 3U * kAuditionControlMilliseconds
      + kAuditionFilteredMilliseconds + kAuditionSettleMilliseconds
      + 2U * kAuditionContourMilliseconds
      + kAuditionMotionInitialMilliseconds
      + kAuditionMotionChangedMilliseconds
      + kAuditionSettleMilliseconds;
static constexpr uint32_t kAuditionDurationMilliseconds
    = kAuditionInitialMilliseconds
      + static_cast<uint32_t>(sizeof(kMusicalCheckpointMachines)
                              / sizeof(kMusicalCheckpointMachines[0]))
            * kAuditionCellMilliseconds
      + kAuditionFinalMilliseconds;

static constexpr uint32_t kLoadInitialMilliseconds = 2000U;
static constexpr uint32_t kLoadSelectionMilliseconds = 200U;
static constexpr uint32_t kLoadSetupPacketSeparationMilliseconds = 10U;
static constexpr uint32_t kLoadPostSetupMilliseconds = 200U;
static constexpr uint32_t kLoadFilledMilliseconds = 1000U;
static constexpr uint32_t kLoadMovingStepMilliseconds = 100U;
static constexpr uint32_t kLoadMovingSteps = 120U;
static constexpr uint32_t kLoadCleanupMilliseconds = 3000U;
static constexpr uint32_t kLoadDurationMilliseconds
    = kLoadInitialMilliseconds + kLoadSelectionMilliseconds
      + 3U * kLoadSetupPacketSeparationMilliseconds
      + kLoadPostSetupMilliseconds + kLoadFilledMilliseconds
      + kLoadMovingSteps * kLoadMovingStepMilliseconds
      + kLoadCleanupMilliseconds;

static constexpr std::size_t kLoadMovingEventCount
    = sizeof(kLoadMovingControllers) / sizeof(kLoadMovingControllers[0]);
static constexpr std::size_t kLoadMovingHighCostEventCount = 9U;

static_assert(sizeof(kMusicalCheckpointMachines)
                      / sizeof(kMusicalCheckpointMachines[0])
                  == 4U,
              "musical checkpoint must audition the four Machines");
static_assert(kAuditionCellMilliseconds == 11250U,
              "musical checkpoint audition cell must remain exact");
static_assert(kAuditionDurationMilliseconds == 50000U,
              "musical checkpoint audition must remain 50 seconds");
static_assert(kLoadMovingEventCount == 11U,
              "musical checkpoint moving group must remain 11 events");
static_assert(kLoadMovingHighCostEventCount <= 16U,
              "musical checkpoint moving group exceeds high-cost bound");
static_assert(kLoadMovingEventCount <= 40U,
              "musical checkpoint moving group exceeds total-event bound");
static_assert(kLoadDurationMilliseconds == 18430U,
              "musical checkpoint load must remain 18.43 seconds");

struct Options
{
    std::string device_name = "Variasynth USB";
    uint32_t    device_occurrence = 1U;
    uint32_t    soak_seconds = 0;
    uint8_t     soak_controller = 0;
    uint32_t    hold_seconds = 0;
    uint32_t    arpeggio_seconds = 0;
    uint32_t    burst_seconds = 0;
    std::string burst_kind;
    uint32_t    arpeggio_interval_milliseconds = 125;
    uint8_t     arpeggio_channel = 1;
    uint8_t     held_voices  = 8;
    uint8_t     control_change_channel = 0;
    uint8_t     control_change_number  = 0;
    uint8_t     control_change_value   = 0;
    bool        control_change = false;
    uint8_t     channel_pressure_channel = 0;
    uint8_t     channel_pressure_value   = 0;
    bool        channel_pressure         = false;
    std::string catalog_lifecycle_fixture;
    std::string musical_checkpoint_fixture;
    bool        panic        = false;
    bool        self_test     = false;
};

bool ParseOptions(int argc, char** argv, Options& options);
uint8_t LoadMovingValue(std::size_t event, uint32_t step);

// Preserve the exact raw bytes and corrected labels from the rejected
// five-Structure image independently of the product enum. This fixture is an
// archival control for that exact old image: value 12 selects Modaline on the
// product map and must not be presented as a product acceptance workload.
struct HistoricalMatrixStructure
{
    const char* name;
    uint8_t     selection;
};

static constexpr HistoricalMatrixStructure kHistoricalMatrixOrder[] = {
    {"retired PhaseFold", 12U},
    {"Modaline", 38U},
    {"Phasine", 64U},
    {"Stringline", 90U},
    {"Glassine", 116U},
};

static constexpr std::size_t kMatrixStructureCount
    = sizeof(kHistoricalMatrixOrder) / sizeof(kHistoricalMatrixOrder[0]);
static constexpr uint32_t kHistoricalMatrixPairCount
    = static_cast<uint32_t>(kMatrixStructureCount * kMatrixStructureCount);
static constexpr uint32_t kMatrixCellActivationMilliseconds
    = 100U + 150U + 50U + 100U;
static constexpr uint32_t kRapidInitialMilliseconds = 1000U;
static constexpr uint32_t kRapidCleanupMilliseconds = 250U;
static constexpr uint32_t kRapidFinalMilliseconds   = 2000U;
static constexpr uint32_t kHistoricalRapidDurationMilliseconds
    = kRapidInitialMilliseconds
      + kHistoricalMatrixPairCount
            * (kMatrixCellActivationMilliseconds
               + kRapidCleanupMilliseconds)
      + kRapidFinalMilliseconds;
static constexpr uint32_t kProductRapidDurationMilliseconds
    = kRapidInitialMilliseconds
      + kCatalogPairCount
            * (kMatrixCellActivationMilliseconds
               + kRapidCleanupMilliseconds)
      + kRapidFinalMilliseconds;
static constexpr uint32_t kIsolatedSettleMilliseconds = 4000U;
static constexpr uint32_t kDiagnosticReportMilliseconds = 1000U;
static constexpr uint32_t kPendingSettleMilliseconds = 4000U;
static constexpr uint32_t kRepeatedGlassinePairMilliseconds = 1500U;
static constexpr uint32_t kRepeatedGlassineSingleMilliseconds = 1200U;
static constexpr uint32_t kProductIsolatedDurationMilliseconds
    = kIsolatedSettleMilliseconds
      + kCatalogPairCount
            * (kMatrixCellActivationMilliseconds
               + kIsolatedSettleMilliseconds);
static constexpr uint32_t kPendingFixtureDurationMilliseconds
    = 500U + 200U + 500U + kPendingSettleMilliseconds + 200U + 500U
      + kPendingSettleMilliseconds;

static_assert(kHistoricalRapidDurationMilliseconds == 19250U,
              "historical rapid matrix schedule must remain exact");
static_assert(kProductRapidDurationMilliseconds == 13400U,
              "product rapid matrix schedule must remain exact");
static_assert(kProductIsolatedDurationMilliseconds == 74400U,
              "product isolated matrix schedule must remain exact");
static_assert(kPendingFixtureDurationMilliseconds == 9900U,
              "pending cancellation schedule must remain exact");
static_assert(kPendingSettleMilliseconds > kDiagnosticReportMilliseconds,
              "pending cases must be separated by observable zero state");
static_assert(kRepeatedGlassinePairMilliseconds
                  > kDiagnosticReportMilliseconds,
              "repeated Glassine pair must span a diagnostic report");
static_assert(kRepeatedGlassineSingleMilliseconds
                  > kDiagnosticReportMilliseconds,
              "repeated Glassine survivor must span a diagnostic report");
static_assert(kMatrixStructureCount == 5U,
              "historical matrix must preserve five raw selection entries");
static_assert(kCatalogStructureCount == 4U,
              "product matrix must contain the four catalog Structures");

bool SelectAllParts(MidiSender& midi, uint8_t value)
{
    uint8_t messages[4U * 3U] = {};
    for(uint8_t channel = 0U; channel < 4U; ++channel)
    {
        uint8_t* const message = &messages[channel * 3U];
        message[0] = static_cast<uint8_t>(0xb0U | channel);
        message[1] = variasynth::kStructureSelectController;
        message[2] = value;
    }
    return midi.SendMessages(messages, sizeof(messages));
}

template <std::size_t Count>
bool SendPartControls(MidiSender&                     midi,
                      uint8_t                         channel,
                      const ControlSetting (&settings)[Count])
{
    uint8_t messages[Count * 3U] = {};
    for(std::size_t index = 0U; index < Count; ++index)
    {
        uint8_t* const message = &messages[index * 3U];
        message[0] = static_cast<uint8_t>(0xb0U | channel);
        message[1] = settings[index].controller;
        message[2] = settings[index].value;
    }
    return midi.SendMessages(messages, sizeof(messages));
}

template <std::size_t Count>
bool SendAllPartControls(MidiSender&                     midi,
                         const ControlSetting (&settings)[Count])
{
    uint8_t messages[4U * Count * 3U] = {};
    std::size_t event = 0U;
    for(uint8_t channel = 0U; channel < 4U; ++channel)
    {
        for(std::size_t index = 0U; index < Count; ++index)
        {
            uint8_t* const message = &messages[event * 3U];
            message[0] = static_cast<uint8_t>(0xb0U | channel);
            message[1] = settings[index].controller;
            message[2] = settings[index].value;
            ++event;
        }
    }
    return midi.SendMessages(messages, sizeof(messages));
}

template <std::size_t FirstCount, std::size_t SecondCount>
bool ControlsEqual(const ControlSetting (&first)[FirstCount],
                   const ControlSetting (&second)[SecondCount])
{
    if(FirstCount != SecondCount)
        return false;
    for(std::size_t index = 0U; index < FirstCount; ++index)
    {
        if(first[index].controller != second[index].controller
           || first[index].value != second[index].value)
            return false;
    }
    return true;
}

template <std::size_t Count>
std::size_t HighCostControlCount(const uint8_t (&controllers)[Count])
{
    std::size_t result = 0U;
    for(std::size_t index = 0U; index < Count; ++index)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::ControlChange,
            0U,
            controllers[index],
            0U,
        };
        if(variasynth::platform::IsHighCostMidiEvent(event))
            ++result;
    }
    return result;
}

template <std::size_t FirstCount, std::size_t SecondCount>
bool BytesEqual(const uint8_t (&first)[FirstCount],
                const uint8_t (&second)[SecondCount])
{
    if(FirstCount != SecondCount)
        return false;
    for(std::size_t index = 0U; index < FirstCount; ++index)
    {
        if(first[index] != second[index])
            return false;
    }
    return true;
}

bool SendChord(MidiSender& midi, uint8_t channel, const uint8_t notes[3])
{
    uint8_t messages[3U * 3U] = {};
    for(std::size_t index = 0U; index < 3U; ++index)
    {
        uint8_t* const message = &messages[index * 3U];
        message[0] = static_cast<uint8_t>(0x90U | channel);
        message[1] = notes[index];
        message[2] = kAuditionVelocity;
    }
    return midi.SendMessages(messages, sizeof(messages));
}

bool SelectCatalogParts(MidiSender& midi)
{
    static constexpr variasynth::StructureId structures[4] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Phasine,
        variasynth::StructureId::Glassine,
    };
    uint8_t messages[4U * 3U] = {};
    for(uint8_t channel = 0U; channel < 4U; ++channel)
    {
        uint8_t* const message = &messages[channel * 3U];
        message[0] = static_cast<uint8_t>(0xb0U | channel);
        message[1] = variasynth::kStructureSelectController;
        message[2]
            = variasynth::RepresentativeMidiSelection(structures[channel]);
    }
    return midi.SendMessages(messages, sizeof(messages));
}

bool FillEightSlots(MidiSender& midi)
{
    static constexpr uint8_t notes[4][2] = {
        {48U, 60U},
        {36U, 43U},
        {67U, 74U},
        {72U, 79U},
    };
    uint8_t messages[8U * 3U] = {};
    std::size_t event = 0U;
    for(uint8_t channel = 0U; channel < 4U; ++channel)
    {
        for(uint8_t note_index = 0U; note_index < 2U; ++note_index)
        {
            uint8_t* const message = &messages[event * 3U];
            message[0] = static_cast<uint8_t>(0x90U | channel);
            message[1] = notes[channel][note_index];
            message[2] = static_cast<uint8_t>(104U + channel * 3U);
            ++event;
        }
    }
    return midi.SendMessages(messages, sizeof(messages));
}

bool SendCatalogNoteOffFixture(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(500U);

    for(std::size_t index = 0U;
        index < sizeof(kCatalogStructures) / sizeof(kCatalogStructures[0]);
        ++index)
    {
        const variasynth::StructureId structure = kCatalogStructures[index];
        std::cout << "catalog note-off: " << CatalogStructureName(structure)
                  << '\n';
        if(!midi.ControlChange(
               0U,
               variasynth::kStructureSelectController,
               variasynth::RepresentativeMidiSelection(structure)))
            return false;
        Pause(100U);

        const uint8_t note = static_cast<uint8_t>(60U + index);
        if(!midi.NoteOn(0U, note, 110U))
            return false;
        Pause(750U);
        if(!midi.NoteOff(0U, note))
            return false;

        if(variasynth::IsGatedStructure(structure))
            Pause(2500U);
        else
        {
            Pause(1250U);
            if(!midi.ControlChange(0U, 123U, 0U))
                return false;
            Pause(750U);
        }

        if(!AllNotesOff(midi))
            return false;
        Pause(500U);
    }

    std::cout << "catalog note-off: repeated Glassine instance\n";
    if(!midi.ControlChange(
           0U,
           variasynth::kStructureSelectController,
           variasynth::RepresentativeMidiSelection(
               variasynth::StructureId::Glassine)))
        return false;
    Pause(100U);
    if(!midi.NoteOn(0U, 72U, 108U))
        return false;
    Pause(100U);
    if(!midi.NoteOn(0U, 72U, 112U))
        return false;
    Pause(kRepeatedGlassinePairMilliseconds);
    if(!midi.NoteOff(0U, 72U))
        return false;
    Pause(kRepeatedGlassineSingleMilliseconds);
    if(!midi.NoteOff(0U, 72U))
        return false;
    Pause(2000U);

    if(!AllNotesOff(midi))
        return false;
    Pause(1000U);
    return true;
}

bool SendHistoricalRapidMatrixFixture(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    std::cout << "historical five-Structure rapid control; not a product "
                 "acceptance fixture\n";
    Pause(kRapidInitialMilliseconds);

    for(const HistoricalMatrixStructure& donor : kHistoricalMatrixOrder)
    {
        for(const HistoricalMatrixStructure& recipient : kHistoricalMatrixOrder)
        {
            std::cout << "catalog rapid replacement: "
                      << donor.name << " -> " << recipient.name << '\n';
            if(!SelectAllParts(midi, donor.selection))
                return false;
            Pause(100U);
            if(!FillEightSlots(midi))
                return false;
            Pause(150U);
            if(!midi.ControlChange(
                   0U,
                   variasynth::kStructureSelectController,
                   recipient.selection))
                return false;
            Pause(50U);
            if(!midi.NoteOn(0U, 84U, 120U))
                return false;
            Pause(100U);
            if(!AllNotesOff(midi))
                return false;
            Pause(kRapidCleanupMilliseconds);
        }
    }

    Pause(kRapidFinalMilliseconds);
    return true;
}

uint64_t ElapsedMilliseconds(
    const std::chrono::steady_clock::time_point& started)
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started)
            .count());
}

bool SendProductRapidFixture(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(kRapidInitialMilliseconds);

    for(const variasynth::StructureId donor : kCatalogStructures)
    {
        for(const variasynth::StructureId recipient : kCatalogStructures)
        {
            std::cout << "product rapid replacement: "
                      << CatalogStructureName(donor) << " -> "
                      << CatalogStructureName(recipient) << '\n';
            if(!SelectAllParts(
                   midi, variasynth::RepresentativeMidiSelection(donor)))
                return false;
            Pause(100U);
            if(!FillEightSlots(midi))
                return false;
            Pause(150U);
            if(!midi.ControlChange(
                   0U,
                   variasynth::kStructureSelectController,
                   variasynth::RepresentativeMidiSelection(recipient)))
                return false;
            Pause(50U);
            if(!midi.NoteOn(0U, 84U, 120U))
                return false;
            Pause(100U);
            if(!AllNotesOff(midi))
                return false;
            Pause(kRapidCleanupMilliseconds);
        }
    }

    Pause(kRapidFinalMilliseconds);
    return true;
}

bool SendProductIsolatedFixture(MidiSender& midi)
{
    const auto started = std::chrono::steady_clock::now();
    if(!AllNotesOff(midi))
        return false;
    std::cout << "product isolated initial cleanup_ms="
              << ElapsedMilliseconds(started) << std::endl;
    Pause(kIsolatedSettleMilliseconds);

    uint32_t cell = 0U;
    for(const variasynth::StructureId donor : kCatalogStructures)
    {
        for(const variasynth::StructureId recipient : kCatalogStructures)
        {
            ++cell;
            std::cout << "product isolated cell " << cell << '/'
                      << kCatalogPairCount << " begin_ms="
                      << ElapsedMilliseconds(started) << ' '
                      << CatalogStructureName(donor) << " -> "
                      << CatalogStructureName(recipient) << std::endl;
            if(!SelectAllParts(
                   midi, variasynth::RepresentativeMidiSelection(donor)))
                return false;
            Pause(100U);
            if(!FillEightSlots(midi))
                return false;
            Pause(150U);
            if(!midi.ControlChange(
                   0U,
                   variasynth::kStructureSelectController,
                   variasynth::RepresentativeMidiSelection(recipient)))
                return false;
            Pause(50U);
            if(!midi.NoteOn(0U, 84U, 120U))
                return false;
            Pause(100U);
            if(!AllNotesOff(midi))
                return false;
            std::cout << "product isolated cell " << cell << '/'
                      << kCatalogPairCount << " cleanup_ms="
                      << ElapsedMilliseconds(started) << std::endl;
            Pause(kIsolatedSettleMilliseconds);
        }
    }

    return true;
}

bool SendCatalogPendingFixture(MidiSender& midi)
{
    if(!AllNotesOff(midi) || !SelectAllParts(midi, 116U))
        return false;
    Pause(500U);
    if(!FillEightSlots(midi))
        return false;
    Pause(200U);

    std::cout << "catalog pending: bundled note-on/note-off\n";
    const uint8_t note_off_bundle[] = {
        0x90U, 84U, 120U,
        0x80U, 84U, 0U,
    };
    if(!midi.SendMessages(note_off_bundle, sizeof(note_off_bundle)))
        return false;
    Pause(500U);
    if(!AllNotesOff(midi))
        return false;
    Pause(kPendingSettleMilliseconds);

    if(!SelectAllParts(midi, 116U) || !FillEightSlots(midi))
        return false;
    Pause(200U);
    std::cout << "catalog pending: bundled note-on/Part panic\n";
    const uint8_t panic_bundle[] = {
        0x90U, 86U, 120U,
        0xb0U, 123U, 0U,
    };
    if(!midi.SendMessages(panic_bundle, sizeof(panic_bundle)))
        return false;
    Pause(500U);
    if(!AllNotesOff(midi))
        return false;
    Pause(kPendingSettleMilliseconds);
    return true;
}

bool SendCatalogChurnFixture(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(500U);
    if(!SelectCatalogParts(midi))
        return false;
    Pause(100U);

    std::cout << "catalog churn: 128 note-on/note-off pairs\n";
    for(uint32_t event = 0U; event < 128U; ++event)
    {
        const uint8_t channel = static_cast<uint8_t>(event & 3U);
        const uint8_t note = static_cast<uint8_t>(36U + (event * 5U) % 48U);
        const uint8_t velocity
            = static_cast<uint8_t>(88U + (event * 11U) % 40U);
        if(!midi.NoteOn(channel, note, velocity))
            return false;
        Pause(10U);
        if(!midi.NoteOff(channel, note))
            return false;
        Pause(10U);
    }

    if(!AllNotesOff(midi))
        return false;
    Pause(3000U);
    return true;
}

bool SendCatalogLifecycle(MidiSender& midi, const std::string& fixture)
{
    if(fixture == "noteoff")
        return SendCatalogNoteOffFixture(midi);
    if(fixture == "matrix-rapid")
        return SendHistoricalRapidMatrixFixture(midi);
    if(fixture == "product-rapid")
        return SendProductRapidFixture(midi);
    if(fixture == "product-isolated")
        return SendProductIsolatedFixture(midi);
    if(fixture == "pending")
        return SendCatalogPendingFixture(midi);
    if(fixture == "churn")
        return SendCatalogChurnFixture(midi);
    return false;
}

bool IsCatalogLifecycleFixtureName(const std::string& fixture)
{
    return fixture == "noteoff" || fixture == "matrix-rapid"
           || fixture == "product-rapid" || fixture == "product-isolated"
           || fixture == "pending"
           || fixture == "churn";
}

bool IsMusicalCheckpointFixtureName(const std::string& fixture)
{
    return fixture == "audition" || fixture == "load";
}

bool IsMusicalCheckpointRequest(const std::string& fixture,
                                const char*        confirmation)
{
    return IsMusicalCheckpointFixtureName(fixture)
           && confirmation != nullptr
           && std::strcmp(confirmation, "CONFIRM_SEND") == 0;
}

bool MidiProbeSelfTest()
{
    struct ExpectedStructure
    {
        variasynth::StructureId id;
        const char*              name;
        uint8_t                  representative;
        bool                     gated;
    };

    static constexpr ExpectedStructure expected[] = {
        {variasynth::StructureId::Modaline, "Modaline", 38U, false},
        {variasynth::StructureId::Stringline, "Stringline", 90U, false},
        {variasynth::StructureId::Phasine, "Phasine", 64U, true},
        {variasynth::StructureId::Glassine, "Glassine", 116U, true},
    };
    static constexpr uint8_t historical_order[] = {
        12U, 38U, 64U, 90U, 116U,
    };
    static constexpr uint8_t expected_checkpoint_notes[][3] = {
        {60U, 64U, 67U},
        {48U, 55U, 60U},
        {67U, 70U, 74U},
        {60U, 67U, 72U},
    };
    static constexpr ControlSetting expected_audition_setup[] = {
        {7U, 102U}, {10U, 64U}, {24U, 127U}, {25U, 0U}, {26U, 64U},
    };
    static constexpr ControlSetting expected_centered_low[] = {
        {10U, 64U}, {7U, 64U},
    };
    static constexpr ControlSetting expected_filtered[] = {
        {7U, 102U}, {24U, 80U}, {25U, 64U},
    };
    static constexpr ControlSetting expected_contour[] = {
        {26U, 100U}, {27U, 64U},
    };
    static constexpr ControlSetting expected_filter_reset[] = {
        {24U, 127U}, {25U, 0U}, {26U, 64U},
    };
    static constexpr ControlSetting expected_motion[] = {
        {28U, 64U}, {29U, 67U}, {30U, 96U},
    };
    static constexpr ControlSetting expected_faster_motion[] = {
        {29U, 100U}, {30U, 127U},
    };
    static constexpr ControlSetting expected_motion_reset[] = {
        {28U, 0U}, {29U, 67U}, {30U, 64U},
    };
    static constexpr ControlSetting expected_load_level_pan[] = {
        {7U, 102U}, {10U, 64U},
    };
    static constexpr ControlSetting expected_load_filter[] = {
        {24U, 80U}, {25U, 64U},
    };
    static constexpr ControlSetting expected_load_contour[] = {
        {26U, 64U}, {27U, 64U},
    };
    static constexpr ControlSetting expected_load_motion[] = {
        {28U, 127U}, {29U, 127U}, {30U, 127U},
    };
    static constexpr uint8_t expected_moving_controllers[] = {
        24U, 24U, 24U, 24U,
        25U, 25U, 25U, 25U,
        29U, 28U, 30U,
    };
    static constexpr uint8_t expected_moving_parts[] = {
        0U, 1U, 2U, 3U,
        0U, 1U, 2U, 3U,
        0U, 0U, 0U,
    };

    bool passed = sizeof(expected) / sizeof(expected[0])
                      == sizeof(kCatalogStructures)
                             / sizeof(kCatalogStructures[0])
                  && sizeof(historical_order) / sizeof(historical_order[0])
                         == sizeof(kHistoricalMatrixOrder)
                                / sizeof(kHistoricalMatrixOrder[0])
                  && sizeof(expected_checkpoint_notes)
                             / sizeof(expected_checkpoint_notes[0])
                         == sizeof(kMusicalCheckpointMachines)
                                / sizeof(kMusicalCheckpointMachines[0]);
    for(std::size_t index = 0U;
        index < sizeof(expected) / sizeof(expected[0]);
        ++index)
    {
        const ExpectedStructure& item = expected[index];
        passed = passed && kCatalogStructures[index] == item.id
                 && std::strcmp(CatalogStructureName(item.id), item.name) == 0
                 && variasynth::RepresentativeMidiSelection(item.id)
                        == item.representative
                 && variasynth::IsGatedStructure(item.id) == item.gated;
        const MusicalCheckpointMachine& checkpoint
            = kMusicalCheckpointMachines[index];
        passed = passed && checkpoint.structure == item.id
                 && std::strcmp(checkpoint.name, item.name) == 0;
        for(std::size_t note = 0U; note < 3U; ++note)
            passed = passed
                     && checkpoint.notes[note]
                            == expected_checkpoint_notes[index][note];
    }
    for(std::size_t index = 0U;
        index < sizeof(historical_order) / sizeof(historical_order[0]);
        ++index)
    {
        passed = passed
                 && kHistoricalMatrixOrder[index].selection
                        == historical_order[index];
    }

    passed = passed && kHistoricalRapidDurationMilliseconds == 19250U
             && kProductRapidDurationMilliseconds == 13400U
             && kProductIsolatedDurationMilliseconds == 74400U
             && kPendingFixtureDurationMilliseconds == 9900U
             && kHistoricalMatrixPairCount == 25U
             && kCatalogPairCount == 16U
             && IsCatalogLifecycleFixtureName("noteoff")
             && IsCatalogLifecycleFixtureName("matrix-rapid")
             && IsCatalogLifecycleFixtureName("product-rapid")
             && IsCatalogLifecycleFixtureName("product-isolated")
             && IsCatalogLifecycleFixtureName("pending")
             && IsCatalogLifecycleFixtureName("churn")
             && !IsCatalogLifecycleFixtureName("matrix")
             && !IsCatalogLifecycleFixtureName("matrix-isolated")
             && BurstPreselection("cc16")
                    == variasynth::StructureId::Phasine
             && BurstPreselection("pitch")
                    == variasynth::StructureId::Invalid
             && BurstPreselection("note")
                    == variasynth::StructureId::Invalid
             && IsMusicalCheckpointFixtureName("audition")
             && IsMusicalCheckpointFixtureName("load")
             && !IsMusicalCheckpointFixtureName("listen")
             && IsMusicalCheckpointRequest("audition", "CONFIRM_SEND")
             && IsMusicalCheckpointRequest("load", "CONFIRM_SEND")
             && !IsMusicalCheckpointRequest("audition", nullptr)
             && !IsMusicalCheckpointRequest("audition", "")
             && !IsMusicalCheckpointRequest("audition", "CONFIRM")
             && ControlsEqual(kAuditionSetupControls,
                              expected_audition_setup)
             && ControlsEqual(kAuditionCenteredLowControls,
                              expected_centered_low)
             && ControlsEqual(kAuditionFilteredControls,
                              expected_filtered)
             && ControlsEqual(kAuditionContourControls,
                              expected_contour)
             && ControlsEqual(kAuditionFilterResetControls,
                              expected_filter_reset)
             && ControlsEqual(kAuditionMotionControls, expected_motion)
             && ControlsEqual(kAuditionFasterMotionControls,
                              expected_faster_motion)
             && ControlsEqual(kMotionResetControls,
                              expected_motion_reset)
             && ControlsEqual(kLoadLevelPanControls,
                              expected_load_level_pan)
             && ControlsEqual(kLoadFilterControls,
                              expected_load_filter)
             && ControlsEqual(kLoadContourControls,
                              expected_load_contour)
             && ControlsEqual(kLoadMaximumMotionControls,
                              expected_load_motion)
             && BytesEqual(kLoadMovingControllers,
                           expected_moving_controllers)
             && BytesEqual(kLoadMovingParts, expected_moving_parts)
             && HighCostControlCount(kLoadMovingControllers)
                    == kLoadMovingHighCostEventCount
             && 4U * (sizeof(kLoadLevelPanControls)
                      / sizeof(kLoadLevelPanControls[0]))
                    == 8U
             && 4U * (sizeof(kLoadFilterControls)
                      / sizeof(kLoadFilterControls[0]))
                    == 8U
             && 4U * (sizeof(kLoadContourControls)
                      / sizeof(kLoadContourControls[0]))
                    == 8U
             && sizeof(kLoadMaximumMotionControls)
                        / sizeof(kLoadMaximumMotionControls[0])
                    == 3U
             && kAuditionVelocity == 110U
             && kAuditionDurationMilliseconds == 50000U
             && kLoadDurationMilliseconds == 18430U
             && kLoadMovingSteps == 120U
             && kLoadPartOffsets[0] == 0U
             && kLoadPartOffsets[1] == 31U
             && kLoadPartOffsets[2] == 63U
             && kLoadPartOffsets[3] == 95U
             && kLoadRateOffset == 17U && kLoadMixOffset == 59U
             && kLoadDepthOffset == 101U
             && variasynth::RepresentativeMidiSelection(
                    variasynth::StructureId::Modaline)
                    == 38U;

    for(uint32_t step = 0U; step < 256U; ++step)
    {
        for(std::size_t event = 0U; event < kLoadMovingEventCount; ++event)
        {
            const uint8_t controller = kLoadMovingControllers[event];
            const uint8_t value      = LoadMovingValue(event, step);
            if((controller == 24U || controller == 25U)
               && (value < 16U || value > 126U))
                passed = false;
            if(controller == 28U && value < 32U)
                passed = false;
        }
    }

    char executable[]   = "midi_probe";
    char checkpoint[]   = "--musical-checkpoint";
    char audition[]     = "audition";
    char load[]         = "load";
    char confirmation[] = "CONFIRM_SEND";
    char wrong[]        = "CONFIRM";
    char pressure[]     = "--channel-pressure";
    char pressure_part[] = "3";
    char pressure_value[] = "96";
    char zero_part[]      = "0";
    char invalid_part[] = "5";
    char invalid_value[] = "128";
    char* valid_arguments[] = {
        executable, checkpoint, audition, confirmation,
    };
    char* load_arguments[] = {
        executable, checkpoint, load, confirmation,
    };
    char* missing_arguments[] = {executable, checkpoint, audition};
    char* wrong_arguments[] = {executable, checkpoint, audition, wrong};
    char* pressure_arguments[] = {
        executable, pressure, pressure_part, pressure_value,
    };
    char* invalid_pressure_part_arguments[] = {
        executable, pressure, invalid_part, pressure_value,
    };
    char* zero_pressure_part_arguments[] = {
        executable, pressure, zero_part, pressure_value,
    };
    char* invalid_pressure_value_arguments[] = {
        executable, pressure, pressure_part, invalid_value,
    };
    Options valid_options;
    Options load_options;
    Options missing_options;
    Options wrong_options;
    Options pressure_options;
    Options invalid_pressure_part_options;
    Options invalid_pressure_value_options;
    uint8_t pressure_message[2] = {};
    passed = passed
             && ParseOptions(4, valid_arguments, valid_options)
             && valid_options.musical_checkpoint_fixture == "audition"
             && ParseOptions(4, load_arguments, load_options)
             && load_options.musical_checkpoint_fixture == "load"
             && !ParseOptions(3, missing_arguments, missing_options)
             && !ParseOptions(4, wrong_arguments, wrong_options)
             && ParseOptions(4, pressure_arguments, pressure_options)
             && pressure_options.channel_pressure
             && pressure_options.channel_pressure_channel == 2U
             && pressure_options.channel_pressure_value == 96U
             && !ParseOptions(4,
                              invalid_pressure_part_arguments,
                              invalid_pressure_part_options)
             && !ParseOptions(4,
                              zero_pressure_part_arguments,
                              invalid_pressure_part_options)
             && !ParseOptions(4,
                              invalid_pressure_value_arguments,
                              invalid_pressure_value_options)
             && EncodeChannelPressure(2U, 96U, pressure_message)
             && pressure_message[0] == 0xd2U
             && pressure_message[1] == 96U
             && !EncodeChannelPressure(4U, 96U, pressure_message)
             && !EncodeChannelPressure(2U, 128U, pressure_message)
             && !EncodeChannelPressure(2U, 96U, nullptr);
    if(!passed)
    {
        std::cerr << "MIDI probe self-test failed\n";
        return false;
    }

    std::cout << "MIDI probe self-test passed\n";
    return true;
}

bool SendProbe(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(250);
    if(!SelectCatalogParts(midi))
        return false;
    Pause(100);

    const uint8_t first_notes[4] = {60, 36, 67, 72};
    const uint8_t next_notes[4]  = {64, 43, 70, 77};
    for(uint8_t channel = 0; channel < 4; ++channel)
    {
        if(!midi.NoteOn(
               channel, first_notes[channel], 108 + channel * 3))
            return false;
    }
    Pause(750);

    for(uint8_t channel = 0; channel < 4; ++channel)
    {
        if(!midi.NoteOn(
               channel, next_notes[channel], 104 + channel * 3))
            return false;
    }
    Pause(750);

    // With all eight slots occupied, this ninth event must steal a voice
    // deterministically while preserving a slot for every other Part.
    if(!midi.NoteOn(0, 67, 112))
        return false;

    for(uint8_t value = 16; value <= 112; value += 16)
    {
        if(!midi.ControlChange(0, 17, value)
           || !midi.ControlChange(2, 20, value)
           || !midi.ControlChange(3, 21, value))
            return false;
        Pause(100);
    }
    Pause(700);

    if(!AllNotesOff(midi))
        return false;
    Pause(2000);
    return true;
}

uint8_t TriangleValue(uint32_t step, uint32_t offset)
{
    const uint32_t phase = (step + offset) & 0xffU;
    return static_cast<uint8_t>(phase < 128U ? phase : 255U - phase);
}

uint8_t ScaleTriangle(uint8_t value, uint8_t minimum, uint8_t span)
{
    return static_cast<uint8_t>(
        minimum
        + (static_cast<uint32_t>(span) * value) / 127U);
}

uint8_t LoadMovingValue(std::size_t event, uint32_t step)
{
    const uint8_t controller = kLoadMovingControllers[event];
    if(controller == 24U || controller == 25U)
    {
        const uint8_t part = kLoadMovingParts[event];
        return ScaleTriangle(
            TriangleValue(step, kLoadPartOffsets[part]), 16U, 110U);
    }
    if(controller == 29U)
        return TriangleValue(step, kLoadRateOffset);
    if(controller == 28U)
        return ScaleTriangle(
            TriangleValue(step, kLoadMixOffset), 32U, 95U);
    return TriangleValue(step, kLoadDepthOffset);
}

bool SendMusicalCheckpointAudition(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    std::cout << "musical checkpoint audition: initial silence"
              << std::endl;
    Pause(kAuditionInitialMilliseconds);

    for(const MusicalCheckpointMachine& machine : kMusicalCheckpointMachines)
    {
        std::cout << "musical checkpoint audition: " << machine.name
                  << " setup" << std::endl;
        if(!midi.ControlChange(
               0U,
               variasynth::kStructureSelectController,
               variasynth::RepresentativeMidiSelection(machine.structure))
           || !SendPartControls(midi, 0U, kAuditionSetupControls))
            return false;
        Pause(kAuditionSetupMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " dry chord" << std::endl;
        if(!SendChord(midi, 0U, machine.notes))
            return false;
        Pause(kAuditionDryMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " pan left" << std::endl;
        if(!midi.ControlChange(0U, 10U, 16U))
            return false;
        Pause(kAuditionControlMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " pan right" << std::endl;
        if(!midi.ControlChange(0U, 10U, 112U))
            return false;
        Pause(kAuditionControlMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " centered lower level" << std::endl;
        if(!SendPartControls(
               midi, 0U, kAuditionCenteredLowControls))
            return false;
        Pause(kAuditionControlMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " filtered" << std::endl;
        if(!SendPartControls(midi, 0U, kAuditionFilteredControls))
            return false;
        Pause(kAuditionFilteredMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " dry-phase cleanup" << std::endl;
        if(!AllNotesOff(midi))
            return false;
        Pause(kAuditionSettleMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " contour chord" << std::endl;
        if(!SendPartControls(midi, 0U, kAuditionContourControls)
           || !SendChord(midi, 0U, machine.notes))
            return false;
        Pause(kAuditionContourMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " contour cleanup" << std::endl;
        if(!AllNotesOff(midi))
            return false;
        Pause(kAuditionContourMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " motion chord" << std::endl;
        if(!SendPartControls(midi, 0U, kAuditionFilterResetControls)
           || !SendPartControls(midi, 0U, kAuditionMotionControls)
           || !SendChord(midi, 0U, machine.notes))
            return false;
        Pause(kAuditionMotionInitialMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " faster/deeper motion" << std::endl;
        if(!SendPartControls(
               midi, 0U, kAuditionFasterMotionControls))
            return false;
        Pause(kAuditionMotionChangedMilliseconds);

        std::cout << "musical checkpoint audition: " << machine.name
                  << " motion cleanup" << std::endl;
        if(!midi.ControlChange(0U, 28U, 0U) || !AllNotesOff(midi))
            return false;
        Pause(kAuditionSettleMilliseconds);
    }

    std::cout << "musical checkpoint audition: final reset" << std::endl;
    if(!SendPartControls(midi, 0U, kMotionResetControls)
       || !SelectAllParts(
           midi,
           variasynth::RepresentativeMidiSelection(
               variasynth::StructureId::Modaline))
       || !AllNotesOff(midi))
        return false;
    Pause(kAuditionFinalMilliseconds);
    return true;
}

bool SendMusicalCheckpointLoad(MidiSender& midi)
{
    if(!AllNotesOff(midi))
        return false;
    std::cout << "musical checkpoint load: initial silence" << std::endl;
    Pause(kLoadInitialMilliseconds);

    std::cout << "musical checkpoint load: select Glassine" << std::endl;
    if(!SelectAllParts(
           midi,
           variasynth::RepresentativeMidiSelection(
               variasynth::StructureId::Glassine)))
        return false;
    Pause(kLoadSelectionMilliseconds);

    std::cout << "musical checkpoint load: bounded setup" << std::endl;
    if(!SendAllPartControls(midi, kLoadLevelPanControls))
        return false;
    Pause(kLoadSetupPacketSeparationMilliseconds);
    if(!SendAllPartControls(midi, kLoadFilterControls))
        return false;
    Pause(kLoadSetupPacketSeparationMilliseconds);
    if(!SendAllPartControls(midi, kLoadContourControls))
        return false;
    Pause(kLoadSetupPacketSeparationMilliseconds);
    if(!SendPartControls(midi, 0U, kLoadMaximumMotionControls))
        return false;
    Pause(kLoadPostSetupMilliseconds);

    std::cout << "musical checkpoint load: eight voices" << std::endl;
    if(!FillEightSlots(midi))
        return false;
    Pause(kLoadFilledMilliseconds);

    std::cout << "musical checkpoint load: 120 moving groups"
              << std::endl;
    for(uint32_t step = 0U; step < kLoadMovingSteps; ++step)
    {
        uint8_t messages[kLoadMovingEventCount * 3U] = {};
        for(std::size_t event = 0U; event < kLoadMovingEventCount; ++event)
        {
            uint8_t* const message = &messages[event * 3U];
            message[0]
                = static_cast<uint8_t>(0xb0U | kLoadMovingParts[event]);
            message[1] = kLoadMovingControllers[event];
            message[2] = LoadMovingValue(event, step);
        }
        if(!midi.SendMessages(messages, sizeof(messages)))
            return false;
        Pause(kLoadMovingStepMilliseconds);
    }

    std::cout << "musical checkpoint load: cleanup" << std::endl;
    if(!AllNotesOff(midi)
       || !SendPartControls(midi, 0U, kMotionResetControls))
        return false;
    Pause(kLoadCleanupMilliseconds);
    return SelectAllParts(
        midi,
        variasynth::RepresentativeMidiSelection(
            variasynth::StructureId::Modaline));
}

bool SendMusicalCheckpoint(MidiSender& midi, const std::string& fixture)
{
    if(fixture == "audition")
        return SendMusicalCheckpointAudition(midi);
    if(fixture == "load")
        return SendMusicalCheckpointLoad(midi);
    return false;
}

bool SendSoak(
    MidiSender& midi, uint32_t seconds, uint8_t selected_controller)
{
    static constexpr uint8_t controllers[11] = {
        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
    };
    static constexpr uint32_t phase_offsets[11] = {
        0U, 23U, 43U, 71U, 101U, 131U, 167U, 199U, 223U, 241U, 251U,
    };

    if(!AllNotesOff(midi))
        return false;
    Pause(250);
    if(!SelectCatalogParts(midi))
        return false;
    Pause(100);

    // Isolated comparisons begin from the same Part targets. Pace each group
    // below the analog callback's bounded 16-event service limit.
    if(selected_controller != 0U)
    {
        for(uint8_t controller_index = 0; controller_index < 9U;
            ++controller_index)
        {
            for(uint8_t channel = 0; channel < 4U; ++channel)
            {
                if(!midi.ControlChange(
                       channel, controllers[controller_index], 64U))
                    return false;
            }
            Pause(10);
        }
        Pause(25);
    }

    const uint8_t notes[4][2] = {
        {48, 60},
        {36, 43},
        {67, 74},
        {72, 79},
    };
    for(uint8_t channel = 0; channel < 4; ++channel)
    {
        for(uint8_t note_index = 0; note_index < 2; ++note_index)
        {
            if(!midi.NoteOn(
                   channel, notes[channel][note_index], 104 + channel * 3))
                return false;
        }
    }

    const auto started = std::chrono::steady_clock::now();
    const auto deadline = started + std::chrono::seconds(seconds);
    auto       next_progress = started + std::chrono::seconds(30);
    uint32_t   step          = 0;

    if(selected_controller == 0U)
        std::cout << "Sweeping CC 17-27 on all four Parts for "
                  << seconds << " seconds\n";
    else
        std::cout << "Sweeping only CC "
                  << static_cast<unsigned>(selected_controller)
                  << " on all four Parts for " << seconds << " seconds\n";

    while(std::chrono::steady_clock::now() < deadline)
    {
        for(uint8_t controller_index = 0; controller_index < 11U;
            ++controller_index)
        {
            const uint8_t controller = controllers[controller_index];
            if(selected_controller != 0U
               && controller != selected_controller)
                continue;

            // One controller group is at most four events, including for the
            // common filter's conservatively high-cost CC 24/25/27. Give the
            // device two 48-frame callback periods before the next group so
            // the all-control soak never manufactures a 20-high-cost burst.
            for(uint8_t channel = 0; channel < 4; ++channel)
            {
                const uint32_t offset
                    = static_cast<uint32_t>(channel) * 37U;
                if(!midi.ControlChange(
                       channel,
                       controller,
                       TriangleValue(
                           step,
                           offset + phase_offsets[controller_index])))
                    return false;
            }
            Pause(2);
        }

        ++step;
        Pause(100);

        const auto now = std::chrono::steady_clock::now();
        if(now >= next_progress)
        {
            const auto elapsed
                = std::chrono::duration_cast<std::chrono::seconds>(
                      now - started)
                      .count();
            std::cout << "soak progress: " << elapsed << " / " << seconds
                      << " seconds\n";
            next_progress += std::chrono::seconds(30);
        }
    }

    if(!AllNotesOff(midi))
        return false;
    Pause(2000);
    return true;
}

bool SendHighCostBursts(MidiSender&       midi,
                        uint32_t          seconds,
                        const std::string& kind)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(250);

    const variasynth::StructureId preselection = BurstPreselection(kind);
    if(preselection != variasynth::StructureId::Invalid)
    {
        std::cout << "High-cost burst preselection: "
                  << CatalogStructureName(preselection)
                  << " on all four Parts\n";
        if(!SelectAllParts(
               midi,
               variasynth::RepresentativeMidiSelection(preselection)))
            return false;
        Pause(100);
    }

    const uint8_t notes[4][2] = {
        {48, 60},
        {36, 43},
        {67, 74},
        {72, 79},
    };
    for(uint8_t channel = 0; channel < 4U; ++channel)
    {
        for(uint8_t note_index = 0; note_index < 2U; ++note_index)
        {
            if(!midi.NoteOn(
                   channel, notes[channel][note_index], 104 + channel * 3U))
                return false;
        }
    }
    Pause(250);

    constexpr uint32_t kEventsPerBurst = 40U;
    uint8_t            messages[kEventsPerBurst * 3U] = {};
    const auto started  = std::chrono::steady_clock::now();
    const auto deadline = started + std::chrono::seconds(seconds);
    uint32_t   step     = 0U;

    std::cout << "Sending 40-event " << kind
              << " bursts every 100 ms for " << seconds << " seconds\n";
    while(std::chrono::steady_clock::now() < deadline)
    {
        for(uint32_t event = 0; event < kEventsPerBurst; ++event)
        {
            const uint8_t channel = static_cast<uint8_t>(event & 3U);
            uint8_t* const message = &messages[event * 3U];
            if(kind == "cc16")
            {
                message[0] = static_cast<uint8_t>(0xb0U | channel);
                message[1] = 16U;
                message[2] = TriangleValue(
                    step * 13U, event * 23U + channel * 31U);
            }
            else if(kind == "pitch")
            {
                const uint16_t bend = static_cast<uint16_t>(
                    (step * 977U + event * 379U) & 0x3fffU);
                message[0] = static_cast<uint8_t>(0xe0U | channel);
                message[1] = static_cast<uint8_t>(bend & 0x7fU);
                message[2] = static_cast<uint8_t>((bend >> 7U) & 0x7fU);
            }
            else
            {
                message[0] = static_cast<uint8_t>(0x90U | channel);
                message[1] = static_cast<uint8_t>(
                    36U + (step * 3U + event * 5U) % 48U);
                message[2] = static_cast<uint8_t>(
                    88U + (step * 7U + event * 11U) % 40U);
            }
        }

        if(!midi.SendMessages(messages, sizeof(messages)))
            return false;
        ++step;
        Pause(100);
    }

    if(!AllNotesOff(midi))
        return false;
    Pause(2000);
    return true;
}

bool SendHeldVoices(
    MidiSender& midi, uint32_t seconds, uint8_t voice_count)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(250);

    const uint8_t notes[4][2] = {
        {48, 60},
        {36, 43},
        {67, 74},
        {72, 79},
    };
    for(uint8_t voice_index = 0; voice_index < voice_count;
        ++voice_index)
    {
        const uint8_t channel
            = static_cast<uint8_t>(voice_index % 4U);
        const uint8_t note_index
            = static_cast<uint8_t>(voice_index / 4U);
        if(!midi.NoteOn(
               channel, notes[channel][note_index], 104 + channel * 3))
            return false;
    }

    std::cout << "Holding " << static_cast<unsigned>(voice_count)
              << " unchanged voice"
              << (voice_count == 1 ? "" : "s") << " for " << seconds
              << " seconds\n";
    Pause(seconds * 1000U);

    if(!AllNotesOff(midi))
        return false;
    Pause(2000);
    return true;
}

bool SendArpeggio(MidiSender& midi,
                  uint32_t    seconds,
                  uint8_t     channel,
                  uint32_t    interval_milliseconds)
{
    if(!AllNotesOff(midi))
        return false;
    Pause(250);

    static constexpr uint8_t notes[] = {
        36, 43, 48, 55, 60, 67, 72, 79,
    };
    const auto deadline
        = std::chrono::steady_clock::now()
          + std::chrono::seconds(seconds);
    uint32_t step          = 0;
    uint8_t  previous_note = 0;
    bool     note_active   = false;

    std::cout << "Sending a sequential arpeggio to Part "
              << static_cast<unsigned>(channel + 1U) << " every "
              << interval_milliseconds << " ms for " << seconds
              << " seconds\n";

    while(std::chrono::steady_clock::now() < deadline)
    {
        if(note_active && !midi.NoteOff(channel, previous_note))
            return false;

        const uint8_t note
            = notes[step % (sizeof(notes) / sizeof(notes[0]))];
        const uint8_t velocity
            = static_cast<uint8_t>(88U + (step * 17U) % 40U);
        if(!midi.NoteOn(channel, note, velocity))
            return false;

        previous_note = note;
        note_active   = true;
        ++step;
        Pause(interval_milliseconds);
    }

    if(note_active && !midi.NoteOff(channel, previous_note))
        return false;
    if(!AllNotesOff(midi))
        return false;
    Pause(2000);
    return true;
}

bool ParseUnsigned(const char* text, uint32_t& result)
{
    char*              end   = nullptr;
    const unsigned long value = std::strtoul(text, &end, 10);
    if(text[0] == '\0' || end == nullptr || *end != '\0' || value == 0
       || value > 3600UL)
        return false;
    result = static_cast<uint32_t>(value);
    return true;
}

bool ParseMidiByte(const char* text, uint8_t& result)
{
    char*              end   = nullptr;
    const unsigned long value = std::strtoul(text, &end, 10);
    if(text[0] == '\0' || end == nullptr || *end != '\0' || value > 127UL)
        return false;
    result = static_cast<uint8_t>(value);
    return true;
}

bool ParseOptions(int argc, char** argv, Options& options)
{
    for(int index = 1; index < argc; ++index)
    {
        if(std::strcmp(argv[index], "--soak-seconds") == 0)
        {
            if(index + 1 >= argc
               || !ParseUnsigned(argv[++index], options.soak_seconds))
                return false;
        }
        else if(std::strcmp(argv[index], "--soak-controller") == 0)
        {
            if(index + 1 >= argc
               || !ParseMidiByte(
                   argv[++index], options.soak_controller)
               || options.soak_controller < 17U
               || options.soak_controller > 27U)
                return false;
        }
        else if(std::strcmp(argv[index], "--hold-seconds") == 0)
        {
            if(index + 1 >= argc
               || !ParseUnsigned(argv[++index], options.hold_seconds))
                return false;
        }
        else if(std::strcmp(argv[index], "--held-voices") == 0)
        {
            uint32_t value = 0;
            if(index + 1 >= argc
               || !ParseUnsigned(argv[++index], value)
               || value > 8U)
                return false;
            options.held_voices = static_cast<uint8_t>(value);
        }
        else if(std::strcmp(argv[index], "--arpeggio-seconds") == 0)
        {
            if(index + 1 >= argc
               || !ParseUnsigned(
                   argv[++index], options.arpeggio_seconds))
                return false;
        }
        else if(std::strcmp(argv[index], "--burst-seconds") == 0)
        {
            if(index + 1 >= argc
               || !ParseUnsigned(argv[++index], options.burst_seconds))
                return false;
        }
        else if(std::strcmp(argv[index], "--burst-kind") == 0)
        {
            if(index + 1 >= argc)
                return false;
            options.burst_kind = argv[++index];
            if(options.burst_kind != "cc16"
               && options.burst_kind != "pitch"
               && options.burst_kind != "note")
                return false;
        }
        else if(std::strcmp(argv[index], "--arpeggio-interval-ms") == 0)
        {
            uint32_t value = 0;
            if(index + 1 >= argc
               || !ParseUnsigned(argv[++index], value)
               || value < 4U || value > 2000U)
                return false;
            options.arpeggio_interval_milliseconds = value;
        }
        else if(std::strcmp(argv[index], "--arpeggio-part") == 0)
        {
            uint32_t value = 0;
            if(index + 1 >= argc
               || !ParseUnsigned(argv[++index], value)
               || value > 4U)
                return false;
            options.arpeggio_channel
                = static_cast<uint8_t>(value - 1U);
        }
        else if(std::strcmp(argv[index], "--panic") == 0)
        {
            options.panic = true;
        }
        else if(std::strcmp(argv[index], "--self-test") == 0)
        {
            options.self_test = true;
        }
        else if(std::strcmp(argv[index], "--catalog-lifecycle") == 0)
        {
            if(index + 2 >= argc)
                return false;
            options.catalog_lifecycle_fixture = argv[++index];
            if(!IsCatalogLifecycleFixtureName(
                   options.catalog_lifecycle_fixture))
                return false;
            if(std::strcmp(argv[++index], "CONFIRM_SEND") != 0)
                return false;
        }
        else if(std::strcmp(argv[index], "--musical-checkpoint") == 0)
        {
            if(index + 2 >= argc)
                return false;
            options.musical_checkpoint_fixture = argv[++index];
            if(!IsMusicalCheckpointRequest(
                   options.musical_checkpoint_fixture,
                   argv[++index]))
                return false;
        }
        else if(std::strcmp(argv[index], "--cc") == 0)
        {
            uint32_t part = 0;
            if(index + 3 >= argc
               || !ParseUnsigned(argv[++index], part)
               || part > 4U
               || !ParseMidiByte(
                   argv[++index], options.control_change_number)
               || !ParseMidiByte(
                   argv[++index], options.control_change_value))
                return false;
            options.control_change_channel
                = static_cast<uint8_t>(part - 1U);
            options.control_change = true;
        }
        else if(std::strcmp(argv[index], "--channel-pressure") == 0)
        {
            uint32_t part = 0;
            if(index + 2 >= argc
               || !ParseUnsigned(argv[++index], part)
               || part == 0U || part > 4U
               || !ParseMidiByte(
                   argv[++index], options.channel_pressure_value))
                return false;
            options.channel_pressure_channel
                = static_cast<uint8_t>(part - 1U);
            options.channel_pressure = true;
        }
        else if(std::strcmp(argv[index], "--device") == 0)
        {
            if(index + 1 >= argc)
                return false;
            options.device_name = argv[++index];
            // The name is matched as a fragment, so an empty one would
            // select whichever MIDI destination happens to be listed first.
            if(options.device_name.empty())
                return false;
        }
        else if(std::strcmp(argv[index], "--device-occurrence") == 0)
        {
            if(index + 1 >= argc
               || !ParseUnsigned(
                   argv[++index], options.device_occurrence)
               || options.device_occurrence > 32U)
                return false;
        }
        else
        {
            return false;
        }
    }
    const unsigned selected_modes
        = static_cast<unsigned>(options.soak_seconds != 0)
          + static_cast<unsigned>(options.hold_seconds != 0)
          + static_cast<unsigned>(options.arpeggio_seconds != 0)
          + static_cast<unsigned>(options.burst_seconds != 0)
          + static_cast<unsigned>(options.control_change)
          + static_cast<unsigned>(options.channel_pressure)
          + static_cast<unsigned>(
              !options.catalog_lifecycle_fixture.empty())
          + static_cast<unsigned>(
              !options.musical_checkpoint_fixture.empty())
          + static_cast<unsigned>(options.panic)
          + static_cast<unsigned>(options.self_test);
    return selected_modes <= 1
           && (options.soak_seconds != 0
               || options.soak_controller == 0U)
           && (options.hold_seconds != 0 || options.held_voices == 8)
           && (options.arpeggio_seconds != 0
               || (options.arpeggio_interval_milliseconds == 125
                   && options.arpeggio_channel == 1))
           && ((options.burst_seconds != 0)
               == !options.burst_kind.empty());
}

} // namespace

int main(int argc, char** argv)
{
    Options options;
    if(!ParseOptions(argc, argv, options))
    {
        std::cerr
            << "Usage: midi_probe [--device NAME]"
               " [--device-occurrence 1..32]"
               " [--soak-seconds 1..3600"
               " [--soak-controller 17..27] |"
               " --hold-seconds 1..3600 [--held-voices 1..8] |"
               " --arpeggio-seconds 1..3600"
               " [--arpeggio-part 1..4]"
               " [--arpeggio-interval-ms 4..2000] |"
               " --burst-seconds 1..3600"
               " --burst-kind cc16|pitch|note |"
               " --catalog-lifecycle"
               " noteoff|matrix-rapid|product-rapid|product-isolated|"
               "pending|churn"
               " CONFIRM_SEND |"
               " --musical-checkpoint audition|load CONFIRM_SEND |"
               " --cc PART CONTROLLER VALUE |"
               " --channel-pressure PART VALUE |"
               " --panic | --self-test]\n";
        return EXIT_FAILURE;
    }

    if(options.self_test)
        return MidiProbeSelfTest() ? EXIT_SUCCESS : EXIT_FAILURE;

    const MIDIEndpointRef destination = FindDestination(
        options.device_name, options.device_occurrence);
    if(destination == 0)
    {
        std::cerr << "No MIDI destination occurrence "
                  << options.device_occurrence << " contains: "
                  << options.device_name << '\n';
        return EXIT_FAILURE;
    }

    MidiSender midi;
    bool passed = midi.Init(destination);
    if(passed && options.panic)
        passed = GlobalPanic(midi);
    else if(passed && options.control_change)
        passed = midi.ControlChange(options.control_change_channel,
                                    options.control_change_number,
                                    options.control_change_value);
    else if(passed && options.channel_pressure)
        passed = midi.ChannelPressure(options.channel_pressure_channel,
                                      options.channel_pressure_value);
    else if(passed && options.soak_seconds != 0)
        passed = SendSoak(
            midi, options.soak_seconds, options.soak_controller);
    else if(passed && options.hold_seconds != 0)
        passed = SendHeldVoices(
            midi, options.hold_seconds, options.held_voices);
    else if(passed && options.arpeggio_seconds != 0)
        passed = SendArpeggio(
            midi,
            options.arpeggio_seconds,
            options.arpeggio_channel,
            options.arpeggio_interval_milliseconds);
    else if(passed && options.burst_seconds != 0)
        passed = SendHighCostBursts(
            midi, options.burst_seconds, options.burst_kind);
    else if(passed && !options.catalog_lifecycle_fixture.empty())
        passed = SendCatalogLifecycle(
            midi, options.catalog_lifecycle_fixture);
    else if(passed && !options.musical_checkpoint_fixture.empty())
        passed = SendMusicalCheckpoint(
            midi, options.musical_checkpoint_fixture);
    else if(passed)
        passed = SendProbe(midi);
    if(!passed)
    {
        std::cerr << "CoreMIDI probe failed\n";
        return EXIT_FAILURE;
    }

    if(options.panic)
        std::cout << "Global panic and legacy cleanup sent to Parts 1-4\n";
    else if(options.control_change)
        std::cout << "Sent Part "
                  << static_cast<unsigned>(
                         options.control_change_channel + 1U)
                  << " CC "
                  << static_cast<unsigned>(options.control_change_number)
                  << " = "
                  << static_cast<unsigned>(options.control_change_value)
                  << '\n';
    else if(options.channel_pressure)
        std::cout << "Sent Part "
                  << static_cast<unsigned>(
                         options.channel_pressure_channel + 1U)
                  << " Channel Pressure = "
                  << static_cast<unsigned>(options.channel_pressure_value)
                  << '\n';
    else if(options.soak_seconds != 0)
    {
        std::cout << "Eight-voice MIDI soak completed";
        if(options.soak_controller != 0U)
            std::cout << " for CC "
                      << static_cast<unsigned>(options.soak_controller);
        std::cout << '\n';
    }
    else if(options.hold_seconds != 0)
        std::cout << "Held-voice MIDI control completed\n";
    else if(options.arpeggio_seconds != 0)
        std::cout << "Sequential arpeggio MIDI control completed\n";
    else if(options.burst_seconds != 0)
        std::cout << "High-cost MIDI burst control completed for "
                  << options.burst_kind << '\n';
    else if(!options.catalog_lifecycle_fixture.empty())
        std::cout << "Catalog lifecycle fixture completed: "
                  << options.catalog_lifecycle_fixture << '\n';
    else if(!options.musical_checkpoint_fixture.empty())
        std::cout << "Musical checkpoint fixture completed: "
                  << options.musical_checkpoint_fixture << '\n';
    else
        std::cout << "Four-Part MIDI probe completed\n";
    return EXIT_SUCCESS;
}
