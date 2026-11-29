#include "engine/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{

constexpr uint32_t kSampleRate = 48000;

using Engine  = variasynth::Engine;
using Frame   = variasynth::StereoFrame;
using Storage = variasynth::EngineStorage;

struct MidiEvent
{
    uint32_t frame;
    enum class Type : uint8_t
    {
        NoteOn,
        NoteOff,
        ChannelPressure,
        AllNotesOff,
    } type;
    uint8_t  channel;
    uint8_t  data_one;
    uint8_t  data_two;
};

void WriteU16(std::ofstream& stream, uint16_t value)
{
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8U),
    };
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void WriteU32(std::ofstream& stream, uint32_t value)
{
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8U),
        static_cast<uint8_t>(value >> 16U),
        static_cast<uint8_t>(value >> 24U),
    };
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

bool WriteFloatWav(const std::string& path,
                   const std::vector<Frame>& frames)
{
    std::ofstream stream(path, std::ios::binary);
    if(!stream)
        return false;

    const uint32_t data_size
        = static_cast<uint32_t>(frames.size() * sizeof(Frame));

    stream.write("RIFF", 4);
    WriteU32(stream, 36U + data_size);
    stream.write("WAVE", 4);
    stream.write("fmt ", 4);
    WriteU32(stream, 16);
    WriteU16(stream, 3); // IEEE float
    WriteU16(stream, 2);
    WriteU32(stream, kSampleRate);
    WriteU32(stream, kSampleRate * 2U * sizeof(float));
    WriteU16(stream, 2U * sizeof(float));
    WriteU16(stream, 32);
    stream.write("data", 4);
    WriteU32(stream, data_size);
    stream.write(reinterpret_cast<const char*>(frames.data()), data_size);
    // Buffered bytes reach the file only on flush; a full disk must
    // not be reported as a written file.
    stream.flush();
    return static_cast<bool>(stream);
}

uint32_t At(double seconds)
{
    return static_cast<uint32_t>(seconds * static_cast<double>(kSampleRate));
}

} // namespace

