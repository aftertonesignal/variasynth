#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "dsp/primitives.hpp"

namespace variasynth
{

/**
 * Economical phase-distortion voice.
 *
 * The oscillator reads a sine table through a warped phase index rather than
 * distorting its output. Because every output sample is still a point on a
 * sine, harmonic content is bounded by the warp's slope discontinuity instead
 * of being manufactured without limit, which is why this needs no oversampling
 * where a wavefolder does.
 *
 * Phase distortion is an independently derived implementation of a documented
 * and long-unencumbered technique, acknowledged as a bounded functional
 * inspiration from mid-1980s Casio instruments. No waveform set, parameter
 * naming, preset content, or presentation is taken from any product.
 *
 * A distortion envelope drives brightness downward through the decay, which is
 * the spectral gesture of a struck object produced by a synthetic mechanism.
 * That is what places this Structure inside the melody-machine thesis rather
 * than making it a sustained filter voice wearing a percussive envelope.
 */
struct PhasineParameters
{
    float distortion         = 0.90f;
    float distortion_floor   = 0.12f;
    float distortion_seconds = 0.30f;
    float resonance          = 0.0f;
    float resonance_ratio    = 3.0f;
    float attack_seconds     = 0.002f;
    float decay_seconds      = 0.55f;
    float sustain_level      = 0.0f;
    float release_seconds    = 0.20f;
    float level              = 0.8f;
    float pan                = 0.0f;
};

struct PreparedPhasineVoice
{
    dsp::EnvelopeConfiguration envelope;
    float phase_increment      = 0.0f;
    float resonance_increment  = 0.0f;
    float distortion_peak      = 0.0f;
    float distortion_floor     = 0.0f;
    float distortion_coefficient = 0.0f;
    float alias_ceiling        = 0.0f;
    float brightness_coefficient = 0.0f;
    float resonance_mix        = 0.0f;
    float output_gain          = 0.0f;
    bool  resonant             = false;
    bool  valid                = false;
};

inline PreparedPhasineVoice PreparePhasineVoice(
    const PhasineParameters& input_parameters,
    float                            midi_note,
    float                            velocity,
    float                            sample_rate)
{
    PreparedPhasineVoice prepared;
    if(!(sample_rate > 1.0f))
        return prepared;

    midi_note = dsp::Clamp(midi_note, 0.0f, 127.0f);
    velocity  = dsp::Clamp(velocity, 0.0f, 1.0f);

    const float frequency  = dsp::MidiNoteToHz(midi_note);
    const float increment  = frequency / sample_rate;
    if(!(increment > 0.0f) || increment >= 0.5f)
        return prepared;

    const float resonance = dsp::Clamp(input_parameters.resonance, 0.0f, 1.0f);
    const float ratio     = dsp::Clamp(input_parameters.resonance_ratio,
                                   1.0f,
                                   12.0f);

    // Anti-aliasing without oversampling. The warp's slope discontinuity is
    // what generates high harmonics, so the distortion ceiling falls as the
    // fundamental rises. One clamp at preparation replaces doubling the entire
    // per-sample loop, which is what a wavefolder is forced to pay.
    const float alias_ceiling
        = dsp::Clamp(1.0f - increment * 14.0f, 0.15f, 0.97f);
    const float requested
        = dsp::Clamp(input_parameters.distortion, 0.0f, 1.0f) * 0.97f;
    const float floor_requested
        = dsp::Clamp(input_parameters.distortion_floor, 0.0f, 1.0f) * 0.97f;

    prepared.distortion_peak  = dsp::Clamp(requested, 0.0f, alias_ceiling);
    prepared.distortion_floor
        = dsp::Clamp(floor_requested, 0.0f, prepared.distortion_peak);

    const float distortion_seconds
        = dsp::Clamp(input_parameters.distortion_seconds, 0.002f, 8.0f);
    prepared.distortion_coefficient
        = 1.0f - std::exp(-1.0f / (distortion_seconds * sample_rate));

    prepared.alias_ceiling = alias_ceiling;
    // Live brightness is smoothed over about 5 ms, matching the smoothing the
    // accepted Structures use for audible continuous parameters. Without it a
    // 7-bit controller steps the warp breakpoint and zippers.
    prepared.brightness_coefficient
        = 1.0f - std::exp(-1.0f / (0.005f * sample_rate));
    prepared.phase_increment = increment;
    // The resonant partial is a sine at a multiple of the fundamental,
    // windowed once per cycle. A partial that would sit at or above Nyquist
    // cannot be rendered without folding back down, so such a note falls back
    // to the plain warp tone. Mixing toward a silenced partial instead would
    // leave a full-resonance high note inaudible while it still held a slot.
    const float resonance_increment = increment * ratio;
    prepared.resonant = resonance > 0.0f && resonance_increment < 0.5f;
    prepared.resonance_mix       = prepared.resonant ? resonance : 0.0f;
    prepared.resonance_increment
        = prepared.resonant ? resonance_increment : 0.0f;

    prepared.envelope = dsp::Envelope::Prepare(
        dsp::Clamp(input_parameters.attack_seconds, 0.0002f, 4.0f),
        dsp::Clamp(input_parameters.decay_seconds, 0.002f, 8.0f),
        dsp::Clamp(input_parameters.sustain_level, 0.0f, 1.0f),
        dsp::Clamp(input_parameters.release_seconds, 0.002f, 8.0f),
        sample_rate);

    const float level = dsp::Clamp(input_parameters.level, 0.0f, 1.0f);
    prepared.output_gain = level * velocity * 0.5f;

    prepared.valid = true;
    return prepared;
}

/**
 * Live brightness offset for a note relative to the peak it was struck with.
 *
 * A note's own peak was clamped to its alias ceiling at preparation, so the
 * published peak takes the same clamp before the difference is formed.
 * Without it, a high note whose requested peak exceeded its ceiling reads
 * every republication of an unchanged control as a brighter gesture and holds
 * the warp at the ceiling for the rest of the note.
 */
inline float PhasineBrightnessOffset(const PreparedPhasineVoice& prepared,
                                     float absolute_peak,
                                     float pressure_offset)
{
    return dsp::Clamp(
        dsp::Clamp(absolute_peak, 0.0f, prepared.alias_ceiling)
            - prepared.distortion_peak + pressure_offset,
        -0.97f,
        0.97f);
}

struct PhasineFrame
{
    float left;
    float right;
};

class PhasineVoice
{
  public:
    void Init(float sample_rate, const dsp::SineTable* sine_table)
    {
        sine_table_ = sine_table;
        envelope_.Init(sample_rate);
        Reset();
    }

