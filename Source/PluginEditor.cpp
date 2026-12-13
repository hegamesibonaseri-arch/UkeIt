#include "PluginEditor.h"

namespace
{
constexpr uint32_t kBgDark     = 0xFF101114u;
constexpr uint32_t kPanelDark  = 0xFF1A1C22u;
constexpr uint32_t kGold       = 0xFFD4AF37u;
constexpr uint32_t kGoldBright = 0xFFF5C842u;
constexpr uint32_t kTeal       = 0xFF2DD4BFu;
constexpr uint32_t kTextMain   = 0xFFF1F5F9u;
}

void UkeItAudioProcessorEditor::MidiDragHandle::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (kPanelDark));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    g.setColour (juce::Colour (kGold));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.2f);
    g.setColour (juce::Colour (kGoldBright));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText ("DRAG MIDI", getLocalBounds(), juce::Justification::centred);
}

void UkeItAudioProcessorEditor::MidiDragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 6)
        return;

    dragStarted = true;
    auto tempFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("UkeIt_Groove.mid");
    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote (960);
    midiFile.addTrack (proc.renderCurrentGrooveToMidiSequence (960));

    if (auto out = tempFile.createOutputStream())
    {
        out->setPosition (0);
        out->truncate();
        midiFile.writeTo (*out);
    }

    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ tempFile.getFullPathName() }, false);
}

UkeItAudioProcessorEditor::UkeItAudioProcessorEditor (UkeItAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), midiDragHandle (p)
{
    setSize (900, 560);
    setResizable (true, true);
    setResizeLimits (760, 480, 1440, 900);
    setWantsKeyboardFocus (true);

    auto& apvts = audioProcessor.getAPVTS();

    styleBox.addItemList ({ "String-Band", "Tahitian Bubble", "Slow 'Imene", "Island Reggae" }, 1);
    bodyBox.addItemList ({ "Koa Concert", "Kuki Tamanu 8-Str", "Resonator Banjo" }, 1);
    playModeBox.addItemList ({ "Strum Mode", "Solo Mode" }, 1);
    for (int c = 0; c <= 12; ++c)
        capoBox.addItem ("Capo " + juce::String (c), c + 1);

    addAndMakeVisible (styleBox);
    addAndMakeVisible (bodyBox);
    addAndMakeVisible (playModeBox);
    addAndMakeVisible (capoBox);
    addAndMakeVisible (strumEnabledBtn);
    addAndMakeVisible (highABtn);
    addAndMakeVisible (brakeBtn);
    addAndMakeVisible (midiDragHandle);

    midiLearnBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (kPanelDark));
    midiLearnBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (kTeal));
    midiLearnBtn.onClick = [this]
    {
        const bool next = ! audioProcessor.isMidiLearnArmed();
        audioProcessor.setMidiLearnArmed (next);
        midiLearnBtn.setButtonText (next ? "Move CC..." : "MIDI Learn");
    };
    addAndMakeVisible (midiLearnBtn);

    styleAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_style", styleBox);
    bodyAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_body_type", bodyBox);
    playModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_play_mode", playModeBox);
    capoAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_capo", capoBox);
    strumAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "ukeit_strum_enabled", strumEnabledBtn);
    highAAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "ukeit_high_a", highABtn);
    brakeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "ukeit_ending_brake", brakeBtn);

    static constexpr std::array<const char*, 6> kParamIds = {
        "ukeit_body_res", "ukeit_strum_speed", "ukeit_mono_snap",
        "ukeit_bubble_gate", "ukeit_island_verb", "ukeit_master_out"
    };
    static constexpr std::array<const char*, 6> kTitles = {
        "Body Res", "Strum Speed", "Monofilament", "Bubble Gate", "Island Verb", "Master Out"
    };
    static constexpr std::array<const char*, 6> kSuffixes = {
        " %", " ms", " %", " %", " %", " dB"
    };

    for (size_t i = 0; i < 6; ++i)
    {
        configureKnob (knobs[i], knobLabels[i], kTitles[i], kSuffixes[i]);
        knobAtts[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, kParamIds[i], knobs[i]);
    }

    static constexpr std::array<const char*, 8> kPadNames = { "C", "G", "Am", "F", "D", "Em", "Dm", "G7" };
    for (size_t i = 0; i < 8; ++i)
    {
        auto& btn = chordPads[i];
        btn.setButtonText (kPadNames[i]);
        btn.setColour (juce::TextButton::buttonColourId, juce::Colour (kPanelDark));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colour (kGoldBright));
        btn.onClick = [this, idx = static_cast<int> (i)]
        {
            const bool upstroke = juce::ModifierKeys::getCurrentModifiers().isShiftDown();
            audioProcessor.triggerUiChordAudition (idx, upstroke);
            repaint();
        };
        addAndMakeVisible (btn);
    }

    startTimerHz (30);
}

