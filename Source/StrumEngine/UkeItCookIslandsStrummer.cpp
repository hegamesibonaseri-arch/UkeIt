#include "UkeItCookIslandsStrummer.h"
#include <algorithm>
#include <cmath>

namespace ukeit
{

namespace
{
constexpr std::array<int, 4> kGceaOpenNotes { 67, 60, 64, 69 };
}

UkeItCookIslandsStrummer::UkeItCookIslandsStrummer()
{
    heldNotes.fill (false);
    sustainedNotes.fill (false);
    for (auto& s : customPattern)
        s.store (static_cast<uint8_t> (StrokeType::Rest), std::memory_order_relaxed);
    updateChordVoicingFromManual (0, false, false);
}

void UkeItCookIslandsStrummer::prepare (double newSampleRate, int newMaxBlockSize) noexcept
{
    sampleRate = juce::jmax (8000.0, newSampleRate);
    maxBlockSize = juce::jmax (64, newMaxBlockSize);
    reset();
}

void UkeItCookIslandsStrummer::reset() noexcept
{
    heldNotes.fill (false);
    sustainedNotes.fill (false);
    sustainPedalDown = false;
    heldNoteCount = 0;
    stepAccumulatorBeats = 0.0;
    stepCounter = 0;
    wasPlaying = false;
    lastPpq = -1.0;
    queueCount = 0;
    pendingOffCount = 0;
    currentStepAtomic.store (0, std::memory_order_relaxed);
}

float UkeItCookIslandsStrummer::nextHumanRandom (float scale) noexcept
{
    rngState = rngState * 1664525u + 1013904223u;
    const float unit = (static_cast<float> (rngState >> 8) * (1.0f / 8388608.0f)) - 1.0f; // [-1, 1]
    return unit * scale;
}

void UkeItCookIslandsStrummer::setEnabled (bool shouldEnable) noexcept        { enabled = shouldEnable; }
void UkeItCookIslandsStrummer::setStyle (RhythmStyle newStyle) noexcept         { style = newStyle; }
void UkeItCookIslandsStrummer::setStrumSpeedMs (float speedMs) noexcept        { strumSpeedMs = juce::jlimit (6.0f, 80.0f, speedMs); }
void UkeItCookIslandsStrummer::setBubbleGate (float gate01) noexcept           { bubbleGate = juce::jlimit (0.15f, 1.0f, gate01); }
void UkeItCookIslandsStrummer::setTamanu8String (bool isEnabled) noexcept     { tamanu8String = isEnabled; }
void UkeItCookIslandsStrummer::setHighAExtension (bool isEnabled) noexcept   { highAExtension = isEnabled; }
void UkeItCookIslandsStrummer::setEndingBrake (bool isEnabled) noexcept      { endingBrake = isEnabled; }
void UkeItCookIslandsStrummer::setHumanizeAmount (float amount01) noexcept   { humanizeAmount = juce::jlimit (0.0f, 1.0f, amount01); }

void UkeItCookIslandsStrummer::setCapo (int semitones) noexcept
{
    const int clamped = juce::jlimit (0, 12, semitones);
    if (clamped != capoOffset)
    {
        capoOffset = clamped;
        applyVoicingToMidiNotes (currentFrets);
    }
}

void UkeItCookIslandsStrummer::setCustomStep (int stepIndex, StrokeType stroke) noexcept
{
    if (! useCustomPattern.load (std::memory_order_relaxed))
    {
        for (int i = 0; i < 16; ++i)
            customPattern[static_cast<size_t> (i)].store (static_cast<uint8_t> (getPatternStep (i)), std::memory_order_relaxed);
        useCustomPattern.store (true, std::memory_order_relaxed);
    }
    customPattern[static_cast<size_t> (stepIndex & 15)].store (static_cast<uint8_t> (stroke), std::memory_order_relaxed);
}

StrokeType UkeItCookIslandsStrummer::getStep (int stepIndex) const noexcept
{
    return getPatternStep (stepIndex);
}

void UkeItCookIslandsStrummer::applyVoicingToMidiNotes (const std::array<int, 4>& frets) noexcept
{
    currentFrets = frets;
    uint32_t packed = 0;
    float sumFrets = 0.0f;

    for (size_t s = 0; s < 4; ++s)
    {
        const int f = juce::jlimit (0, 12, frets[s]);
        packed |= (static_cast<uint32_t> (f) & 0xFFu) << (s * 8);
        sumFrets += static_cast<float> (f);

        int openNote = kGceaOpenNotes[s] + capoOffset;
        if (s == 3 && highAExtension && f >= 5)
            openNote += 12;

        activeMidiNotes[s] = juce::jlimit (36, 96, openNote + f);
    }

    lastVoicingAvgFret = sumFrets * 0.25f;
    packedFretsAtomic.store (packed, std::memory_order_relaxed);
}

void UkeItCookIslandsStrummer::updateChordVoicingFromManual (int rootPitchClass, bool isMinor, bool isSeventh) noexcept
{
    activeRoot = ((rootPitchClass % 12) + 12) % 12;
    activeIsMinor = isMinor;
    activeIsSeventh = isSeventh;
    activeBassPitchClass = activeRoot;
    activeRootAtomic.store (activeRoot, std::memory_order_relaxed);
    activeMinorAtomic.store (activeIsMinor, std::memory_order_relaxed);

    // Classic open/handy Cook Islands ukulele shapes (G-C-E-A frets)
    std::array<int, 4> frets { 0, 0, 0, 3 };
    if (activeRoot == 0 && ! activeIsMinor)      frets = { 0, 0, 0, 3 }; // C
    else if (activeRoot == 7 && ! activeIsMinor && ! activeIsSeventh) frets = { 0, 2, 3, 2 }; // G
    else if (activeRoot == 7 && activeIsSeventh) frets = { 0, 2, 1, 2 }; // G7
    else if (activeRoot == 9 && activeIsMinor)   frets = { 2, 0, 0, 0 }; // Am
    else if (activeRoot == 5 && ! activeIsMinor) frets = { 2, 0, 1, 0 }; // F
    else if (activeRoot == 2 && ! activeIsMinor) frets = { 2, 2, 2, 0 }; // D
    else if (activeRoot == 4 && activeIsMinor)   frets = { 0, 4, 3, 2 }; // Em
    else if (activeRoot == 2 && activeIsMinor)   frets = { 2, 2, 1, 0 }; // Dm
    else
    {
        const int third = (activeRoot + (activeIsMinor ? 3 : 4)) % 12;
        const int fifth = (activeRoot + 7) % 12;
        const int seventh = (activeRoot + 10) % 12;
        for (size_t s = 0; s < 4; ++s)
        {
            const int openNote = kGceaOpenNotes[s] + capoOffset;
            int bestFret = 0;
            int bestScore = 999;
            for (int f = 0; f <= 7; ++f)
            {
                const int pc = (openNote + f) % 12;
                if (pc == activeRoot || pc == third || pc == fifth || (activeIsSeventh && pc == seventh))
                {
                    const int score = std::abs (f - static_cast<int> (std::round (lastVoicingAvgFret))) * 2;
                    if (score < bestScore)
                    {
                        bestScore = score;
                        bestFret = f;
                    }
                }
            }
            frets[s] = bestFret;
        }
    }

    const int fretDelta = static_cast<int> (std::round (std::abs (
        static_cast<float> (frets[0] + frets[1] + frets[2] + frets[3]) * 0.25f - lastVoicingAvgFret)));
    if (fretDelta >= 1)
        pendingFretShiftAtomic.fetch_add (fretDelta, std::memory_order_relaxed);

    applyVoicingToMidiNotes (frets);
}

void UkeItCookIslandsStrummer::updateChordVoicingFromNotes (const int* notes, int count) noexcept
{
    if (count <= 0)
        return;

    int lowestNote = 127;
    std::array<bool, 12> pcs {};
    pcs.fill (false);
    for (int i = 0; i < count; ++i)
    {
        lowestNote = juce::jmin (lowestNote, notes[i]);
        pcs[static_cast<size_t> (((notes[i] % 12) + 12) % 12)] = true;
    }

    int detectedRoot = lowestNote % 12;
    bool detectedMinor = false;
    bool detectedSeventh = false;

    for (int r = 0; r < 12; ++r)
    {
        if (pcs[static_cast<size_t> (r)] && pcs[static_cast<size_t> ((r + 7) % 12)])
        {
            if (pcs[static_cast<size_t> ((r + 4) % 12)])
            {
                detectedRoot = r;
                detectedMinor = false;
                detectedSeventh = pcs[static_cast<size_t> ((r + 10) % 12)];
                break;
            }
            if (pcs[static_cast<size_t> ((r + 3) % 12)])
            {
                detectedRoot = r;
                detectedMinor = true;
                detectedSeventh = pcs[static_cast<size_t> ((r + 10) % 12)];
                break;
            }
        }
    }

    activeRoot = detectedRoot;
    activeIsMinor = detectedMinor;
    activeIsSeventh = detectedSeventh;
    activeBassPitchClass = lowestNote % 12;
    activeRootAtomic.store (activeRoot, std::memory_order_relaxed);
    activeMinorAtomic.store (activeIsMinor, std::memory_order_relaxed);

    const int third = (activeRoot + (activeIsMinor ? 3 : 4)) % 12;
    const int fifth = (activeRoot + 7) % 12;
    const int seventh = (activeRoot + 10) % 12;

    std::array<int, 4> frets { 0, 0, 0, 0 };
    for (size_t s = 0; s < 4; ++s)
    {
        const int openNote = kGceaOpenNotes[s] + capoOffset;
        int bestFret = 0;
        int bestScore = 999;
        for (int f = 0; f <= 7; ++f)
        {
            const int pc = (openNote + f) % 12;
            const bool isBassOnC = (s == 1 && pc == activeBassPitchClass);
            const bool isChordTone = (pc == activeRoot || pc == third || pc == fifth || (activeIsSeventh && pc == seventh));
            if (isChordTone || isBassOnC)
            {
                int score = std::abs (f - static_cast<int> (std::round (lastVoicingAvgFret))) * 2;
                if (isBassOnC)
                    score -= 4;
                if (score < bestScore)
                {
                    bestScore = score;
                    bestFret = f;
                }
            }
        }
        frets[s] = bestFret;
    }

    const int fretDelta = static_cast<int> (std::round (std::abs (
        static_cast<float> (frets[0] + frets[1] + frets[2] + frets[3]) * 0.25f - lastVoicingAvgFret)));
    if (fretDelta >= 1)
        pendingFretShiftAtomic.fetch_add (fretDelta, std::memory_order_relaxed);

    applyVoicingToMidiNotes (frets);
}

void UkeItCookIslandsStrummer::triggerManualChord (int rootPitchClass, bool isMinor, bool isSeventh, bool isUpstroke) noexcept
{
    updateChordVoicingFromManual (rootPitchClass, isMinor, isSeventh);
    scheduleStrokeAt (isUpstroke ? StrokeType::Up : StrokeType::Down, 0, 0.85f, 124.0);
}

StrokeType UkeItCookIslandsStrummer::getPatternStep (int stepIndex) const noexcept
{
    const int s = stepIndex & 15;
    if (endingBrake)
        return (s % 2 == 0) ? StrokeType::Roll : StrokeType::Up;

    if (useCustomPattern.load (std::memory_order_relaxed))
        return static_cast<StrokeType> (customPattern[static_cast<size_t> (s)].load (std::memory_order_relaxed));

    switch (style)
    {
        case RhythmStyle::StringBand:
        {
            static constexpr std::array<StrokeType, 16> kPat = {
                StrokeType::Down, StrokeType::Rest, StrokeType::Down, StrokeType::Up,
                StrokeType::Chuck, StrokeType::Up, StrokeType::Down, StrokeType::Up,
                StrokeType::Down, StrokeType::Rest, StrokeType::Down, StrokeType::Up,
                StrokeType::Chuck, StrokeType::Up, StrokeType::Roll, StrokeType::Up
            };
            return kPat[static_cast<size_t> (s)];
        }
        case RhythmStyle::TahitianBubble:
        {
            static constexpr std::array<StrokeType, 16> kPat = {
                StrokeType::Bubble, StrokeType::Up, StrokeType::Bubble, StrokeType::Up,
                StrokeType::Chuck, StrokeType::Up, StrokeType::Bubble, StrokeType::Up,
                StrokeType::Bubble, StrokeType::Up, StrokeType::Bubble, StrokeType::Up,
                StrokeType::Chuck, StrokeType::Up, StrokeType::Roll, StrokeType::Up
            };
            return kPat[static_cast<size_t> (s)];
        }
        case RhythmStyle::SlowImene:
        {
            static constexpr std::array<StrokeType, 16> kPat = {
                StrokeType::Roll, StrokeType::Rest, StrokeType::Rest, StrokeType::Up,
                StrokeType::Down, StrokeType::Rest, StrokeType::Up, StrokeType::Rest,
                StrokeType::Roll, StrokeType::Rest, StrokeType::Rest, StrokeType::Up,
                StrokeType::Down, StrokeType::Rest, StrokeType::Up, StrokeType::Rest
            };
            return kPat[static_cast<size_t> (s)];
        }
        case RhythmStyle::IslandReggae:
        default:
        {
            static constexpr std::array<StrokeType, 16> kPat = {
                StrokeType::Rest, StrokeType::Chuck, StrokeType::Rest, StrokeType::Up,
                StrokeType::Rest, StrokeType::Chuck, StrokeType::Rest, StrokeType::Up,
                StrokeType::Rest, StrokeType::Chuck, StrokeType::Rest, StrokeType::Up,
                StrokeType::Rest, StrokeType::Chuck, StrokeType::Roll, StrokeType::Up
            };
            return kPat[static_cast<size_t> (s)];
        }
    }
}

void UkeItCookIslandsStrummer::scheduleStrokeAt (StrokeType stroke, int baseSampleOffset, float baseVelocity, double bpm)
{
    if (stroke == StrokeType::Rest)
        return;

    lastStrokeAtomic.store (static_cast<uint8_t> (stroke), std::memory_order_relaxed);

    const double safeBpm = juce::jlimit (40.0, 260.0, bpm);
    const double stepSamples = (60.0 / safeBpm) * 0.25 * sampleRate;
    const float speedScale = strumSpeedMs / 22.0f;
    const double strumSpanSamples = juce::jlimit (24.0, stepSamples * 0.65,
        (stroke == StrokeType::Roll ? 55.0 : 22.0) * speedScale * (sampleRate / 1000.0));

    const bool reverseOrder = (stroke == StrokeType::Up);
    const bool isChuck = (stroke == StrokeType::Chuck);
    const bool isBubble = (stroke == StrokeType::Bubble);

    const float gateDurScale = isChuck ? 0.22f : (isBubble ? (0.25f + 0.45f * bubbleGate) : 0.85f);
    const int gateSamples = juce::jmax (128, static_cast<int> (stepSamples * gateDurScale));

    const int courseCount = tamanu8String ? 4 : 4;
    for (int i = 0; i < courseCount; ++i)
    {
        if (queueCount >= kMaxScheduledEvents)
            break;

        const int s = reverseOrder ? (3 - i) : i;
        const float timingJitter = nextHumanRandom (humanizeAmount * 5.5f) * static_cast<float> (sampleRate / 1000.0);
        const int noteOnOffset = juce::jmax (0,
            static_cast<int> (baseSampleOffset + (static_cast<double> (i) * strumSpanSamples) / 3.0 + timingJitter));

        const float accent = (i == 0 && ! reverseOrder) ? 1.06f : (isChuck ? 0.68f : 0.96f);
        const float velJitter = 1.0f + nextHumanRandom (humanizeAmount * 0.11f);
        const float vel = juce::jlimit (0.05f, 1.0f, baseVelocity * accent * velJitter);

        ScheduledStrumEvent ev;
        ev.sampleOffset = noteOnOffset;
        ev.midiNote = activeMidiNotes[static_cast<size_t> (s)];
        ev.velocity = vel;
        ev.stroke = stroke;
        ev.isNoteOn = true;
        ev.midiChannel = reverseOrder ? 2 : (isChuck ? 3 : 1);
        scheduledQueue[queueCount++] = ev;

        if (pendingOffCount < kMaxPendingOffs)
        {
            ActiveNoteOff off;
            off.samplesRemaining = noteOnOffset + gateSamples;
            off.midiNote = ev.midiNote;
            off.midiChannel = isBubble ? 4 : 1;
            pendingOffs[pendingOffCount++] = off;
        }
    }
}

juce::MidiMessageSequence UkeItCookIslandsStrummer::renderCurrentGrooveToMidiSequence (int tpqn, double bpm) const
{
    juce::MidiMessageSequence seq;
    const double safeTpqn = static_cast<double> (juce::jmax (24, tpqn));
    const double stepTicks = safeTpqn * 0.25;
    const double msToTicks = (safeTpqn * (bpm / 60.0)) / 1000.0;
    const double strumTicks = juce::jmin (stepTicks * 0.5, static_cast<double> (strumSpeedMs) * msToTicks);

    for (int s = 0; s < 16; ++s)
    {
        const StrokeType st = getPatternStep (s);
        if (st == StrokeType::Rest)
            continue;

        const bool isUp = (st == StrokeType::Up);
        const bool isShort = (st == StrokeType::Chuck || st == StrokeType::Bubble);
        const double baseTick = s * stepTicks;
        const float vel = (st == StrokeType::Chuck) ? 0.58f : (isUp ? 0.74f : 0.86f);
        const double dur = isShort ? (stepTicks * (0.25 + 0.45 * bubbleGate)) : (stepTicks * 0.88);

        for (int i = 0; i < 4; ++i)
        {
            const int course = isUp ? (3 - i) : i;
            const int note = activeMidiNotes[static_cast<size_t> (course)];
            const double tOn = baseTick + i * (strumTicks / 3.0);
            seq.addEvent (juce::MidiMessage::noteOn (1, note, vel), tOn);
            seq.addEvent (juce::MidiMessage::noteOff (1, note), tOn + dur);
        }
    }
    seq.updateMatchedPairs();
    return seq;
}

void UkeItCookIslandsStrummer::processMidiBlock (juce::MidiBuffer& midiMessages, int numSamples,
                                                double bpm, bool isPlaying, double ppqPosition)
{
    if (numSamples <= 0)
        return;

    juce::MidiBuffer passthroughMidi;
    bool chordChanged = false;
    float lastVel = 0.85f;

    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        if (msg.isController() && msg.getControllerNumber() == 64)
        {
            sustainPedalDown = (msg.getControllerValue() >= 64);
            if (! sustainPedalDown)
            {
                for (int n = 0; n < 128; ++n)
                {
                    if (sustainedNotes[static_cast<size_t> (n)] && ! heldNotes[static_cast<size_t> (n)])
                    {
                        sustainedNotes[static_cast<size_t> (n)] = false;
                        passthroughMidi.addEvent (juce::MidiMessage::noteOff (1, n, 0.0f), meta.samplePosition);
                    }
                }
            }
            continue;
        }

        if (msg.isNoteOn() && msg.getVelocity() > 0)
        {
            const int n = juce::jlimit (0, 127, msg.getNoteNumber());
            if (! heldNotes[static_cast<size_t> (n)])
            {
                heldNotes[static_cast<size_t> (n)] = true;
                ++heldNoteCount;
            }
            sustainedNotes[static_cast<size_t> (n)] = false;
            lastVel = msg.getFloatVelocity();
            chordChanged = true;
        }
        else if (msg.isNoteOff() || (msg.isNoteOn() && msg.getVelocity() == 0))
        {
            const int n = juce::jlimit (0, 127, msg.getNoteNumber());
            if (heldNotes[static_cast<size_t> (n)])
            {
                heldNotes[static_cast<size_t> (n)] = false;
                heldNoteCount = juce::jmax (0, heldNoteCount - 1);
            }
            if (sustainPedalDown)
                sustainedNotes[static_cast<size_t> (n)] = true;
        }
        else
        {
            passthroughMidi.addEvent (msg, meta.samplePosition);
        }
    }