int main(int argc, char** argv)
{
    if(argc != 2)
    {
        std::cerr << "usage: render_demo OUTPUT.wav\n";
        return EXIT_FAILURE;
    }

    using Type = MidiEvent::Type;
    std::vector<MidiEvent> events = {
        // Rainplate: clustered melodic strikes.
        {At(0.50), Type::NoteOn, 0U, 60U, 112U},
        {At(0.95), Type::NoteOn, 0U, 64U, 110U},
        {At(1.40), Type::NoteOn, 0U, 67U, 108U},
        {At(1.85), Type::NoteOn, 0U, 72U, 106U},
        {At(3.25), Type::AllNotesOff, 0U, 0U, 0U},

        // Tautwire: bass-to-mid plucks.
        {At(3.75), Type::NoteOn, 1U, 36U, 118U},
        {At(4.20), Type::NoteOn, 1U, 43U, 115U},
        {At(4.65), Type::NoteOn, 1U, 48U, 112U},
        {At(5.10), Type::NoteOn, 1U, 55U, 109U},
        {At(6.75), Type::AllNotesOff, 1U, 0U, 0U},

        // Prism Knock: syncopated notes with explicit releases.
        {At(7.25), Type::NoteOn, 2U, 67U, 108U},
        {At(7.48), Type::NoteOff, 2U, 67U, 0U},
        {At(7.65), Type::NoteOn, 2U, 74U, 112U},
        {At(7.82), Type::NoteOff, 2U, 74U, 0U},
        {At(8.05), Type::NoteOn, 2U, 70U, 105U},
        {At(8.38), Type::NoteOff, 2U, 70U, 0U},
        {At(8.55), Type::NoteOn, 2U, 79U, 114U},
        {At(8.82), Type::NoteOff, 2U, 79U, 0U},
        {At(9.50), Type::AllNotesOff, 2U, 0U, 0U},

        // Frostbow: held physical tones with pressure motion and release.
        {At(10.00), Type::ChannelPressure, 3U, 20U, 0U},
        {At(10.25), Type::NoteOn, 3U, 72U, 104U},
        {At(10.80), Type::ChannelPressure, 3U, 100U, 0U},
        {At(11.35), Type::ChannelPressure, 3U, 45U, 0U},
        {At(11.90), Type::ChannelPressure, 3U, 115U, 0U},
        {At(12.45), Type::NoteOff, 3U, 72U, 0U},
        {At(12.80), Type::ChannelPressure, 3U, 0U, 0U},
        {At(12.80), Type::NoteOn, 3U, 77U, 108U},
        {At(13.10), Type::ChannelPressure, 3U, 88U, 0U},
        {At(14.20), Type::NoteOff, 3U, 77U, 0U},
        {At(14.80), Type::AllNotesOff, 3U, 0U, 0U},

        // Two voices per canonical Part: the complete boot Performance.
        {At(15.50), Type::NoteOn, 0U, 48U, 104U},
        {At(15.50), Type::NoteOn, 0U, 60U, 104U},
        {At(15.50), Type::NoteOn, 1U, 36U, 107U},
        {At(15.50), Type::NoteOn, 1U, 43U, 107U},
        {At(15.50), Type::NoteOn, 2U, 67U, 110U},
        {At(15.50), Type::NoteOn, 2U, 74U, 110U},
        {At(15.50), Type::NoteOn, 3U, 72U, 113U},
        {At(15.50), Type::NoteOn, 3U, 79U, 113U},
        {At(17.00), Type::NoteOff, 0U, 48U, 0U},
        {At(17.00), Type::NoteOff, 0U, 60U, 0U},
        {At(17.00), Type::NoteOff, 1U, 36U, 0U},
        {At(17.00), Type::NoteOff, 1U, 43U, 0U},
        {At(17.00), Type::NoteOff, 2U, 67U, 0U},
        {At(17.00), Type::NoteOff, 2U, 74U, 0U},
        {At(17.00), Type::NoteOff, 3U, 72U, 0U},
        {At(17.00), Type::NoteOff, 3U, 79U, 0U},
        {At(18.50), Type::AllNotesOff, 0U, 0U, 0U},
        {At(18.50), Type::AllNotesOff, 1U, 0U, 0U},
        {At(18.50), Type::AllNotesOff, 2U, 0U, 0U},
        {At(18.50), Type::AllNotesOff, 3U, 0U, 0U},
    };

    std::stable_sort(events.begin(), events.end(), [](const MidiEvent& a,
                                                       const MidiEvent& b) {
        return a.frame < b.frame;
    });

    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    const variasynth::StructureId expected[] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Phasine,
        variasynth::StructureId::Glassine,
    };
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        if(engine.PartProgram(part).structure_id != expected[part])
        {
            std::cerr << "factory Performance does not match Part order\n";
            return EXIT_FAILURE;
        }
    }

    const uint32_t total_frames = At(20.5);
    std::vector<Frame> output(total_frames);

    std::size_t event_index = 0;
    uint32_t    position    = 0;
    bool        valid       = true;
    while(position < total_frames)
    {
        while(event_index < events.size()
              && events[event_index].frame == position)
        {
            const auto& event = events[event_index++];
            switch(event.type)
            {
                case Type::NoteOn:
                    valid = engine.NoteOn(event.channel,
                                          event.data_one,
                                          event.data_two)
                            && valid;
                    break;
                case Type::NoteOff:
                    engine.NoteOff(event.channel, event.data_one);
                    break;
                case Type::ChannelPressure:
                    engine.ChannelPressure(event.channel, event.data_one);
                    break;
                case Type::AllNotesOff:
                    engine.AllNotesOff(event.channel);
                    break;
            }
        }

        uint32_t next = std::min<uint32_t>(position + 48U, total_frames);
        if(event_index < events.size())
            next = std::min(next, events[event_index].frame);
        engine.Render(output.data() + position, next - position);
        position = next;
    }

    float raw_peak = 0.0f;
    for(const auto& frame : output)
    {
        if(!std::isfinite(frame.left) || !std::isfinite(frame.right))
            valid = false;
        raw_peak = std::max(
            raw_peak, std::max(std::fabs(frame.left), std::fabs(frame.right)));
    }
    const float shared_gain = raw_peak > 0.0f ? 0.72f / raw_peak : 0.0f;
    float       wav_peak    = 0.0f;
    for(auto& frame : output)
    {
        frame.left *= shared_gain;
        frame.right *= shared_gain;
        wav_peak = std::max(
            wav_peak, std::max(std::fabs(frame.left), std::fabs(frame.right)));
    }

    if(!valid || raw_peak <= 0.0f || wav_peak > 0.720001f
       || !WriteFloatWav(argv[1], output))
    {
        std::cerr << "could not render or write " << argv[1] << '\n';
        return EXIT_FAILURE;
    }

    const auto diagnostics = engine.Diagnostics();
    std::cout << "wrote " << argv[1] << "\n"
              << "frames: " << diagnostics.rendered_frames << "\n"
              << "note-ons: " << diagnostics.note_on_count << "\n"
              << "voice steals: " << diagnostics.stolen_voice_count << "\n"
              << "compatible retargets: "
              << diagnostics.compatible_retarget_count << "\n"
              << "incompatible replacements: "
              << diagnostics.incompatible_replacement_count << "\n"
              << "raw peak: " << raw_peak << "\n"
              << "shared listener gain: " << shared_gain << "\n"
              << "wav peak: " << wav_peak << '\n';
    return EXIT_SUCCESS;
}