UkeItAudioProcessorEditor::~UkeItAudioProcessorEditor()
{
    stopTimer();
}

void UkeItAudioProcessorEditor::configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& title, const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 68, 20);
    slider.setTextValueSuffix (suffix);
    slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (kGold));
    slider.setColour (juce::Slider::thumbColourId, juce::Colour (kGoldBright));
    slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (kTextMain));
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (slider);

    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, juce::Colour (kGold));
    addAndMakeVisible (label);
}

void UkeItAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (stepStripBounds.contains (e.getPosition()))
    {
        const float cellW = static_cast<float> (stepStripBounds.getWidth()) / 16.0f;
        const int step = juce::jlimit (0, 15, static_cast<int> ((e.x - stepStripBounds.getX()) / cellW));
        audioProcessor.cycleGrooveStep (step);
        repaint (stepStripBounds);
    }
}

bool UkeItAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto c = key.getTextCharacter();
    if (c >= '1' && c <= '8')
    {
        const int idx = static_cast<int> (c - '1');
        audioProcessor.triggerUiChordAudition (idx, key.getModifiers().isShiftDown());
        repaint();
        return true;
    }
    return false;
}

void UkeItAudioProcessorEditor::timerCallback()
{
    const auto& t = audioProcessor.getTelemetry();
    const uint32_t frets = t.packedFrets.load (std::memory_order_relaxed);
    const int step = t.currentStep.load (std::memory_order_relaxed);
    const float pL = t.peakOutL.load (std::memory_order_relaxed);
    const float pR = t.peakOutR.load (std::memory_order_relaxed);

    if (frets != cachedFrets)
    {
        cachedFrets = frets;
        repaint (fretboardBounds);
    }

    if (step != cachedStep)
    {
        cachedStep = step;
        repaint (stepStripBounds);
    }

    cachedPeakL = juce::jmax (pL, cachedPeakL * 0.86f);
    cachedPeakR = juce::jmax (pR, cachedPeakR * 0.86f);
    repaint (meterBounds);
}

void UkeItAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (kBgDark));

    // Top Header Bar
    auto header = getLocalBounds().removeFromTop (52);
    g.setColour (juce::Colour (kPanelDark));
    g.fillRect (header);
    g.setColour (juce::Colour (kGold).withAlpha (0.4f));
    g.drawHorizontalLine (header.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

    g.setColour (juce::Colour (kGoldBright));
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("UkeIt  |  KAVEA MUSIK", header.reduced (16, 0), juce::Justification::centredLeft);

    // Stereo Output Meter
    g.setColour (juce::Colour (0xFF0A0B0Eu));
    g.fillRoundedRectangle (meterBounds.toFloat(), 4.0f);
    const float hL = juce::jlimit (0.0f, 1.0f, cachedPeakL) * static_cast<float> (meterBounds.getHeight() - 4);
    const float hR = juce::jlimit (0.0f, 1.0f, cachedPeakR) * static_cast<float> (meterBounds.getHeight() - 4);
    const int halfW = (meterBounds.getWidth() - 6) / 2;
    g.setColour (juce::Colour (kTeal));
    g.fillRect (meterBounds.getX() + 2, meterBounds.getBottom() - 2 - static_cast<int> (hL), halfW, static_cast<int> (hL));
    g.fillRect (meterBounds.getX() + 4 + halfW, meterBounds.getBottom() - 2 - static_cast<int> (hR), halfW, static_cast<int> (hR));

    // Live Vector Fretboard
    g.setColour (juce::Colour (0xFF2A1B12u));
    g.fillRoundedRectangle (fretboardBounds.toFloat(), 8.0f);
    g.setColour (juce::Colour (kGold).withAlpha (0.55f));
    g.drawRoundedRectangle (fretboardBounds.toFloat(), 8.0f, 1.5f);

    constexpr int numFrets = 7;
    const float fretW = static_cast<float> (fretboardBounds.getWidth() - 40) / static_cast<float> (numFrets);
    const float startX = static_cast<float> (fretboardBounds.getX() + 24);

    for (int f = 0; f <= numFrets; ++f)
    {
        const float x = startX + f * fretW;
        g.setColour (f == 0 ? juce::Colour (kGoldBright) : juce::Colour (0x66CBD5E1u));
        g.drawLine (x, static_cast<float> (fretboardBounds.getY() + 10),
                    x, static_cast<float> (fretboardBounds.getBottom() - 10), f == 0 ? 3.0f : 1.2f);
    }

    static constexpr std::array<const char*, 4> kStringNames = { "G", "C", "E", "A" };
    const float stringGap = static_cast<float> (fretboardBounds.getHeight() - 24) / 3.0f;
    for (int s = 0; s < 4; ++s)
    {
        const float y = static_cast<float> (fretboardBounds.getY() + 12) + s * stringGap;
        g.setColour (juce::Colour (0xFFDCE6F2u).withAlpha (0.82f));
        g.drawHorizontalLine (static_cast<int> (y), startX, startX + numFrets * fretW);

        g.setColour (juce::Colour (kGold));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (kStringNames[static_cast<size_t> (s)], fretboardBounds.getX() + 4, static_cast<int> (y) - 8, 18, 16, juce::Justification::centred);

        const int fret = static_cast<int> ((cachedFrets >> (s * 8)) & 0xFFu);
        if (fret > 0 && fret <= numFrets)
        {
            const float dotX = startX + (static_cast<float> (fret) - 0.5f) * fretW;
            g.setColour (s == 3 && fret == 5 ? juce::Colour (kTeal) : juce::Colour (kGoldBright));
            g.fillEllipse (dotX - 7.0f, y - 7.0f, 14.0f, 14.0f);
        }
    }

    // 16-Step Groove LED Strip
    const float cellW = static_cast<float> (stepStripBounds.getWidth()) / 16.0f;
    for (int s = 0; s < 16; ++s)
    {
        auto cell = juce::Rectangle<float> (stepStripBounds.getX() + s * cellW + 2.0f,
                                            static_cast<float> (stepStripBounds.getY()),
                                            cellW - 4.0f,
                                            static_cast<float> (stepStripBounds.getHeight()));
        const bool active = (s == cachedStep);
        g.setColour (active ? juce::Colour (kGoldBright) : juce::Colour (kPanelDark));
        g.fillRoundedRectangle (cell, 4.0f);
        g.setColour (juce::Colour (kGold).withAlpha (0.35f));
        g.drawRoundedRectangle (cell, 4.0f, 1.0f);
        g.setColour (active ? juce::Colour (kBgDark) : juce::Colour (kGoldBright));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String::charToString (audioProcessor.getGrooveStepChar (s)),
                    cell.toNearestInt(), juce::Justification::centred);
    }
}

void UkeItAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (52);
    meterBounds = header.removeFromRight (38).reduced (6, 8);

    area.reduce (14, 10);

    auto topControls = area.removeFromTop (32);
    styleBox.setBounds (topControls.removeFromLeft (142).reduced (2));
    bodyBox.setBounds (topControls.removeFromLeft (148).reduced (2));
    playModeBox.setBounds (topControls.removeFromLeft (108).reduced (2));
    capoBox.setBounds (topControls.removeFromLeft (86).reduced (2));
    strumEnabledBtn.setBounds (topControls.removeFromLeft (108).reduced (2));
    highABtn.setBounds (topControls.removeFromLeft (96).reduced (2));
    brakeBtn.setBounds (topControls.removeFromLeft (104).reduced (2));
    midiLearnBtn.setBounds (topControls.removeFromRight (84).reduced (2));

    area.removeFromTop (8);
    fretboardBounds = area.removeFromTop (120);

    area.removeFromTop (8);
    auto stepRow = area.removeFromTop (28);
    midiDragHandle.setBounds (stepRow.removeFromRight (88).reduced (2, 0));
    stepRow.removeFromRight (6);
    stepStripBounds = stepRow;

    area.removeFromTop (10);
    auto knobRow = area.removeFromTop (128);
    const int knobW = knobRow.getWidth() / 6;
    for (size_t i = 0; i < 6; ++i)
    {
        auto cell = knobRow.removeFromLeft (knobW).reduced (4);
        knobLabels[i].setBounds (cell.removeFromTop (20));
        knobs[i].setBounds (cell);
    }

    area.removeFromTop (8);
    auto padRow = area.removeFromTop (64);
    const int padW = padRow.getWidth() / 8;
    for (size_t i = 0; i < 8; ++i)
        chordPads[i].setBounds (padRow.removeFromLeft (padW).reduced (4));
}