    void Reset()
    {
        envelope_.Reset();
        prepared_        = {};
        phase_           = 0.0f;
        resonance_phase_ = 0.0f;
        distortion_      = 0.0f;
        brightness_offset_ = 0.0f;
        brightness_target_ = 0.0f;
        has_sounded_     = false;
        gated_           = false;
        active_          = false;
    }

    void Start(const PreparedPhasineVoice& prepared,
               float                       initial_brightness_offset = 0.0f)
    {
        if(!prepared.valid)
            return;
        prepared_        = prepared;
        phase_           = 0.0f;
        resonance_phase_ = 0.0f;
        distortion_ = prepared.distortion_peak;
        brightness_target_
            = dsp::Clamp(initial_brightness_offset, -0.97f, 0.97f);
        // A held performance gesture is already physical state when a fresh
        // note starts; it must not acquire an unintended smoothing attack.
        brightness_offset_ = brightness_target_;
        has_sounded_       = false;
        envelope_.Configure(prepared.envelope);
        envelope_.NoteOn();
        gated_  = true;
        active_ = true;
    }

    void Release()
    {
        envelope_.NoteOff();
        gated_ = false;
    }

    /**
     * Live brightness for a sounding voice.
     *
     * The argument is an absolute peak-distortion value on the same scale the
     * Program carries. It is turned into an offset from what this voice started
     * with, so leaving the control where the note was struck changes nothing
     * and the programmed envelope shape is preserved while being shifted.
     *
     * This is Phasine's Structure-internal continuously controllable parameter.
     * Modaline derives its whole recurrence at strike time and cannot have one;
     * here the distortion value is already recomputed every sample, so a live
     * offset costs one smoothing step and no new transcendental.
     */
    void SetBrightness(float absolute_peak, float pressure_offset)
    {
        if(!std::isfinite(absolute_peak) || !std::isfinite(pressure_offset))
            return;
        SetPreparedBrightness(
            dsp::Clamp(absolute_peak, 0.0f, 0.97f),
            dsp::Clamp(pressure_offset, -0.75f, 0.75f));
    }