    if (! enabled)
    {
        if (capoOffset != 0)
        {
            juce::MidiBuffer shifted;
            for (const auto meta : midiMessages)
            {
                auto msg = meta.getMessage();
                if (msg.isNoteOnOrOff())
                    msg.setNoteNumber (juce::jlimit (24, 108, msg.getNoteNumber() + capoOffset));
                shifted.addEvent (msg, meta.samplePosition);
            }
            midiMessages.swapWith (shifted);
        }
        return;
    }

    std::array<int, 8> activeList {};
    int activeCount = 0;
    for (int n = 0; n < 128 && activeCount < 8; ++n)
    {
        if (heldNotes[static_cast<size_t> (n)] || sustainedNotes[static_cast<size_t> (n)])
            activeList[static_cast<size_t> (activeCount++)] = n;
    }

    if (chordChanged && activeCount > 0)
    {
        updateChordVoicingFromNotes (activeList.data(), activeCount);
        if (! isPlaying || ppqPosition < 0.0)
            scheduleStrokeAt (StrokeType::Down, 0, lastVel, bpm);
    }

    const double safeBpm = juce::jlimit (40.0, 260.0, bpm);
    const double beatsPerBlock = (static_cast<double> (numSamples) / sampleRate) * (safeBpm / 60.0);
    const double stepSizeBeats = 0.25;

