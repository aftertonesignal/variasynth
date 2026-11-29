#pragma once

#include "engine/engine.hpp"

namespace variasynth_test
{

/** Test-only owner that keeps portable voice storage explicit. */
class Voice final : public variasynth::VoiceSlot
{
  public:
    void Init(float sample_rate, const variasynth::dsp::SineTable* sine_table)
    {
        variasynth::VoiceSlot::Init(sample_rate, sine_table, delay_line_);
    }

  private:
    variasynth::StringlineDelayLine delay_line_ = {};
};

/**
 * Test-only owner; embedded code keeps this storage as a separate BSS symbol.
 */
class Engine final : public variasynth::Engine
{
  public:
    void Init(float sample_rate)
    {
        variasynth::Engine::Init(sample_rate, storage_);
    }

  private:
    variasynth::EngineStorage storage_;
};

} // namespace variasynth_test
