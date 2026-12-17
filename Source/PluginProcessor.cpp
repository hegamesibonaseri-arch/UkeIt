#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

// ============================================================================
// UkuleleStringVoice
// ============================================================================
void UkeItAudioProcessor::UkuleleStringVoice::prepare (double /*sampleRate*/) noexcept
{
    reset();
}

void UkeItAudioProcessor::UkuleleStringVoice::reset() noexcept
{
    delayLine.fill (0.0f);
    writeIndex = 0;
    lpState = 0.0f;
    envelope = 0.0f;
    midiNote = -1;
    active = false;
    usingSample = false;
    samplePos = 0.0;
    sampleEnv = 0.0f;
    sampleLpState = 0.0f;
    dispersion.reset();
}

void UkeItAudioProcessor::UkuleleStringVoice::triggerPluck (int note, float velocity, bool isUpstroke, bool isChuck,
                                                            double sampleRate, const CustomSampleBuffer* customSample) noexcept
{
    midiNote = note;
    const double freqHz = 440.0 * std::pow (2.0, (static_cast<double> (note) - 69.0) / 12.0);

    const float pan = juce::jlimit (-0.35f, 0.35f, (static_cast<float> (note - 66) / 18.0f) * 0.28f);
    panL = std::cos ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f);
    panR = std::sin ((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f);

    if (customSample != nullptr && customSample->mono.size() > 64)
    {
        usingSample = true;
        samplePos = 0.0;
        const double pitchRatio = freqHz / static_cast<double> (juce::jmax (80.0f, customSample->rootFreqHz));
        sampleRateRatio = juce::jlimit (0.25, 4.0, pitchRatio * (customSample->sampleRate / juce::jmax (8000.0, sampleRate)));
        sampleGain = juce::jlimit (0.08f, 1.0f, velocity) * (isChuck ? 0.42f : 0.78f);
        sampleEnv = 1.0f;
        sampleLpState = 0.0f;
        sampleLpCoeff = juce::jlimit (0.12f, 0.95f, isChuck ? 0.25f : (0.25f + 0.65f * velocity));
        const double targetT60 = isChuck ? 0.065 : (1.5 + 0.6 * velocity);
        sampleEnvDecay = static_cast<float> (std::pow (0.001, 1.0 / juce::jmax (64.0, targetT60 * sampleRate)));
        envelope = sampleGain;
        active = true;
        return;
    }

    usingSample = false;
    fractionalPeriod = juce::jlimit (8.0, static_cast<double> (kMaxDelay - 3), sampleRate / juce::jmax (50.0, freqHz));
    periodSamples = static_cast<int> (std::floor (fractionalPeriod));

    const float amp = juce::jlimit (0.05f, 1.0f, velocity) * (isChuck ? 0.35f : 0.65f);
    for (int i = 0; i < periodSamples; ++i)
    {
        rng = rng * 1664525u + 1013904223u;
        const float white = (static_cast<float> (rng >> 8) * (1.0f / 8388608.0f)) - 1.0f;
        delayLine[static_cast<size_t> (i)] = white * amp;
    }

    const float pluckPos = isUpstroke ? 0.16f : 0.28f;
    const int combDelay = juce::jlimit (1, periodSamples - 1, static_cast<int> (std::round (periodSamples * pluckPos)));
    for (int i = periodSamples - 1; i >= combDelay; --i)
        delayLine[static_cast<size_t> (i)] -= 0.72f * delayLine[static_cast<size_t> (i - combDelay)];

    writeIndex = 0;
    lpState = 0.0f;
    dispersion.reset();
    dispersion.coeff = isUpstroke ? 0.13f : 0.09f;

    const double targetT60 = isChuck ? 0.065 : (1.35 + 0.55 * velocity);
    const double loopsPerSec = sampleRate / fractionalPeriod;
    decayGain = static_cast<float> (std::pow (0.001, 1.0 / juce::jmax (1.0, targetT60 * loopsPerSec)));
    decayGain = juce::jlimit (0.80f, 0.9985f, decayGain);

    lpCoeff = isChuck ? 0.72f : (isUpstroke ? 0.22f : 0.34f);

    envelope = amp;
    active = true;
}

