#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cstdint>

namespace ukeit
{

enum class RhythmStyle : int
{
    StringBand = 0,
    TahitianBubble = 1,
    SlowImene = 2,
    IslandReggae = 3
};

enum class StrokeType : uint8_t
{
    Rest = 0,
    Down = 1,
    Up = 2,
    Roll = 3,
    Chuck = 4,
    Bubble = 5
};

struct ScheduledStrumEvent
{
    int64_t triggerSample = 0;
    int midiNote = 60;
    float velocity = 0.8f;
    uint8_t courseIndex = 0; // 0=G, 1=C, 2=E, 3=A
    bool isNoteOn = true;
    bool isUpstroke = false;
    bool isChuck = false;
    bool isBubbleMute = false;
    bool active = false;
};

class UkeItCookIslandsStrummer
{
public:
    UkeItCookIslandsStrummer() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    void setEnabled (bool enabled) noexcept;
    void setStyle (RhythmStyle style) noexcept { currentStyle = style; }
    void setStrumSpeedMs (float speedMs) noexcept { strumSpeedMs = juce::jlimit (6.0f, 65.0f, speedMs); }
    void setBubbleGate (float gate01) noexcept { bubbleGate = juce::jlimit (0.15f, 1.0f, gate01); }
    void setTamanu8String (bool enabled) noexcept { tamanu8String = enabled; }
    void setHighAExtension (bool enabled) noexcept { highAExtension = enabled; }
    void setEndingBrake (bool enabled) noexcept { endingBrake = enabled; }
    void setCapo (int capoFret) noexcept { capoOffset = juce::jlimit (0, 12, capoFret); }

    void triggerManualChord (int rootPitchClass, bool isMinor, bool isSeventh, bool isUpstroke);

    void handleIncomingMidi (const juce::MidiMessage& msg);

    void processMidiBlock (juce::MidiBuffer& incomingAndOutgoingMidi,
                           int numSamples,
                           double hostBpm,
                           bool hostPlaying,
                           double hostPpqPosition);

    int consumePendingFretShift() noexcept
    {
        const int delta = pendingFretShift;
        pendingFretShift = 0;
        return delta;
    }

    int getCurrentStepIndex() const noexcept { return currentStepAtomic.load (std::memory_order_relaxed); }
    uint32_t getPackedFrets() const noexcept { return packedFretsAtomic.load (std::memory_order_relaxed); }
    int getActiveRootPitchClass() const noexcept { return activeRootAtomic.load (std::memory_order_relaxed); }
    bool getActiveIsMinor() const noexcept { return activeMinorAtomic.load (std::memory_order_relaxed); }

    void setCustomStep (int stepIndex, StrokeType stroke) noexcept;
    StrokeType getStep (int stepIndex) const noexcept;
    void resetCustomPattern() noexcept { useCustomPattern.store (false, std::memory_order_relaxed); }
    juce::MidiMessageSequence renderCurrentGrooveToMidiSequence (int ticksPerQuarterNote = 960) const;

private:
    static constexpr size_t kQueueCapacity = 1024;
    static constexpr std::array<int, 4> kOpenStrings = { 67, 60, 64, 69 }; // High-G4, C4, E4, A4

    void rebuildActiveChordFromLatchedNotes() noexcept;
    void updateVoicingFretDelta (const std::array<int, 4>& frets) noexcept;
    void scheduleStrumStroke (int64_t baseSample, StrokeType stroke, double bpm) noexcept;
    void enqueueEvent (const ScheduledStrumEvent& ev) noexcept;
    void flushAllActiveNotes (juce::MidiBuffer& outMidi, int sampleOffset) noexcept;
    StrokeType getPatternStep (int stepIndex) const noexcept;

    double currentSampleRate = 44100.0;
    int64_t absoluteSamplePos = 0;
    double internalPhaseSamples = 0.0;
    int lastStepTriggered = -1;

    bool isEnabled = true;
    bool wasEnabled = true;
    RhythmStyle currentStyle = RhythmStyle::StringBand;
    float strumSpeedMs = 22.0f;
    float bubbleGate = 0.55f;
    bool tamanu8String = false;
    bool highAExtension = false;
    bool endingBrake = false;
    int capoOffset = 0;

    bool sustainPedalDown = false;
    std::array<bool, 128> physicallyHeldNotes {};
    std::array<bool, 128> latchedNotes {};
    bool chordActive = false;

    int activeRoot = 0; // C
    bool activeIsMinor = false;
    bool activeIsSeventh = false;
    std::array<int, 4> activeFrets = { 0, 0, 0, 3 }; // C major default
    std::array<int, 4> activeMidiNotes = { 67, 60, 64, 72 };
    float lastVoicingAvgFret = 0.75f;
    int pendingFretShift = 0;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> smoothedBpm;
    std::array<ScheduledStrumEvent, kQueueCapacity> eventQueue {};
    std::array<bool, 128> soundingMidiNotes {};
    juce::MidiBuffer scratchMidiBuffer;

    std::atomic<int> currentStepAtomic { 0 };
    std::atomic<uint32_t> packedFretsAtomic { 0x03000000u };
    std::atomic<int> activeRootAtomic { 0 };
    std::atomic<bool> activeMinorAtomic { false };
    std::array<std::atomic<uint8_t>, 16> customPattern {};
    std::atomic<bool> useCustomPattern { false };
    int activeBassPitchClass = -1;
};

} // namespace ukeit
