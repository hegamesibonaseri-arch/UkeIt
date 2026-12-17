#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>

namespace ukeit
{

enum class RhythmStyle : int
{
    StringBand = 0,
    TahitianBubble,
    SlowImene,
    IslandReggae
};

enum class StrokeType : uint8_t
{
    Rest = 0,
    Down,
    Up,
    Roll,
    Chuck,
    Bubble
};

struct ScheduledStrumEvent
{
    int sampleOffset = 0;
    int midiNote = 60;
    float velocity = 0.8f;
    StrokeType stroke = StrokeType::Down;
    bool isNoteOn = true;
    int midiChannel = 1;
};

class UkeItCookIslandsStrummer
{
public:
    UkeItCookIslandsStrummer();

    void prepare (double sampleRate, int maxBlockSize) noexcept;
    void reset() noexcept;

    void setEnabled (bool shouldEnable) noexcept;
    void setStyle (RhythmStyle newStyle) noexcept;
    void setStrumSpeedMs (float speedMs) noexcept;
    void setBubbleGate (float gate01) noexcept;
    void setTamanu8String (bool enabled) noexcept;
    void setHighAExtension (bool enabled) noexcept;
    void setEndingBrake (bool enabled) noexcept;
    void setCapo (int semitones) noexcept;
    void setHumanizeAmount (float amount01) noexcept;

    void triggerManualChord (int rootPitchClass, bool isMinor, bool isSeventh, bool isUpstroke) noexcept;
    void processMidiBlock (juce::MidiBuffer& midiMessages, int numSamples,
                         double bpm, bool isPlaying, double ppqPosition);

    uint32_t getPackedFrets() const noexcept { return packedFretsAtomic.load (std::memory_order_relaxed); }
    int getCurrentStepIndex() const noexcept { return currentStepAtomic.load (std::memory_order_relaxed); }
    int getActiveRootPitchClass() const noexcept { return activeRootAtomic.load (std::memory_order_relaxed); }
    bool getActiveIsMinor() const noexcept { return activeMinorAtomic.load (std::memory_order_relaxed); }
    StrokeType getLastStrokeType() const noexcept { return static_cast<StrokeType> (lastStrokeAtomic.load (std::memory_order_relaxed)); }
    int consumePendingFretShift() noexcept { return pendingFretShiftAtomic.exchange (0, std::memory_order_relaxed); }

    void setCustomStep (int stepIndex, StrokeType stroke) noexcept;
    StrokeType getStep (int stepIndex) const noexcept;
    void resetCustomPattern() noexcept { useCustomPattern.store (false, std::memory_order_relaxed); }
    juce::MidiMessageSequence renderCurrentGrooveToMidiSequence (int ticksPerQuarterNote = 960, double bpm = 124.0) const;

private:
    StrokeType getPatternStep (int stepIndex) const noexcept;
    void scheduleStrokeAt (StrokeType stroke, int baseSampleOffset, float baseVelocity, double bpm);
    void updateChordVoicingFromNotes (const int* notes, int count) noexcept;
    void updateChordVoicingFromManual (int rootPitchClass, bool isMinor, bool isSeventh) noexcept;
    void applyVoicingToMidiNotes (const std::array<int, 4>& frets) noexcept;
    float nextHumanRandom (float scale) noexcept;

    double sampleRate = 44100.0;
    int maxBlockSize = 512;

    bool enabled = true;
    RhythmStyle style = RhythmStyle::StringBand;
    float strumSpeedMs = 22.0f;
    float bubbleGate = 0.55f;
    bool tamanu8String = false;
    bool highAExtension = false;
    bool endingBrake = false;
    int capoOffset = 0;
    float humanizeAmount = 0.25f;

    std::array<bool, 128> heldNotes {};
    int heldNoteCount = 0;
    bool sustainPedalDown = false;
    std::array<bool, 128> sustainedNotes {};

    int activeRoot = 0;
    bool activeIsMinor = false;
    bool activeIsSeventh = false;
    int activeBassPitchClass = -1;
    std::array<int, 4> currentFrets { 0, 0, 0, 3 };
    std::array<int, 4> activeMidiNotes { 67, 60, 64, 72 };
    float lastVoicingAvgFret = 1.5f;

    double stepAccumulatorBeats = 0.0;
    int stepCounter = 0;
    bool wasPlaying = false;
    double lastPpq = -1.0;

    static constexpr size_t kMaxScheduledEvents = 256;
    std::array<ScheduledStrumEvent, kMaxScheduledEvents> scheduledQueue;
    size_t queueCount = 0;

    struct ActiveNoteOff
    {
        int samplesRemaining = 0;
        int midiNote = 60;
        int midiChannel = 1;
    };
    static constexpr size_t kMaxPendingOffs = 64;
    std::array<ActiveNoteOff, kMaxPendingOffs> pendingOffs;
    size_t pendingOffCount = 0;

    uint32_t rngState = 0x51A7C39Du;

    std::atomic<uint32_t> packedFretsAtomic { 0x03000000u };
    std::atomic<int> currentStepAtomic { 0 };
    std::atomic<int> activeRootAtomic { 0 };
    std::atomic<bool> activeMinorAtomic { false };
    std::atomic<uint8_t> lastStrokeAtomic { static_cast<uint8_t> (StrokeType::Down) };
    std::atomic<int> pendingFretShiftAtomic { 0 };

    std::array<std::atomic<uint8_t>, 16> customPattern {};
    std::atomic<bool> useCustomPattern { false };
};

} // namespace ukeit