inline float UkeItAudioProcessor::UkuleleStringVoice::processSample (float sympatheticIn, const CustomSampleBuffer* customSample) noexcept
{
    if (! active)
        return 0.0f;

    if (usingSample)
    {
        if (customSample == nullptr || customSample->mono.size() < 2)
        {
            active = false;
            return 0.0f;
        }
        const size_t idx0 = static_cast<size_t> (samplePos);
        const size_t n = customSample->mono.size();
        if (idx0 + 1 >= n || sampleEnv < 1.0e-4f)
        {
            active = false;
            return 0.0f;
        }
        const float frac = static_cast<float> (samplePos - static_cast<double> (idx0));
        const float s0 = customSample->mono[idx0];
        const float s1 = customSample->mono[idx0 + 1];
        float raw = s0 + frac * (s1 - s0);

        // Smooth 32-sample head fade-in and 64-sample tail fade-out to prevent clicks
        if (idx0 < 32)
            raw *= static_cast<float> (idx0) / 32.0f;
        const size_t remaining = (n - 1) - idx0;
        if (remaining < 64)
            raw *= static_cast<float> (remaining) / 64.0f;

        sampleLpState += sampleLpCoeff * (raw - sampleLpState);
        const float out = sampleLpState * sampleGain * sampleEnv;
        samplePos += sampleRateRatio;
        sampleEnv *= sampleEnvDecay;
        envelope = sampleGain * sampleEnv;
        return out;
    }

    // Fractional-delay linear interpolation for accurate pitch across frets and capos
    const double exactRead = static_cast<double> (writeIndex) - fractionalPeriod + static_cast<double> (kMaxDelay);
    const int idxA = static_cast<int> (std::floor (exactRead)) % kMaxDelay;
    const int idxB = (idxA + 1) % kMaxDelay;
    const float fFrac = static_cast<float> (exactRead - std::floor (exactRead));
    const float delayed = delayLine[static_cast<size_t> (idxA)] * (1.0f - fFrac)
                        + delayLine[static_cast<size_t> (idxB)] * fFrac;

    lpState += (1.0f - lpCoeff) * (delayed - lpState);
    const float dispersed = dispersion.process (lpState + sympatheticIn);
    const float nextVal = dispersed * decayGain;

    delayLine[static_cast<size_t> (writeIndex)] = nextVal;
    writeIndex = (writeIndex + 1) % kMaxDelay;

    envelope = 0.9992f * envelope + 0.0008f * std::abs (delayed);
    if (envelope < 1.0e-5f)
    {
        active = false;
        return 0.0f;
    }
    return delayed;
}

// ============================================================================
// MicroArticulationSynth
// ============================================================================
void UkeItAudioProcessor::MicroArticulationSynth::prepare (double sampleRate) noexcept
{
    sr = juce::jmax (8000.0, sampleRate);
    squeakDecay = std::exp (-1.0f / static_cast<float> (0.012 * sr));
    thumpDecay  = std::exp (-1.0f / static_cast<float> (0.005 * sr));
    reset();
}

void UkeItAudioProcessor::MicroArticulationSynth::reset() noexcept
{
    squeakEnv = thumpEnv = thumpPhase = bpZ1 = bpZ2 = 0.0f;
}

void UkeItAudioProcessor::MicroArticulationSynth::triggerFretSqueak (float intensity) noexcept
{
    squeakEnv = juce::jlimit (0.0f, 1.0f, intensity) * 0.06f;
}

void UkeItAudioProcessor::MicroArticulationSynth::triggerBubbleThump (float velocity) noexcept
{
    thumpEnv = juce::jlimit (0.0f, 1.0f, velocity) * 0.14f;
    thumpPhase = 0.0f;
}

inline float UkeItAudioProcessor::MicroArticulationSynth::processSample() noexcept
{
    float out = 0.0f;

    if (squeakEnv > 1.0e-5f)
    {
        rng = rng * 1664525u + 1013904223u;
        const float white = (static_cast<float> (rng >> 8) * (1.0f / 8388608.0f)) - 1.0f;
        const float f = juce::jmin (0.7f, static_cast<float> (2.0 * std::sin (juce::MathConstants<double>::pi * 2800.0 / sr)));
        const float hp = white - bpZ2 - 0.22f * bpZ1;
        bpZ1 += f * hp;
        bpZ2 += f * bpZ1;
        out += bpZ1 * squeakEnv;
        squeakEnv *= squeakDecay;
    }

    if (thumpEnv > 1.0e-5f)
    {
        thumpPhase += static_cast<float> (juce::MathConstants<double>::twoPi * 180.0 / sr);
        if (thumpPhase >= juce::MathConstants<float>::twoPi)
            thumpPhase -= juce::MathConstants<float>::twoPi;
        out += std::sin (thumpPhase) * thumpEnv;
        thumpEnv *= thumpDecay;
    }

    return out;
}

