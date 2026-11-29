#pragma once

#include "controller_router.hpp"
#include "engine/performance_state.hpp"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <memory>

#if JUCE_MAC
namespace variasynth
{
namespace controller
{
class StandaloneStateClient;
}
}
#endif

class VariasynthControlProcessor final : public juce::AudioProcessor
{
  public:
    using ParameterState = juce::AudioProcessorValueTreeState;

    static constexpr int kStateSchemaVersion = 2;
    static constexpr int kLegacyStateSchemaVersion = 1;
    static constexpr const char* kRoutePartParameterId = "route_part";

    VariasynthControlProcessor();
    ~VariasynthControlProcessor() override;

    void prepareToPlay(double sample_rate, int maximum_block_size) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer,
                      juce::MidiBuffer& midi_messages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override
    {
        return "Variasynth Control Dev";
    }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int size_in_bytes) override;

    ParameterState& ParameterStateForUi() { return parameters_; }
    const ParameterState& ParameterStateForUi() const { return parameters_; }
    void RequestPanic()
    {
        panic_requested_.store(true, std::memory_order_release);
    }
    bool HasStandaloneStateTransport() const;
    bool DeviceStateReadyForUi() const;
    bool DeviceStateTransactionActiveForUi() const;
    juce::String DeviceStateStatusText() const;
    void RequestDeviceStateReconnect();
    uint8_t SelectedPartForUi() const { return SelectedPart(); }
    void SelectPartForUi(uint8_t part);
    bool ReadSelectedProgram(variasynth::Program* output) const;
    bool RequestSelectedProgram(const variasynth::Program& proposal);
    /** The Part is named by the caller, not read back from the parameter. */
    bool RequestProgramForUi(uint8_t part,
                             const variasynth::Program& proposal);
    bool ReadPerformanceForUi(variasynth::PerformanceState* output) const;
    bool RequestPerformanceForUi(
        const variasynth::PerformanceState& proposal);
    bool ReadProjectPerformanceForUi(
        variasynth::PerformanceState* output) const;
    bool StoreProjectPerformanceForUi(
        const variasynth::PerformanceState& performance);
    uint64_t ProjectPerformanceGenerationForUi() const
    {
        return project_performance_generation_.load(
            std::memory_order_acquire);
    }
    static bool StandaloneStatePacketizationSelfTest();

  private:
    static ParameterState::ParameterLayout CreateParameterLayout();
    static bool DecodeSupportedState(
        const juce::ValueTree& state,
        variasynth::PerformanceState* performance);
    void AppendBatch(const variasynth::controller::MidiBatch& batch,
                     juce::MidiBuffer& destination,
                     int block_sample_count);
    uint8_t SelectedPart() const;
    uint8_t SelectedMidiChannel() const;

    variasynth::controller::ControllerRouter router_;
    variasynth::controller::MidiBatch        routing_batch_;
    juce::MidiBuffer                         routed_midi_;
    ParameterState                           parameters_;
    std::atomic<float>*                      route_part_parameter_ = nullptr;
    std::atomic<uint32_t>                    midi_channel_map_{0x03020100UL};
    std::atomic<bool>                        panic_requested_ = false;
    mutable juce::CriticalSection            project_performance_lock_;
    variasynth::PerformanceState             project_performance_{};
    std::atomic<uint64_t>                     project_performance_generation_{1U};
    bool                                     prepared_ = false;
#if JUCE_MAC
    std::unique_ptr<variasynth::controller::StandaloneStateClient>
        standalone_state_client_;
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        VariasynthControlProcessor)
};