    /** Bounded Engine publication path; arguments are already validated. */
    void SetPreparedBrightness(float absolute_peak, float pressure_offset)
    {
        brightness_target_ = PhasineBrightnessOffset(
            prepared_, absolute_peak, pressure_offset);
    }

    void Stop()
    {
        envelope_.Reset();
        gated_  = false;
        active_ = false;
    }

    PhasineFrame Process()
    {
        if(!active_)
            return {0.0f, 0.0f};

        phase_ += prepared_.phase_increment;
        bool cycle_started = false;
        if(phase_ >= 1.0f)
        {
            phase_ -= 1.0f;
            cycle_started = true;
        }

        // Brightness falls toward its floor across the note, which is the
        // struck-object gesture this Structure exists to produce.
        distortion_ += prepared_.distortion_coefficient
                       * (prepared_.distortion_floor - distortion_);

        // Two-segment phase warp. Both slopes are derived from one distortion
        // variable so the segments meet exactly at the breakpoint; lerping the
        // slopes independently would leave a phase step and an audible click
        // partway through the sweep.
        brightness_offset_ += prepared_.brightness_coefficient
                              * (brightness_target_ - brightness_offset_);
        const float shaped = dsp::Clamp(distortion_ + brightness_offset_,
                                        0.0f,
                                        prepared_.alias_ceiling);

        const float breakpoint = 0.5f * (1.0f - shaped);
        float       warped;
        if(phase_ < breakpoint)
            warped = phase_ / (1.0f - shaped);
        else
            warped = 0.5f + (phase_ - breakpoint) / (1.0f + shaped);

        float signal = sine_table_->LookupUnitPhase(
            warped >= 1.0f ? warped - 1.0f : warped);

        if(prepared_.resonant)
        {
            // The burst is hard-synced to the fundamental: it restarts at
            // phase zero every cycle. Without this it free-runs, and because
            // the window collapses to zero at the cycle end and returns to one
            // at the start, the product steps discontinuously by whatever the
            // unsynced sine happened to be. That is an audible click on every
            // cycle, loudest at note-start where amplitude and distortion both
            // peak. Synced, the burst starts at sin(0) = 0 under a window of
            // one, so the value is continuous across the boundary.
            if(cycle_started)
                resonance_phase_ = 0.0f;
            else
            {
                resonance_phase_ += prepared_.resonance_increment;
                if(resonance_phase_ >= 1.0f)
                    resonance_phase_ -= 1.0f;
            }
            const float window   = 1.0f - phase_;
            const float resonant = sine_table_->LookupUnitPhase(resonance_phase_)
                                   * window * window;
            signal = dsp::Lerp(signal, resonant, prepared_.resonance_mix);
        }

        const float amplitude = envelope_.Process();
        if(!envelope_.IsActive())
            active_ = false;

        // Free the slot once the voice is inaudible, even while still gated.
        // A sustain of zero parks the envelope in its sustain stage at silence
        // and it never reaches Idle, so a note whose release never arrives --
        // exactly what a MIDI channel switch mid-phrase leaves behind -- would
        // hold a slot forever without making a sound. Eight of those exhaust
        // the pool silently. The guard waits until the voice has actually
        // sounded so it cannot fire during the attack.
        if(amplitude > 1.0e-4f)
            has_sounded_ = true;
        else if(has_sounded_)
            active_ = false;

        const float output = signal * amplitude * prepared_.output_gain;
        return {output, output};
    }

    bool IsActive() const { return active_; }
    bool IsGated() const { return gated_; }

  private:
    const dsp::SineTable*        sine_table_ = nullptr;
    PreparedPhasineVoice prepared_;
    dsp::Envelope                envelope_;
    float                        phase_           = 0.0f;
    float                        resonance_phase_ = 0.0f;
    float                        distortion_        = 0.0f;
    float                        brightness_offset_ = 0.0f;
    float                        brightness_target_ = 0.0f;
    bool                         has_sounded_     = false;
    bool                         gated_           = false;
    bool                         active_          = false;
};

} // namespace variasynth