// ============================================================================
// UkeItAudioProcessor
// ============================================================================
UkeItAudioProcessor::UkeItAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "UkeItParameters", createParameterLayout())
{
    formatManager.registerBasicFormats();

    for (auto& slot : ccToTargetSlot)
        slot.store (-1, std::memory_order_relaxed);
    ccToTargetSlot[1].store (1, std::memory_order_relaxed);  // CC1 Mod Wheel -> Strum Speed
    ccToTargetSlot[11].store (2, std::memory_order_relaxed); // CC11 Expression -> Master Gain
}

UkeItAudioProcessor::~UkeItAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout UkeItAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "ukeit_bypass", 1 }, "Bypass", false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "ukeit_strum_enabled", 1 }, "Strum Enabled", true));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "ukeit_style", 1 }, "Rhythm Style",
        juce::StringArray { "String-Band", "Tahitian Bubble", "Slow 'Imene", "Island Reggae" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "ukeit_body_type", 1 }, "Body Wood",
        juce::StringArray { "Koa Concert", "Kuki Tamanu 8-Str", "Resonator Banjo" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "ukeit_high_a", 1 }, "High-A 5th Fret", false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "ukeit_ending_brake", 1 }, "Ending Brake", false));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "ukeit_play_mode", 1 }, "Play Mode",
        juce::StringArray { "Strum", "Solo" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "ukeit_capo", 1 }, "Capo", 0, 12, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_body_res", 1 }, "Body Res",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 45.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_strum_speed", 1 }, "Strum Speed",
        juce::NormalisableRange<float> (8.0f, 60.0f, 0.5f), 22.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_mono_snap", 1 }, "Monofilament",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_bubble_gate", 1 }, "Bubble Gate",
        juce::NormalisableRange<float> (15.0f, 100.0f, 0.5f), 55.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_island_verb", 1 }, "Island Verb",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 24.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ukeit_master_out", 1 }, "Master Out",
        juce::NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    return { params.begin(), params.end() };
}

const juce::String UkeItAudioProcessor::getProgramName (int index)
{
    static constexpr std::array<const char*, 6> kPresetNames = {
        "Traditional Cook Islands Strummer",
        "Tahitian Bubble Fast",
        "Slow 'Imene Ballad",
        "Kuki Tamanu 8-Str Shimmer",
        "Island Reggae Skank",
        "Solo Acoustic Pluck"
    };
    return kPresetNames[static_cast<size_t> (juce::jlimit (0, 5, index))];
}

void UkeItAudioProcessor::setCurrentProgram (int index)
{
    const int idx = juce::jlimit (0, 5, index);
    currentProgramIndex.store (idx, std::memory_order_relaxed);
    strummer.resetCustomPattern();

    struct PresetDef
    {
        int style, body, playMode, capo;
        bool highA, brake;
        float bodyRes, speed, snap, gate, verb, master;
    };

    static constexpr std::array<PresetDef, 6> kPresets = {{
        { 0, 1, 0, 0, false, false, 45.0f, 22.0f, 35.0f, 55.0f, 24.0f, 0.0f },
        { 1, 1, 0, 0, true,  false, 38.0f, 16.0f, 52.0f, 40.0f, 18.0f, 0.0f },
        { 2, 0, 0, 0, false, false, 62.0f, 36.0f, 20.0f, 78.0f, 42.0f, 0.0f },
        { 0, 1, 0, 2, true,  false, 58.0f, 24.0f, 44.0f, 62.0f, 34.0f, 0.0f },
        { 3, 2, 0, 0, false, false, 42.0f, 18.0f, 58.0f, 35.0f, 28.0f, 0.0f },
        { 0, 0, 1, 0, false, false, 52.0f, 20.0f, 25.0f, 65.0f, 30.0f, 0.0f }
    }};

    const auto& pr = kPresets[static_cast<size_t> (idx)];
    auto setParam = [this] (const char* id, float val)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };

    setParam ("ukeit_style",        static_cast<float> (pr.style));
    setParam ("ukeit_body_type",    static_cast<float> (pr.body));
    setParam ("ukeit_play_mode",    static_cast<float> (pr.playMode));
    setParam ("ukeit_capo",         static_cast<float> (pr.capo));
    setParam ("ukeit_high_a",       pr.highA ? 1.0f : 0.0f);
    setParam ("ukeit_ending_brake", pr.brake ? 1.0f : 0.0f);
    setParam ("ukeit_body_res",     pr.bodyRes);
    setParam ("ukeit_strum_speed",  pr.speed);
    setParam ("ukeit_mono_snap",    pr.snap);
    setParam ("ukeit_bubble_gate",  pr.gate);
    setParam ("ukeit_island_verb",  pr.verb);
    setParam ("ukeit_master_out",   pr.master);
}

