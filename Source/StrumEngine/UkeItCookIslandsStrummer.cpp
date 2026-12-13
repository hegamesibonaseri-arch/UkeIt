#include "UkeItCookIslandsStrummer.h"
#include <cmath>

namespace ukeit
{

void UkeItCookIslandsStrummer::prepare (double sampleRate, int /*maxBlockSize*/)
{
    currentSampleRate = juce::jmax (8000.0, sampleRate);
    scratchMidiBuffer.ensureSize (16384);
    smoothedBpm.reset (currentSampleRate, 0.020);
    smoothedBpm.setCurrentAndTargetValue (124.0);
    reset();
}

void UkeItCookIslandsStrummer::reset() noexcept
{
    absoluteSamplePos = 0;
    internalPhaseSamples = 0.0;
    lastStepTriggered = -1;
    sustainPedalDown = false;
    physicallyHeldNotes.fill (false);
    latchedNotes.fill (false);
    soundingMidiNotes.fill (false);
    chordActive = false;
    pendingFretShift = 0;

    for (auto& ev : eventQueue)
        ev.active = false;

    scratchMidiBuffer.clear();
}

void UkeItCookIslandsStrummer::setEnabled (bool enabled) noexcept
{
    isEnabled = enabled;
}

void UkeItCookIslandsStrummer::enqueueEvent (const ScheduledStrumEvent& ev) noexcept
{
    for (auto& slot : eventQueue)
    {
        if (! slot.active)
        {
            slot = ev;
            slot.active = true;
            return;
        }
    }
}

void UkeItCookIslandsStrummer::flushAllActiveNotes (juce::MidiBuffer& outMidi, int sampleOffset) noexcept
{
    for (int n = 0; n < 128; ++n)
    {
        if (soundingMidiNotes[static_cast<size_t> (n)])
        {
            outMidi.addEvent (juce::MidiMessage::noteOff (1, n), sampleOffset);
            soundingMidiNotes[static_cast<size_t> (n)] = false;
        }
    }

    for (auto& ev : eventQueue)
        ev.active = false;
}

void UkeItCookIslandsStrummer::updateVoicingFretDelta (const std::array<int, 4>& frets) noexcept
{
    const float avgFret = 0.25f * static_cast<float> (frets[0] + frets[1] + frets[2] + frets[3]);
    const int delta = static_cast<int> (std::round (std::abs (avgFret - lastVoicingAvgFret)));
    if (delta >= 2)
        pendingFretShift = delta;

    lastVoicingAvgFret = avgFret;

    const uint32_t packed =
        (static_cast<uint32_t> (frets[0] & 0xFF)) |
        (static_cast<uint32_t> (frets[1] & 0xFF) << 8) |
        (static_cast<uint32_t> (frets[2] & 0xFF) << 16) |
        (static_cast<uint32_t> (frets[3] & 0xFF) << 24);
    packedFretsAtomic.store (packed, std::memory_order_relaxed);
}

void UkeItCookIslandsStrummer::triggerManualChord (int rootPitchClass, bool isMinor, bool isSeventh, bool isUpstroke)
{
    activeRoot = ((rootPitchClass % 12) + 12) % 12;
    activeIsMinor = isMinor;
    activeIsSeventh = isSeventh;

    // Build chord target pitch classes
    const int third = (activeRoot + (activeIsMinor ? 3 : 4)) % 12;
    const int fifth = (activeRoot + 7) % 12;
    const int seventh = (activeRoot + 10) % 12;

    std::array<int, 4> frets { 0, 0, 0, 0 };
    for (size_t s = 0; s < 4; ++s)
    {
        const int openNote = kOpenStrings[s] + capoOffset;
        int bestFret = 0;
        int bestDist = 99;
        for (int f = 0; f <= 7; ++f)
        {
            const int pc = (openNote + f) % 12;
            const bool isTone = (pc == activeRoot || pc == third || pc == fifth || (activeIsSeventh && pc == seventh));
            if (isTone)
            {
                const int dist = std::abs (f - static_cast<int> (std::round (lastVoicingAvgFret)));
                if (dist < bestDist)
                {
                    bestDist = dist;
                    bestFret = f;
                }
            }
        }
        frets[s] = bestFret;
        activeMidiNotes[s] = juce::jlimit (24, 108, openNote + bestFret);
    }

    if (highAExtension && frets[3] < 5)
    {
        frets[3] = 5;
        activeMidiNotes[3] = juce::jlimit (24, 108, kOpenStrings[3] + capoOffset + 5);
    }

    activeFrets = frets;
    activeRootAtomic.store (activeRoot, std::memory_order_relaxed);
    activeMinorAtomic.store (activeIsMinor, std::memory_order_relaxed);
    updateVoicingFretDelta (activeFrets);

    scheduleStrumStroke (absoluteSamplePos, isUpstroke ? StrokeType::Up : StrokeType::Down, smoothedBpm.getCurrentValue());
}

void UkeItCookIslandsStrummer::rebuildActiveChordFromLatchedNotes() noexcept
{
    uint16_t pitchMask = 0;
    int lowestNote = 127;
    int noteCount = 0;

    for (int n = 0; n < 128; ++n)
    {
        if (latchedNotes[static_cast<size_t> (n)])
        {
            pitchMask |= static_cast<uint16_t> (1u << (n % 12));
            if (n < lowestNote)
                lowestNote = n;
            ++noteCount;
        }
    }

    chordActive = (noteCount > 0);
    if (! chordActive)
        return;

    int detectedRoot = lowestNote % 12;
    bool detectedMinor = false;
    bool detectedSeventh = false;

    // 12-bit barrel-rotation chord recognizer
    for (int root = 0; root < 12; ++root)
    {
        uint16_t rotated = 0;
        for (int b = 0; b < 12; ++b)
        {
            if (pitchMask & (1u << ((root + b) % 12)))
                rotated |= static_cast<uint16_t> (1u << b);
        }

        const bool hasMaj3 = (rotated & (1u << 4)) != 0;
        const bool hasMin3 = (rotated & (1u << 3)) != 0;
        const bool hasP5   = (rotated & (1u << 7)) != 0;
        const bool hasMin7 = (rotated & (1u << 10)) != 0;

        if (hasMaj3 && hasP5)
        {
            detectedRoot = root;
            detectedMinor = false;
            detectedSeventh = hasMin7;
            break;
        }
        if (hasMin3 && hasP5)
        {
            detectedRoot = root;
            detectedMinor = true;
            detectedSeventh = hasMin7;
            break;
        }
    }

    activeRoot = detectedRoot;
    activeIsMinor = detectedMinor;
    activeIsSeventh = detectedSeventh;
    activeBassPitchClass = lowestNote % 12;

    const int third = (activeRoot + (activeIsMinor ? 3 : 4)) % 12;
    const int fifth = (activeRoot + 7) % 12;
    const int seventh = (activeRoot + 10) % 12;

    std::array<int, 4> frets { 0, 0, 0, 0 };
    for (size_t s = 0; s < 4; ++s)
    {
        const int openNote = kOpenStrings[s] + capoOffset;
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
        activeMidiNotes[s] = juce::jlimit (24, 108, openNote + bestFret);
    }

    if (highAExtension && frets[3] < 5)
    {
        frets[3] = 5;
        activeMidiNotes[3] = juce::jlimit (24, 108, kOpenStrings[3] + capoOffset + 5);
    }

    activeFrets = frets;
    activeRootAtomic.store (activeRoot, std::memory_order_relaxed);
    activeMinorAtomic.store (activeIsMinor, std::memory_order_relaxed);
    updateVoicingFretDelta (activeFrets);
}

void UkeItCookIslandsStrummer::handleIncomingMidi (const juce::MidiMessage& msg)
{
    if (msg.isController() && msg.getControllerNumber() == 64)
    {
        const bool nowDown = (msg.getControllerValue() >= 64);
        if (sustainPedalDown && ! nowDown)
        {
            for (size_t n = 0; n < 128; ++n)
            {
                if (latchedNotes[n] && ! physicallyHeldNotes[n])
                    latchedNotes[n] = false;
            }
            rebuildActiveChordFromLatchedNotes();
        }
        sustainPedalDown = nowDown;
        return;
    }

    if (msg.isNoteOn())
    {
        const auto n = static_cast<size_t> (juce::jlimit (0, 127, msg.getNoteNumber()));
        physicallyHeldNotes[n] = true;
        latchedNotes[n] = true;
        rebuildActiveChordFromLatchedNotes();
    }
    else if (msg.isNoteOff())
    {
        const auto n = static_cast<size_t> (juce::jlimit (0, 127, msg.getNoteNumber()));
        physicallyHeldNotes[n] = false;
        if (! sustainPedalDown)
        {
            latchedNotes[n] = false;
            rebuildActiveChordFromLatchedNotes();
        }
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

juce::MidiMessageSequence UkeItCookIslandsStrummer::renderCurrentGrooveToMidiSequence (int tpqn) const
{
    juce::MidiMessageSequence seq;
    const double stepTicks = static_cast<double> (tpqn) * 0.25;
    const double strumTicks = stepTicks * 0.14;

    for (int s = 0; s < 16; ++s)
    {
        const StrokeType st = getPatternStep (s);
        if (st == StrokeType::Rest)
            continue;

        const bool isUp = (st == StrokeType::Up);
        const bool isShort = (st == StrokeType::Chuck || st == StrokeType::Bubble);
        const double baseTick = s * stepTicks;
        const float vel = (st == StrokeType::Chuck) ? 0.58f : (isUp ? 0.74f : 0.86f);
        const double dur = isShort ? (stepTicks * 0.45) : (stepTicks * 0.92);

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

StrokeType UkeItCookIslandsStrummer::getPatternStep (int stepIndex) const noexcept
{
    const int s = stepIndex & 15;
    if (endingBrake)
        return (s % 2 == 0) ? StrokeType::Roll : StrokeType::Up;

    if (useCustomPattern.load (std::memory_order_relaxed))
        return static_cast<StrokeType> (customPattern[static_cast<size_t> (s)].load (std::memory_order_relaxed));

    static constexpr std::array<std::array<StrokeType, 16>, 4> kPatterns = {{
        // StringBand (Cook Islands fast island strum)
        { StrokeType::Down, StrokeType::Rest, StrokeType::Down, StrokeType::Up,
          StrokeType::Chuck, StrokeType::Up, StrokeType::Down, StrokeType::Up,
          StrokeType::Down, StrokeType::Rest, StrokeType::Down, StrokeType::Up,
          StrokeType::Chuck, StrokeType::Up, StrokeType::Roll, StrokeType::Up },
        // TahitianBubble (muted staccato bubble groove)
        { StrokeType::Bubble, StrokeType::Up, StrokeType::Bubble, StrokeType::Up,
          StrokeType::Chuck, StrokeType::Up, StrokeType::Bubble, StrokeType::Up,
          StrokeType::Bubble, StrokeType::Up, StrokeType::Bubble, StrokeType::Up,
          StrokeType::Chuck, StrokeType::Up, StrokeType::Bubble, StrokeType::Up },
        // SlowImene (warm hymn ballad)
        { StrokeType::Down, StrokeType::Rest, StrokeType::Rest, StrokeType::Rest,
          StrokeType::Down, StrokeType::Rest, StrokeType::Up, StrokeType::Rest,
          StrokeType::Rest, StrokeType::Rest, StrokeType::Up, StrokeType::Rest,
          StrokeType::Down, StrokeType::Rest, StrokeType::Up, StrokeType::Rest },
        // IslandReggae (offbeat skank)
        { StrokeType::Rest, StrokeType::Rest, StrokeType::Chuck, StrokeType::Rest,
          StrokeType::Down, StrokeType::Up, StrokeType::Rest, StrokeType::Rest,
          StrokeType::Rest, StrokeType::Rest, StrokeType::Chuck, StrokeType::Rest,
          StrokeType::Down, StrokeType::Up, StrokeType::Rest, StrokeType::Rest }
    }};

    const auto styleIdx = static_cast<size_t> (juce::jlimit (0, 3, static_cast<int> (currentStyle)));
    return kPatterns[styleIdx][static_cast<size_t> (s)];
}

void UkeItCookIslandsStrummer::scheduleStrumStroke (int64_t baseSample, StrokeType stroke, double bpm) noexcept
{
    if (stroke == StrokeType::Rest)
        return;

    const bool isUp = (stroke == StrokeType::Up);
    const bool isChuck = (stroke == StrokeType::Chuck);
    const bool isBubble = (stroke == StrokeType::Bubble);
    const double tempoScale = juce::jlimit (0.65, 1.35, 130.0 / juce::jmax (40.0, bpm));
    const double dirScale = isUp ? 0.72 : (stroke == StrokeType::Roll ? 0.52 : 1.12);
    const double totalSweepSamples = (static_cast<double> (strumSpeedMs) * 0.001) * currentSampleRate * tempoScale * dirScale;
    const double perStringSamples = totalSweepSamples / 3.0;
    const double sixteenthSamples = (60.0 / juce::jmax (40.0, bpm)) * 0.25 * currentSampleRate;

    const float baseVel = isChuck ? 0.62f : (isUp ? 0.76f : (stroke == StrokeType::Roll ? 0.92f : 0.86f));
    const int64_t gateLen = static_cast<int64_t> (sixteenthSamples * (isBubble ? (0.35 + 0.55 * bubbleGate) : 1.8));

    for (int i = 0; i < 4; ++i)
    {
        const int course = isUp ? (3 - i) : i;
        const int64_t offset = static_cast<int64_t> (std::round (i * perStringSamples));
        const int note = activeMidiNotes[static_cast<size_t> (course)];

        ScheduledStrumEvent onEv;
        onEv.triggerSample = baseSample + offset;
        onEv.midiNote = note;
        onEv.velocity = juce::jlimit (0.1f, 1.0f, baseVel - 0.03f * static_cast<float> (i));
        onEv.courseIndex = static_cast<uint8_t> (course);
        onEv.isNoteOn = true;
        onEv.isUpstroke = isUp;
        onEv.isChuck = isChuck;
        onEv.isBubbleMute = false;
        enqueueEvent (onEv);

        if (tamanu8String)
        {
            ScheduledStrumEvent compEv = onEv;
            compEv.triggerSample += static_cast<int64_t> (0.0022 * currentSampleRate);
            compEv.velocity *= 0.72f;
            // Octave companion on C course, unison shimmer on others
            if (course == 1)
                compEv.midiNote = juce::jmin (108, note + 12);
            enqueueEvent (compEv);
        }

        if (isBubble || isChuck)
        {
            ScheduledStrumEvent offEv;
            offEv.triggerSample = baseSample + offset + gateLen;
            offEv.midiNote = note;
            offEv.velocity = 0.0f;
            offEv.courseIndex = static_cast<uint8_t> (course);
            offEv.isNoteOn = false;
            offEv.isBubbleMute = isBubble;
            enqueueEvent (offEv);
        }
    }
}

void UkeItCookIslandsStrummer::processMidiBlock (juce::MidiBuffer& incomingAndOutgoingMidi,
                                                 int numSamples,
                                                 double hostBpm,
                                                 bool hostPlaying,
                                                 double hostPpqPosition)
{
    scratchMidiBuffer.clear();

    if (wasEnabled && ! isEnabled)
    {
        flushAllActiveNotes (scratchMidiBuffer, 0);
        incomingAndOutgoingMidi.swapWith (scratchMidiBuffer);
        wasEnabled = false;
        absoluteSamplePos += numSamples;
        return;
    }
    wasEnabled = isEnabled;

    if (! isEnabled)
    {
        absoluteSamplePos += numSamples;
        return;
    }

    smoothedBpm.setTargetValue (juce::jlimit (40.0, 240.0, hostBpm));
    const double effectiveBpm = smoothedBpm.skip (numSamples);

    for (const auto metadata : incomingAndOutgoingMidi)
        handleIncomingMidi (metadata.getMessage());

    if (chordActive)
    {
        const double sixteenthSamples = (60.0 / effectiveBpm) * 0.25 * currentSampleRate;

        if (hostPlaying && hostPpqPosition >= 0.0)
        {
            const double startSixteenth = hostPpqPosition * 4.0;
            const double endSixteenth = startSixteenth + (static_cast<double> (numSamples) / sixteenthSamples);
            const int firstStep = static_cast<int> (std::floor (startSixteenth));
            const int lastStep  = static_cast<int> (std::floor (endSixteenth));

            for (int step = firstStep; step <= lastStep; ++step)
            {
                if (step != lastStepTriggered)
                {
                    lastStepTriggered = step;
                    const double deltaSixteenths = juce::jmax (0.0, static_cast<double> (step) - startSixteenth);
                    const int sampleOffset = juce::jlimit (0, juce::jmax (0, numSamples - 1),
                                                           static_cast<int> (std::round (deltaSixteenths * sixteenthSamples)));
                    const int wrappedStep = ((step % 16) + 16) % 16;
                    currentStepAtomic.store (wrappedStep, std::memory_order_relaxed);
                    scheduleStrumStroke (absoluteSamplePos + sampleOffset, getPatternStep (wrappedStep), effectiveBpm);
                }
            }
        }
        else
        {
            // Free-running internal groove clock when DAW transport is stopped
            double remaining = static_cast<double> (numSamples);
            int offset = 0;
            while (remaining > 0.0)
            {
                if (internalPhaseSamples <= 0.0)
                {
                    lastStepTriggered = (lastStepTriggered + 1) & 15;
                    currentStepAtomic.store (lastStepTriggered, std::memory_order_relaxed);
                    scheduleStrumStroke (absoluteSamplePos + offset, getPatternStep (lastStepTriggered), effectiveBpm);
                    internalPhaseSamples += sixteenthSamples;
                }
                const double advance = juce::jmin (remaining, internalPhaseSamples);
                internalPhaseSamples -= advance;
                remaining -= advance;
                offset += static_cast<int> (std::round (advance));
            }
        }
    }

    const int64_t blockEnd = absoluteSamplePos + numSamples;
    for (auto& ev : eventQueue)
    {
        if (! ev.active)
            continue;

        if (ev.triggerSample < blockEnd)
        {
            const int sampleOffset = juce::jlimit (0, juce::jmax (0, numSamples - 1),
                                                   static_cast<int> (ev.triggerSample - absoluteSamplePos));
            if (ev.isNoteOn)
            {
                // Encode articulation flags cleanly in MIDI channel:
                // ch 1 = Down, ch 2 = Up, ch 3 = Chuck
                const int ch = ev.isChuck ? 3 : (ev.isUpstroke ? 2 : 1);
                scratchMidiBuffer.addEvent (juce::MidiMessage::noteOn (ch, ev.midiNote, ev.velocity), sampleOffset);
                soundingMidiNotes[static_cast<size_t> (ev.midiNote)] = true;
            }
            else
            {
                const int ch = ev.isBubbleMute ? 4 : 1;
                scratchMidiBuffer.addEvent (juce::MidiMessage::noteOff (ch, ev.midiNote), sampleOffset);
                soundingMidiNotes[static_cast<size_t> (ev.midiNote)] = false;
            }
            ev.active = false;
        }
    }

    incomingAndOutgoingMidi.swapWith (scratchMidiBuffer);
    absoluteSamplePos = blockEnd;
}

} // namespace ukeit
