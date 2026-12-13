#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "StrumEngine/UkeItCookIslandsStrummer.h"
#include <array>
#include <atomic>
#include <cstdint>

struct UkeItUiTelemetry
{
    std::atomic<uint32_t> packedFrets { 0x03000000u };
    std::atomic<uint8_t>  stringActivityMask { 0 };
    std::atomic<float>    peakOutL { 0.0f };
    std::atomic<float>    peakOutR { 0.0f };
    std::atomic<int>      currentStep { 0 };
    std::atomic<int>      activeRoot { 0 };
    std::atomic<bool>     activeMinor { false };
};

class UkeItAudioProcessor : public juce::AudioProcessor
{
public:
    UkeItAudioProcessor();
    ~UkeItAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "UkeIt"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    const UkeItUiTelemetry& getTelemetry() const noexcept { return telemetry; }

    void triggerUiChordAudition (int padIndex, bool isUpstroke) noexcept;
    void setActiveChordPadIndex (int idx) noexcept { activeChordPadIndex.store (juce::jlimit (0, 7, idx), std::memory_order_relaxed); }
    int  getActiveChordPadIndex() const noexcept   { return activeChordPadIndex.load (std::memory_order_relaxed); }

    void cycleGrooveStep (int stepIndex) noexcept;
    char getGrooveStepChar (int stepIndex) const noexcept;
    juce::MidiMessageSequence renderCurrentGrooveToMidiSequence (int tpqn = 960) const { return strummer.renderCurrentGrooveToMidiSequence (tpqn); }

    void setMidiLearnArmed (bool armed) noexcept { midiLearnTargetSlot.store (armed ? 1 : -1, std::memory_order_relaxed); }
    bool isMidiLearnArmed() const noexcept       { return midiLearnTargetSlot.load (std::memory_order_relaxed) >= 0; }
    int  getLastLearnedCc() const noexcept       { return lastLearnedCc.load (std::memory_order_relaxed); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void processSubBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages);

    struct StringDispersionAllpass
    {
        float z1 = 0.0f;
        float coeff = 0.11f;

        void reset() noexcept { z1 = 0.0f; }

        inline float process (float x) noexcept
        {
            const float y = -coeff * x + z1;
            z1 = x + coeff * y;
            return y;
        }
    };

    struct UkuleleStringVoice
    {
        static constexpr int kMaxDelay = 4096;
        std::array<float, kMaxDelay> delayLine {};
        int writeIndex = 0;
        int periodSamples = 100;
        float lpState = 0.0f;
        float lpCoeff = 0.35f;
        float decayGain = 0.994f;
        float envelope = 0.0f;
        float panL = 0.707f;
        float panR = 0.707f;
        int midiNote = -1;
        bool active = false;
        uint32_t rng = 0x13579BDFu;
        StringDispersionAllpass dispersion;

        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void triggerPluck (int note, float velocity, bool isUpstroke, bool isChuck, double sampleRate) noexcept;
        void dampen() noexcept { decayGain *= 0.84f; }
        inline float processSample (float sympatheticIn) noexcept;
    };

    struct MicroArticulationSynth
    {
        double sr = 44100.0;
        float squeakEnv = 0.0f;
        float squeakDecay = 0.999f;
        float thumpEnv = 0.0f;
        float thumpDecay = 0.998f;
        float thumpPhase = 0.0f;
        float bpZ1 = 0.0f;
        float bpZ2 = 0.0f;
        uint32_t rng = 0x12345678u;

        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void triggerFretSqueak (float intensity = 1.0f) noexcept;
        void triggerBubbleThump (float velocity = 0.8f) noexcept;
        inline float processSample() noexcept;
    };

    juce::AudioProcessorValueTreeState apvts;
    ukeit::UkeItCookIslandsStrummer strummer;
    UkeItUiTelemetry telemetry;

    static constexpr size_t kNumVoices = 24;
    std::array<UkuleleStringVoice, kNumVoices> voices;
    MicroArticulationSynth microArticulations;

    double currentSampleRate = 44100.0;
    int maxPreparedBlockSize = 512;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> hostBypassMix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMasterGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedBodyRes;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedIslandVerb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMonoSnap;

    std::array<juce::dsp::Convolution, 3> bodyConvolutions;
    bool bodyIrsLoaded = false;
    juce::AudioBuffer<float> stereoWorkBuffer;
    juce::AudioBuffer<float> convScratchBuffer;
    juce::AudioBuffer<float> reverbScratchBuffer;
    juce::dsp::Reverb islandReverb;

    // 10 Hz DC blocker states (L/R)
    float dcX1L = 0.0f, dcY1L = 0.0f;
    float dcX1R = 0.0f, dcY1R = 0.0f;
    float dcCoeff = 0.9985f;

    // 150 Hz sympathetic bridge coupling HPF
    float bridgeHpfCoeff = 0.98f;
    float bridgeHpfPrevIn = 0.0f;
    float bridgeHpfPrevOut = 0.0f;

    std::atomic<int> activeChordPadIndex { 0 };
    std::atomic<int> pendingAuditionPad { -1 };
    std::atomic<bool> pendingAuditionUp { false };

    // Step 4: Lock-free 128-slot MIDI CC Learn & Expression
    std::array<std::atomic<int>, 128> ccToTargetSlot {};
    std::atomic<int> midiLearnTargetSlot { -1 };
    std::atomic<int> lastLearnedCc { -1 };
    float ccExpressionGain = 1.0f;
    float ccModStrumOffsetMs = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UkeItAudioProcessor)
};