float UkeItAudioProcessor::detectFundamentalHz (const float* data, int numSamples, double sampleRate) noexcept
{
    if (data == nullptr || numSamples < 256)
        return 440.0f;

    const int minLag = juce::jmax (16, static_cast<int> (sampleRate / 1100.0));
    const int maxLag = juce::jmin (numSamples / 2, static_cast<int> (sampleRate / 180.0));
    const int window = juce::jmin (2048, numSamples - maxLag);
    if (window < 64 || maxLag <= minLag)
        return 440.0f;

    int bestLag = minLag;
    float bestCorr = -1.0f;
    for (int lag = minLag; lag < maxLag; ++lag)
    {
        float sum = 0.0f;
        for (int i = 0; i < window; ++i)
            sum += data[i] * data[i + lag];
        if (sum > bestCorr)
        {
            bestCorr = sum;
            bestLag = lag;
        }
    }
    return static_cast<float> (sampleRate / static_cast<double> (juce::jmax (1, bestLag)));
}

bool UkeItAudioProcessor::loadCustomSampleFromFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 64)
        return false;

    const int maxSamples = static_cast<int> (juce::jmin<int64_t> (reader->lengthInSamples, static_cast<int64_t> (reader->sampleRate * 4.0)));
    juce::AudioBuffer<float> temp (static_cast<int> (reader->numChannels), maxSamples);
    reader->read (&temp, 0, maxSamples, 0, true, true);

    const int curSlot = activeSampleSlot.load (std::memory_order_acquire);
    const int nextSlot = (curSlot == 0) ? 1 : 0;

    auto& dst = sampleSlots[static_cast<size_t> (nextSlot)];
    dst.mono.resize (static_cast<size_t> (maxSamples));
    float peak = 1.0e-5f;
    for (int i = 0; i < maxSamples; ++i)
    {
        float s = temp.getSample (0, i);
        if (temp.getNumChannels() > 1)
            s = 0.5f * (s + temp.getSample (1, i));
        dst.mono[static_cast<size_t> (i)] = s;
        peak = juce::jmax (peak, std::abs (s));
    }
    const float norm = 0.85f / peak;
    for (auto& s : dst.mono)
        s *= norm;

    dst.sampleRate = reader->sampleRate;
    dst.rootFreqHz = detectFundamentalHz (dst.mono.data(), maxSamples, reader->sampleRate);

    {
        const juce::SpinLock::ScopedLockType sl (sampleMetaLock);
        dst.label = file.getFileNameWithoutExtension() + " (" + juce::String (dst.rootFreqHz, 1) + " Hz)";
    }

    activeSampleSlot.store (nextSlot, std::memory_order_release);
    return true;
}

void UkeItAudioProcessor::clearCustomSample() noexcept
{
    activeSampleSlot.store (-1, std::memory_order_release);
}

juce::String UkeItAudioProcessor::getCustomSampleLabel() const
{
    const int slot = activeSampleSlot.load (std::memory_order_acquire);
    if (slot < 0 || slot > 1)
        return "Synth: Karplus-Strong";
    const juce::SpinLock::ScopedLockType sl (const_cast<juce::SpinLock&> (sampleMetaLock));
    return "WAV: " + sampleSlots[static_cast<size_t> (slot)].label;
}

juce::AudioProcessorParameter* UkeItAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter ("ukeit_bypass");
}

bool UkeItAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (! layouts.getMainInputChannelSet().isDisabled())
        return false;

    const auto& outSet = layouts.getMainOutputChannelSet();
    return outSet == juce::AudioChannelSet::mono()
        || outSet == juce::AudioChannelSet::stereo();
}

void UkeItAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = juce::jmax (8000.0, sampleRate);
    maxPreparedBlockSize = juce::jmax (64, samplesPerBlock);

    strummer.prepare (currentSampleRate, maxPreparedBlockSize);
    for (auto& v : voices)
        v.prepare (currentSampleRate);
    microArticulations.prepare (currentSampleRate);

    hostBypassMix.reset (currentSampleRate, 0.010);
    hostBypassMix.setCurrentAndTargetValue (1.0f);

    smoothedMasterGain.reset (currentSampleRate, 0.015);
    smoothedMasterGain.setCurrentAndTargetValue (1.0f);

    smoothedBodyRes.reset (currentSampleRate, 0.025);
    smoothedBodyRes.setCurrentAndTargetValue (0.45f);

    smoothedIslandVerb.reset (currentSampleRate, 0.025);
    smoothedIslandVerb.setCurrentAndTargetValue (0.24f);

    smoothedMonoSnap.reset (currentSampleRate, 0.020);
    smoothedMonoSnap.setCurrentAndTargetValue (0.35f);

    dcCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 10.0f / static_cast<float> (currentSampleRate));
    dcX1L = dcY1L = dcX1R = dcY1R = 0.0f;

    bridgeHpfCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 150.0f / static_cast<float> (currentSampleRate));
    bridgeHpfPrevIn = bridgeHpfPrevOut = 0.0f;

    stereoWorkBuffer.setSize (2, maxPreparedBlockSize, false, true, true);
    convScratchBuffer.setSize (2, maxPreparedBlockSize, false, true, true);
    reverbScratchBuffer.setSize (2, maxPreparedBlockSize, false, true, true);

    juce::dsp::ProcessSpec spec { currentSampleRate, static_cast<juce::uint32> (maxPreparedBlockSize), 2 };
    if (! bodyIrsLoaded)
    {
        bodyConvolutions[0].loadImpulseResponse (BinaryData::KoaConcert_wav, BinaryData::KoaConcert_wavSize,
            juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::yes, 0, juce::dsp::Convolution::Normalise::yes);
        bodyConvolutions[1].loadImpulseResponse (BinaryData::KukiTamanu8_wav, BinaryData::KukiTamanu8_wavSize,
            juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::yes, 0, juce::dsp::Convolution::Normalise::yes);
        bodyConvolutions[2].loadImpulseResponse (BinaryData::ResonatorBanjo_wav, BinaryData::ResonatorBanjo_wavSize,
            juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::yes, 0, juce::dsp::Convolution::Normalise::yes);
        bodyIrsLoaded = true;
    }
    for (auto& conv : bodyConvolutions)
        conv.prepare (spec);

    islandReverb.prepare (spec);
    juce::dsp::Reverb::Parameters rp;
    rp.roomSize = 0.62f;
    rp.damping = 0.48f;
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 0.88f;
    islandReverb.setParameters (rp);

    setLatencySamples (0);
}

void UkeItAudioProcessor::releaseResources()
{
    strummer.reset();
    for (auto& v : voices)
        v.reset();
    microArticulations.reset();
}

void UkeItAudioProcessor::triggerUiChordAudition (int padIndex, bool isUpstroke) noexcept
{
    const int clamped = juce::jlimit (0, 7, padIndex);
    activeChordPadIndex.store (clamped, std::memory_order_relaxed);
    pendingAuditionUp.store (isUpstroke, std::memory_order_relaxed);
    pendingAuditionPad.store (clamped, std::memory_order_release);
}

void UkeItAudioProcessor::cycleGrooveStep (int stepIndex) noexcept
{
    const auto cur = static_cast<uint8_t> (strummer.getStep (stepIndex));
    const auto next = static_cast<ukeit::StrokeType> ((cur + 1) % 6);
    strummer.setCustomStep (stepIndex, next);
}

char UkeItAudioProcessor::getGrooveStepChar (int stepIndex) const noexcept
{
    switch (strummer.getStep (stepIndex))
    {
        case ukeit::StrokeType::Down:   return 'D';
        case ukeit::StrokeType::Up:     return 'U';
        case ukeit::StrokeType::Roll:   return 'R';
        case ukeit::StrokeType::Chuck:  return 'X';
        case ukeit::StrokeType::Bubble: return 'B';
        default:                        return '.';
    }
}

void UkeItAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    hostBypassMix.setTargetValue (0.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = hostBypassMix.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.setSample (ch, i, buffer.getSample (ch, i) * g);
    }
}

void UkeItAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalSamples = buffer.getNumSamples();
    const int numChannels  = buffer.getNumChannels();
    if (totalSamples <= 0 || numChannels <= 0)
        return;

    if (totalSamples <= maxPreparedBlockSize)
    {
        processSubBlock (buffer, midiMessages);
        return;
    }

    int offset = 0;
    while (offset < totalSamples)
    {
        const int chunk = juce::jmin (maxPreparedBlockSize, totalSamples - offset);
        juce::AudioBuffer<float> subBuf (buffer.getArrayOfWritePointers(), numChannels, offset, chunk);
        juce::MidiBuffer subMidi;
        for (const auto meta : midiMessages)
        {
            if (meta.samplePosition >= offset && meta.samplePosition < offset + chunk)
                subMidi.addEvent (meta.getMessage(), meta.samplePosition - offset);
        }
        processSubBlock (subBuf, subMidi);
        offset += chunk;
    }
}