    if (isPlaying && ppqPosition >= 0.0)
    {
        if (! wasPlaying)
        {
            const double stepPos = ppqPosition / stepSizeBeats;
            stepCounter = static_cast<int> (std::floor (stepPos)) & 15;
            const double fracIntoStep = stepPos - std::floor (stepPos);
            stepAccumulatorBeats = fracIntoStep * stepSizeBeats;
        }

        const double startBeats = stepAccumulatorBeats;
        const double endBeats = startBeats + beatsPerBlock;

        int firstStepOffset = static_cast<int> (std::ceil ((startBeats - 1.0e-9) / stepSizeBeats));
        int lastStepOffset  = static_cast<int> (std::floor ((endBeats - 1.0e-9) / stepSizeBeats));

        for (int k = firstStepOffset; k <= lastStepOffset; ++k)
        {
            const double beatAtStep = k * stepSizeBeats;
            const double relBeats = juce::jlimit (0.0, beatsPerBlock, beatAtStep - startBeats);
            const int samplePos = juce::jlimit (0, numSamples - 1,
                static_cast<int> ((relBeats / juce::jmax (1.0e-9, beatsPerBlock)) * numSamples));

            const int stepIdx = ((stepCounter + k) % 16 + 16) % 16;
            currentStepAtomic.store (stepIdx, std::memory_order_relaxed);

            if (activeCount > 0)
                scheduleStrokeAt (getPatternStep (stepIdx), samplePos, lastVel, safeBpm);
        }

        stepAccumulatorBeats = endBeats;
        while (stepAccumulatorBeats >= stepSizeBeats)
        {
            stepAccumulatorBeats -= stepSizeBeats;
            stepCounter = (stepCounter + 1) & 15;
        }
        lastPpq = ppqPosition;
    }
    else
    {
        if (wasPlaying)
            stepAccumulatorBeats = 0.0;
        lastPpq = -1.0;
    }

