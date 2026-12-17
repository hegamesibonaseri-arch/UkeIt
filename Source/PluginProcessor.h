#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "StrumEngine/UkeItCookIslandsStrummer.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

struct UkeItUiTelemetry
{
    std::atomic<uint32_t> packedFrets { 0x03000000u };
    std::atomic<uint8_t>  stringActivityMask { 0 };
    std::atomic<float>    peakOutL { 0.0f };
    std::atomic<float>    peakOutR { 0.0f };
    std::atomic<int>      currentStep { 0 };
    std::atomic<int>      activeRoot { 0 };
    std::atomic<bool>     activeMinor { false };
    std::atomic<uint8_t>  lastStroke { 1 };
    std::atomic<double>   currentBpm { 124.0 };
    std::atomic<bool>     hostSyncActive { false };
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
    int getNumFactoryPresets() const noexcept { return 6; }
    int getCurrentProgram() override { return currentProgramIndex.load (std::memory_order_relaxed); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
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
    void resetGroovePattern() noexcept { strummer.resetCustomPattern(); }
    char getGrooveStepChar (int stepIndex) const noexcept;
    juce::MidiMessageSequence renderCurrentGrooveToMidiSequence (int tpqn = 960) const
    {
        return strummer.renderCurrentGrooveToMidiSequence (tpqn, telemetry.currentBpm.load (std::memory_order_relaxed));
    }

    // MIDI Learn target slots: 1 = Strum Speed, 2 = Master Gain, 3 = Body Res, 4 = Island Verb
    void setMidiLearnTarget (int targetSlot) noexcept { midiLearnTargetSlot.store (targetSlot, std::memory_order_relaxed); }
    int  getMidiLearnTarget() const noexcept          { return midiLearnTargetSlot.load (std::memory_order_relaxed); }
    int  getLastLearnedCc() const noexcept            { return lastLearnedCc.load (std::memory_order_relaxed); }
    int  getCcAssignedTarget (int cc) const noexcept
    {
        return ccToTargetSlot[static_cast<size_t> (juce::jlimit (0, 127, cc))].load (std::memory_order_relaxed);
    }

    bool loadCustomSampleFromFile (const juce::File& file);
    void clearCustomSample() noexcept;
    bool hasCustomSample() const noexcept { return activeSampleSlot.load (std::memory_order_acquire) >= 0; }
    juce::String getCustomSampleLabel() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void processSubBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages);
    static float detectFundamentalHz (const float* data, int numSamples, double sampleRate) noexcept;

    struct CustomSampleBuffer
    {
        std::vector<float> mono;
        double sampleRate = 44100.0;
        float rootFreqHz = 440.0f;
        juce::String label;
    };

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
        double fractionalPeriod = 100.0;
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

        // Hybrid WAV sample playback + velocity brightness & fade envelope
        bool usingSample = false;
        double samplePos = 0.0;
        double sampleRateRatio = 1.0;
        float sampleGain = 0.0f;
        float sampleEnv = 0.0f;
        float sampleEnvDecay = 0.9995f;
        float sampleLpState = 0.0f;
        float sampleLpCoeff = 0.5f;

        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void triggerPluck (int note, float velocity, bool isUpstroke, bool isChuck,
                           double sampleRate, const CustomSampleBuffer* customSample) noexcept;
        void dampen() noexcept
        {
            decayGain *= 0.84f;
            sampleEnvDecay = juce::jmin (sampleEnvDecay, 0.994f);
        }
        inline float processSample (float sympatheticIn, const CustomSampleBuffer* customSample) noexcept;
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
    juce::AudioFormatManager formatManager;

    static constexpr size_t kNumVoices = 24;
    std::array<UkuleleStringVoice, kNumVoices> voices;
    MicroArticulationSynth microArticulations;

    std::array<CustomSampleBuffer, 2> sampleSlots;
    std::atomic<int> activeSampleSlot { -1 };
    juce::SpinLock sampleMetaLock;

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

    float dcX1L = 0.0f, dcY1L = 0.0f;
    float dcX1R = 0.0f, dcY1R = 0.0f;
    float dcCoeff = 0.9985f;

    float bridgeHpfCoeff = 0.98f;
    float bridgeHpfPrevIn = 0.0f;
    float bridgeHpfPrevOut = 0.0f;

    std::atomic<int> currentProgramIndex { 0 };
    std::atomic<int> activeChordPadIndex { 0 };
    std::atomic<int> pendingAuditionPad { -1 };
    std::atomic<bool> pendingAuditionUp { false };

    std::array<std::atomic<int>, 128> ccToTargetSlot {};
    std::atomic<int> midiLearnTargetSlot { -1 };
    std::atomic<int> lastLearnedCc { -1 };
    float ccExpressionGain = 1.0f;
    float ccModStrumOffsetMs = 0.0f;
    float ccBodyResOffset = 0.0f;
    float ccVerbOffset = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UkeItAudioProcessor)
};