void UkeItAudioProcessor::processSubBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    const bool strumOn  = apvts.getRawParameterValue ("ukeit_strum_enabled")->load() >= 0.5f;
    const int styleIdx  = static_cast<int> (apvts.getRawParameterValue ("ukeit_style")->load());
    const int bodyIdx   = static_cast<int> (apvts.getRawParameterValue ("ukeit_body_type")->load());
    const bool highA    = apvts.getRawParameterValue ("ukeit_high_a")->load() >= 0.5f;
    const bool brake    = apvts.getRawParameterValue ("ukeit_ending_brake")->load() >= 0.5f;
    const int capo      = static_cast<int> (apvts.getRawParameterValue ("ukeit_capo")->load());
    const bool soloMode = (static_cast<int> (apvts.getRawParameterValue ("ukeit_play_mode")->load()) == 1);

    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        if (msg.isController())
        {
            const int cc = juce::jlimit (0, 127, msg.getControllerNumber());
            const float val01 = static_cast<float> (msg.getControllerValue()) / 127.0f;
            const int learnTarget = midiLearnTargetSlot.load (std::memory_order_relaxed);
            if (learnTarget > 0 && cc != 64)
            {
                ccToTargetSlot[static_cast<size_t> (cc)].store (learnTarget, std::memory_order_relaxed);
                lastLearnedCc.store (cc, std::memory_order_relaxed);
                midiLearnTargetSlot.store (-1, std::memory_order_relaxed);
            }
            const int slot = ccToTargetSlot[static_cast<size_t> (cc)].load (std::memory_order_relaxed);
            if (slot == 1)
                ccModStrumOffsetMs = (val01 - 0.5f) * 24.0f;
            else if (slot == 2)
                ccExpressionGain = 0.2f + 0.8f * val01;
            else if (slot == 3)
                ccBodyResOffset = (val01 - 0.5f) * 40.0f;
            else if (slot == 4)
                ccVerbOffset = (val01 - 0.5f) * 40.0f;
        }
    }

    strummer.setEnabled (strumOn && ! soloMode);
    strummer.setStyle (static_cast<ukeit::RhythmStyle> (juce::jlimit (0, 3, styleIdx)));
    strummer.setStrumSpeedMs (apvts.getRawParameterValue ("ukeit_strum_speed")->load() + ccModStrumOffsetMs);
    strummer.setBubbleGate (apvts.getRawParameterValue ("ukeit_bubble_gate")->load() * 0.01f);
    strummer.setTamanu8String (bodyIdx == 1);
    strummer.setHighAExtension (highA);
    strummer.setEndingBrake (brake);
    strummer.setCapo (capo);

    const int pad = pendingAuditionPad.exchange (-1, std::memory_order_acq_rel);
    if (pad >= 0 && pad < 8)
    {
        static constexpr std::array<int, 8>  kRoots  = { 0, 7, 9, 5, 2, 4, 2, 7 };
        static constexpr std::array<bool, 8> kMinors = { false, false, true, false, false, true, true, false };
        static constexpr std::array<bool, 8> kSevs   = { false, false, false, false, false, false, false, true };
        strummer.triggerManualChord (kRoots[static_cast<size_t> (pad)],
                                     kMinors[static_cast<size_t> (pad)],
                                     kSevs[static_cast<size_t> (pad)],
                                     pendingAuditionUp.load (std::memory_order_relaxed));
    }

    double hostBpm = 124.0;
    bool hostPlaying = false;
    double hostPpq = -1.0;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpmOpt = pos->getBpm())
                hostBpm = *bpmOpt;
            hostPlaying = pos->getIsPlaying();
            if (auto ppqOpt = pos->getPpqPosition())
                hostPpq = *ppqOpt;
        }
    }

    telemetry.currentBpm.store (hostBpm, std::memory_order_relaxed);
    telemetry.hostSyncActive.store (hostPlaying && hostPpq >= 0.0, std::memory_order_relaxed);

    if (! soloMode)
    {
        strummer.processMidiBlock (midiMessages, numSamples, hostBpm, hostPlaying, hostPpq);
    }
    else if (capo != 0)
    {
        juce::MidiBuffer transposed;
        for (const auto meta : midiMessages)
        {
            auto msg = meta.getMessage();
            if (msg.isNoteOnOrOff())
                msg.setNoteNumber (juce::jlimit (24, 108, msg.getNoteNumber() + capo));
            transposed.addEvent (msg, meta.samplePosition);
        }
        midiMessages.swapWith (transposed);
    }

    if (const int shift = strummer.consumePendingFretShift(); shift >= 2)
        microArticulations.triggerFretSqueak (juce::jmin (1.0f, static_cast<float> (shift) * 0.25f));

    const float targetRes  = juce::jlimit (0.0f, 100.0f, apvts.getRawParameterValue ("ukeit_body_res")->load() + ccBodyResOffset) * 0.01f;
    const float targetVerb = juce::jlimit (0.0f, 100.0f, apvts.getRawParameterValue ("ukeit_island_verb")->load() + ccVerbOffset) * 0.01f;

    hostBypassMix.setTargetValue (1.0f);
    smoothedMasterGain.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("ukeit_master_out")->load()) * ccExpressionGain);
    smoothedBodyRes.setTargetValue (targetRes);
    smoothedIslandVerb.setTargetValue (targetVerb);
    smoothedMonoSnap.setTargetValue (apvts.getRawParameterValue ("ukeit_mono_snap")->load() * 0.01f);

    stereoWorkBuffer.clear (0, numSamples);
    auto* workL = stereoWorkBuffer.getWritePointer (0);
    auto* workR = stereoWorkBuffer.getWritePointer (1);

    const int sSlot = activeSampleSlot.load (std::memory_order_acquire);
    const CustomSampleBuffer* activeSample = (sSlot == 0 || sSlot == 1) ? &sampleSlots[static_cast<size_t> (sSlot)] : nullptr;

    const float bridgeScale = (bodyIdx == 1) ? 0.0030f : 0.0018f;
    uint8_t activeMask = 0;

    auto midiIt = midiMessages.cbegin();
    const auto midiEnd = midiMessages.cend();

    for (int i = 0; i < numSamples; ++i)
    {
        while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
        {
            const auto msg = (*midiIt).getMessage();
            ++midiIt;

            if (msg.isNoteOn())
            {
                const int ch = msg.getChannel();
                const bool isUp = (ch == 2);
                const bool isChuck = (ch == 3);

                // In Solo Mode, damp previous solo voices for smooth monophonic legato feel
                if (soloMode)
                {
                    for (auto& prev : voices)
                        if (prev.active)
                            prev.dampen();
                }

                size_t chosen = 0;
                float lowestEnv = 1.0e9f;
                for (size_t v = 0; v < kNumVoices; ++v)
                {
                    if (! voices[v].active)
                    {
                        chosen = v;
                        break;
                    }
                    if (voices[v].envelope < lowestEnv)
                    {
                        lowestEnv = voices[v].envelope;
                        chosen = v;
                    }
                }
                voices[chosen].triggerPluck (msg.getNoteNumber(), msg.getFloatVelocity(), isUp, isChuck, currentSampleRate, activeSample);
                activeMask |= static_cast<uint8_t> (1u << (msg.getNoteNumber() % 4));
            }
            else if (msg.isNoteOff())
            {
                if (msg.getChannel() == 4)
                    microArticulations.triggerBubbleThump (0.75f);

                for (auto& v : voices)
                {
                    if (v.active && v.midiNote == msg.getNoteNumber())
                        v.dampen();
                }
            }
        }

        const float symp = juce::jlimit (-0.02f, 0.02f, bridgeHpfPrevOut * bridgeScale);
        float sumL = 0.0f;
        float sumR = 0.0f;

        for (auto& v : voices)
        {
            if (v.active)
            {
                const float s = v.processSample (symp, activeSample);
                sumL += s * v.panL;
                sumR += s * v.panR;
            }
        }

        const float monoSum = 0.5f * (sumL + sumR);
        bridgeHpfPrevOut = bridgeHpfCoeff * (bridgeHpfPrevOut + monoSum - bridgeHpfPrevIn);
        bridgeHpfPrevIn = monoSum;

        const float micro = microArticulations.processSample();
        workL[i] = (sumL + micro) * 0.65f;
        workR[i] = (sumR + micro) * 0.65f;
    }

    convScratchBuffer.copyFrom (0, 0, stereoWorkBuffer, 0, 0, numSamples);
    convScratchBuffer.copyFrom (1, 0, stereoWorkBuffer, 1, 0, numSamples);
    {
        juce::dsp::AudioBlock<float> convBlock (convScratchBuffer.getArrayOfWritePointers(), 2, static_cast<size_t> (numSamples));
        bodyConvolutions[static_cast<size_t> (juce::jlimit (0, 2, bodyIdx))].process (juce::dsp::ProcessContextReplacing<float> (convBlock));
    }

    auto* convL = convScratchBuffer.getReadPointer (0);
    auto* convR = convScratchBuffer.getReadPointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float bodyMix = smoothedBodyRes.getNextValue() * 0.35f;
        const float drive   = 1.0f + smoothedMonoSnap.getNextValue() * 1.4f;

        const float l = workL[i] * (1.0f - bodyMix * 0.4f) + convL[i] * bodyMix;
        const float r = workR[i] * (1.0f - bodyMix * 0.4f) + convR[i] * bodyMix;

        workL[i] = std::tanh (l * drive) / std::tanh (drive);
        workR[i] = std::tanh (r * drive) / std::tanh (drive);
    }

    reverbScratchBuffer.copyFrom (0, 0, stereoWorkBuffer, 0, 0, numSamples);
    reverbScratchBuffer.copyFrom (1, 0, stereoWorkBuffer, 1, 0, numSamples);
    {
        juce::dsp::AudioBlock<float> revBlock (reverbScratchBuffer.getArrayOfWritePointers(), 2, static_cast<size_t> (numSamples));
        islandReverb.process (juce::dsp::ProcessContextReplacing<float> (revBlock));
    }

    auto* revL = reverbScratchBuffer.getReadPointer (0);
    auto* revR = reverbScratchBuffer.getReadPointer (1);

    float peakL = 0.0f;
    float peakR = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float wet  = smoothedIslandVerb.getNextValue() * 0.55f;
        const float gain = smoothedMasterGain.getNextValue() * hostBypassMix.getNextValue();

        const float inL = (workL[i] * (1.0f - wet * 0.35f) + revL[i] * wet) * gain;
        const float inR = (workR[i] * (1.0f - wet * 0.35f) + revR[i] * wet) * gain;

        const float outL = inL - dcX1L + dcCoeff * dcY1L;
        dcX1L = inL;
        dcY1L = outL;

        const float outR = inR - dcX1R + dcCoeff * dcY1R;
        dcX1R = inR;
        dcY1R = outR;

        peakL = juce::jmax (peakL, std::abs (outL));
        peakR = juce::jmax (peakR, std::abs (outR));

        if (numChannels == 1)
        {
            buffer.setSample (0, i, 0.5f * (outL + outR));
        }
        else
        {
            buffer.setSample (0, i, outL);
            buffer.setSample (1, i, outR);
        }
    }

    telemetry.packedFrets.store (strummer.getPackedFrets(), std::memory_order_relaxed);
    telemetry.currentStep.store (strummer.getCurrentStepIndex(), std::memory_order_relaxed);
    telemetry.activeRoot.store (strummer.getActiveRootPitchClass(), std::memory_order_relaxed);
    telemetry.activeMinor.store (strummer.getActiveIsMinor(), std::memory_order_relaxed);
    telemetry.lastStroke.store (static_cast<uint8_t> (strummer.getLastStrokeType()), std::memory_order_relaxed);
    telemetry.stringActivityMask.store (activeMask, std::memory_order_relaxed);
    telemetry.peakOutL.store (peakL, std::memory_order_relaxed);
    telemetry.peakOutR.store (peakR, std::memory_order_relaxed);
}

void UkeItAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.setProperty ("activeChordPadIndex", activeChordPadIndex.load (std::memory_order_relaxed), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void UkeItAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto restored = juce::ValueTree::fromXml (*xml);
            const int version = static_cast<int> (restored.getProperty ("stateVersion", 1));
            if (version < 2)
                restored.setProperty ("stateVersion", 2, nullptr);

            const int savedPad = static_cast<int> (restored.getProperty ("activeChordPadIndex", 0));
            activeChordPadIndex.store (juce::jlimit (0, 7, savedPad), std::memory_order_relaxed);
            apvts.replaceState (restored);
            for (auto* param : getParameters())
                param->sendValueChangedMessageToListeners (param->getValue());
        }
    }
}

juce::AudioProcessorEditor* UkeItAudioProcessor::createEditor()
{
    return new UkeItAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UkeItAudioProcessor();
}