    wasPlaying = isPlaying;

    juce::MidiBuffer outputMidi = passthroughMidi;

    for (size_t i = 0; i < queueCount; ++i)
    {
        const auto& ev = scheduledQueue[i];
        if (ev.sampleOffset < numSamples)
        {
            const int clampedOffset = juce::jmax (0, ev.sampleOffset);
            if (ev.isNoteOn)
                outputMidi.addEvent (juce::MidiMessage::noteOn (ev.midiChannel, ev.midiNote, ev.velocity), clampedOffset);
            else
                outputMidi.addEvent (juce::MidiMessage::noteOff (ev.midiChannel, ev.midiNote, 0.0f), clampedOffset);
        }
    }

    size_t keepQueue = 0;
    for (size_t i = 0; i < queueCount; ++i)
    {
        auto ev = scheduledQueue[i];
        if (ev.sampleOffset >= numSamples)
        {
            ev.sampleOffset -= numSamples;
            scheduledQueue[keepQueue++] = ev;
        }
    }
    queueCount = keepQueue;

    size_t keepOffs = 0;
    for (size_t i = 0; i < pendingOffCount; ++i)
    {
        auto off = pendingOffs[i];
        if (off.samplesRemaining < numSamples)
        {
            outputMidi.addEvent (juce::MidiMessage::noteOff (off.midiChannel, off.midiNote, 0.0f),
                                  juce::jmax (0, off.samplesRemaining));
        }
        else
        {
            off.samplesRemaining -= numSamples;
            pendingOffs[keepOffs++] = off;
        }
    }
    pendingOffCount = keepOffs;

    midiMessages.swapWith (outputMidi);
}

} // namespace ukeit
