#include "PluginEditor.h"
#include <cmath>

namespace
{
constexpr uint32_t kBgDark     = 0xFF101114u;
constexpr uint32_t kHeaderBg   = 0xFF15171Cu;
constexpr uint32_t kPanelDark  = 0xFF1B1E26u;
constexpr uint32_t kCellDark   = 0xFF1E222Cu;
constexpr uint32_t kGold       = 0xFFD4AF37u;
constexpr uint32_t kGoldBright = 0xFFF5C842u;
constexpr uint32_t kTeal       = 0xFF2DD4BFu;
constexpr uint32_t kTextMain   = 0xFFF1F5F9u;
constexpr uint32_t kTextMuted  = 0xFF94A3B8u;
}

// ============================================================================
// UkeItStudioLookAndFeel
// ============================================================================
UkeItStudioLookAndFeel::UkeItStudioLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (kCellDark));
    setColour (juce::ComboBox::textColourId, juce::Colour (kTextMain));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (kGold).withAlpha (0.4f));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (kHeaderBg));
    setColour (juce::PopupMenu::textColourId, juce::Colour (kTextMain));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (kGold).withAlpha (0.28f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (kCellDark));
    setColour (juce::TextButton::textColourOffId, juce::Colour (kTextMain));
}

void UkeItStudioLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                               float sliderPos, float rotaryStartAngle,
                                               float rotaryEndAngle, juce::Slider& slider)
{
    const float diameter = static_cast<float> (juce::jmin (width, height)) - 10.0f;
    const float radius   = diameter * 0.5f;
    const float cx       = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float cy       = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const float angle    = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // Subtle outer gold halo when knob has value
    if (sliderPos > 0.02f)
    {
        g.setColour (juce::Colour (kGoldBright).withAlpha (0.08f + 0.10f * sliderPos));
        g.fillEllipse (cx - radius - 3.0f, cy - radius - 3.0f, diameter + 6.0f, diameter + 6.0f);
    }

    g.setColour (juce::Colour (0xFF14161Cu));
    g.fillEllipse (cx - radius + 5.0f, cy - radius + 5.0f, diameter - 10.0f, diameter - 10.0f);
    g.setColour (juce::Colour (0xFF2D3342u));
    g.drawEllipse (cx - radius + 5.0f, cy - radius + 5.0f, diameter - 10.0f, diameter - 10.0f, 1.2f);

    juce::Path bgArc;
    bgArc.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xFF2A2F3Cu));
    g.strokePath (bgArc, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valArc;
    valArc.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
    g.setColour (juce::Colour (kGoldBright));
    g.strokePath (valArc, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float pLen = radius - 10.0f;
    const float px = cx + std::sin (angle) * pLen;
    const float py = cy - std::cos (angle) * pLen;
    g.setColour (juce::Colour (kGoldBright));
    g.fillEllipse (px - 2.5f, py - 2.5f, 5.0f, 5.0f);

    g.setColour (juce::Colour (kTextMain));
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText (slider.getTextFromValue (slider.getValue()),
                static_cast<int> (cx - radius), static_cast<int> (cy - 10.0f),
                static_cast<int> (diameter), 20, juce::Justification::centred);
}

void UkeItStudioLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                           int, int, int, int, juce::ComboBox&)
{
    auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));
    g.setColour (juce::Colour (kCellDark));
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (juce::Colour (kGold).withAlpha (0.38f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = static_cast<float> (width) - 14.0f;
    const float ay = static_cast<float> (height) * 0.5f - 2.0f;
    arrow.addTriangle (ax, ay, ax + 7.0f, ay, ax + 3.5f, ay + 4.5f);
    g.setColour (juce::Colour (kGold));
    g.fillPath (arrow);
}

void UkeItStudioLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                               bool, bool)
{
    const bool on = button.getToggleState();
    auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (on ? juce::Colour (kTeal).withAlpha (0.14f) : juce::Colour (kCellDark));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? juce::Colour (kTeal) : juce::Colour (0xFF333948u));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    const float dotY = r.getCentreY() - 3.5f;
    g.setColour (on ? juce::Colour (kTeal) : juce::Colour (0xFF475569u));
    g.fillEllipse (r.getX() + 7.0f, dotY, 7.0f, 7.0f);

    g.setColour (on ? juce::Colour (kTextMain) : juce::Colour (kTextMuted));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (button.getButtonText(), r.withTrimmedLeft (18.0f).toNearestInt(), juce::Justification::centredLeft);
}

// ============================================================================
// MidiDragHandle
// ============================================================================
void UkeItAudioProcessorEditor::MidiDragHandle::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (kCellDark));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    g.setColour (juce::Colour (kGold));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 5.0f, 1.2f);
    g.setColour (juce::Colour (kGoldBright));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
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

// ============================================================================
// UkeItAudioProcessorEditor
// ============================================================================
UkeItAudioProcessorEditor::UkeItAudioProcessorEditor (UkeItAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), midiDragHandle (p)
{
    setLookAndFeel (&studioLnf);
    setSize (960, 600);
    setResizable (true, true);
    setResizeLimits (800, 500, 1440, 900);
    setWantsKeyboardFocus (true);

    auto& apvts = audioProcessor.getAPVTS();
    savedStateA = apvts.copyState();
    savedStateB = apvts.copyState();

    styleBox.addItemList ({ "String-Band", "Tahitian Bubble", "Slow 'Imene", "Island Reggae" }, 1);
    bodyBox.addItemList ({ "Koa Concert", "Kuki Tamanu 8-Str", "Resonator Banjo" }, 1);
    playModeBox.addItemList ({ "Strum Mode", "Solo Mode" }, 1);
    for (int c = 0; c <= 12; ++c)
        capoBox.addItem ("Capo " + juce::String (c), c + 1);

    scaleBox.addItemList ({ "85%", "100%", "125%" }, 1);
    scaleBox.setSelectedId (2, juce::dontSendNotification);
    scaleBox.onChange = [this]
    {
        const int id = scaleBox.getSelectedId();
        if (id == 1)      setSize (816, 510);
        else if (id == 2) setSize (960, 600);
        else if (id == 3) setSize (1200, 750);
    };

    prevPresetBtn.onClick = [this]
    {
        const int n = audioProcessor.getNumFactoryPresets();
        const int prev = (audioProcessor.getCurrentProgram() - 1 + n) % n;
        audioProcessor.setCurrentProgram (prev);
        refreshPresetLabel();
    };
    nextPresetBtn.onClick = [this]
    {
        const int n = audioProcessor.getNumFactoryPresets();
        const int next = (audioProcessor.getCurrentProgram() + 1) % n;
        audioProcessor.setCurrentProgram (next);
        refreshPresetLabel();
    };

    presetNameLabel.setJustificationType (juce::Justification::centred);
    presetNameLabel.setColour (juce::Label::textColourId, juce::Colour (kGoldBright));
    presetNameLabel.setColour (juce::Label::backgroundColourId, juce::Colour (kCellDark));
    presetNameLabel.setColour (juce::Label::outlineColourId, juce::Colour (kGold).withAlpha (0.35f));
    refreshPresetLabel();

    abBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (kGoldBright));
    abBtn.onClick = [this] { toggleABState(); };

    resetGrooveBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (kTextMuted));
    resetGrooveBtn.onClick = [this]
    {
        audioProcessor.resetGroovePattern();
        repaint (stepStripBounds);
    };

    loadWavBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (kGoldBright));
    loadWavBtn.onClick = [this] { openWavFileChooser(); };

    clearWavBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (kTextMuted));
    clearWavBtn.onClick = [this]
    {
        audioProcessor.clearCustomSample();
        repaint (statusBarBounds);
    };

    midiLearnBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (kTeal));
    midiLearnBtn.onClick = [this] { cycleMidiLearnTarget(); };

    for (auto* c : std::initializer_list<juce::Component*> {
             &styleBox, &bodyBox, &playModeBox, &capoBox, &scaleBox,
             &prevPresetBtn, &presetNameLabel, &nextPresetBtn, &abBtn,
             &strumEnabledBtn, &highABtn, &brakeBtn, &resetGrooveBtn,
             &loadWavBtn, &clearWavBtn, &midiLearnBtn, &midiDragHandle })
        addAndMakeVisible (*c);

    styleAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_style", styleBox);
    bodyAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_body_type", bodyBox);
    playModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_play_mode", playModeBox);
    capoAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "ukeit_capo", capoBox);
    strumAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "ukeit_strum_enabled", strumEnabledBtn);
    highAAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "ukeit_high_a", highABtn);
    brakeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "ukeit_ending_brake", brakeBtn);

    static constexpr std::array<const char*, 6> kParamIds = {
        "ukeit_body_res", "ukeit_strum_speed", "ukeit_mono_snap",
        "ukeit_bubble_gate", "ukeit_island_verb", "ukeit_master_out"
    };
    static constexpr std::array<const char*, 6> kTitles = {
        "BODY RES", "STRUM SPEED", "MONOFILAMENT", "BUBBLE GATE", "ISLAND VERB", "MASTER OUT"
    };
    static constexpr std::array<const char*, 6> kSubs = {
        "Resonator Mix", "Sweep Velocity", "Snap Saturation", "Mute Decay", "Reverb Mix", "Output Trim"
    };
    static constexpr std::array<const char*, 6> kSuffixes = {
        "%", " ms", "%", "%", "%", " dB"
    };

    for (size_t i = 0; i < 6; ++i)
    {
        configureKnob (knobs[i], knobTitles[i], knobSubs[i], kTitles[i], kSubs[i], kSuffixes[i]);
        knobAtts[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, kParamIds[i], knobs[i]);
    }

    static constexpr std::array<const char*, 8> kPadLabels = {
        "C\n(0 0 0 3)", "G\n(0 2 3 2)", "Am\n(2 0 0 0)", "F\n(2 0 1 0)",
        "D\n(2 2 2 0)", "Em\n(0 4 3 2)", "Dm\n(2 2 1 0)", "G7\n(0 2 1 2)"
    };
    for (size_t i = 0; i < 8; ++i)
    {
        auto& btn = chordPads[i];
        btn.setButtonText (kPadLabels[i]);
        btn.setColour (juce::TextButton::buttonColourId, juce::Colour (kCellDark));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colour (kGoldBright));
        btn.onClick = [this, idx = static_cast<int> (i)]
        {
            const bool upstroke = juce::ModifierKeys::getCurrentModifiers().isShiftDown();
            audioProcessor.triggerUiChordAudition (idx, upstroke);
            for (int p = 0; p < 8; ++p)
                chordPads[static_cast<size_t> (p)].setColour (
                    juce::TextButton::buttonColourId,
                    juce::Colour (p == idx ? 0xFF28303Fu : kCellDark));
            repaint();
        };
        addAndMakeVisible (btn);
    }

    startTimerHz (30);
}

UkeItAudioProcessorEditor::~UkeItAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void UkeItAudioProcessorEditor::configureKnob (juce::Slider& slider, juce::Label& titleLabel, juce::Label& subLabel,
                                               const juce::String& title, const juce::String& subtitle, const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setTextValueSuffix (suffix);
    addAndMakeVisible (slider);

    titleLabel.setText (title, juce::dontSendNotification);
    titleLabel.setJustificationType (juce::Justification::centred);
    titleLabel.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colour (kTextMain));
    addAndMakeVisible (titleLabel);

    subLabel.setText (subtitle, juce::dontSendNotification);
    subLabel.setJustificationType (juce::Justification::centred);
    subLabel.setFont (juce::FontOptions (10.5f));
    subLabel.setColour (juce::Label::textColourId, juce::Colour (kTextMuted));
    addAndMakeVisible (subLabel);
}

void UkeItAudioProcessorEditor::refreshPresetLabel()
{
    presetNameLabel.setText (audioProcessor.getProgramName (audioProcessor.getCurrentProgram()), juce::dontSendNotification);
}

void UkeItAudioProcessorEditor::toggleABState()
{
    auto& apvts = audioProcessor.getAPVTS();
    if (! usingSlotB)
    {
        savedStateA = apvts.copyState();
        if (savedStateB.isValid())
            apvts.replaceState (savedStateB);
        usingSlotB = true;
        abBtn.setButtonText ("B / a");
    }
    else
    {
        savedStateB = apvts.copyState();
        if (savedStateA.isValid())
            apvts.replaceState (savedStateA);
        usingSlotB = false;
        abBtn.setButtonText ("A / b");
    }
}

void UkeItAudioProcessorEditor::cycleMidiLearnTarget()
{
    // Cycles target slot: 1 (Speed) -> 3 (Body) -> 4 (Verb) -> 2 (Gain)
    const int cur = audioProcessor.getMidiLearnTarget();
    int nextTarget = 1;
    const int lastCc = audioProcessor.getLastLearnedCc();
    if (cur < 0)
    {
        nextTarget = (lastCc >= 0 && audioProcessor.getCcAssignedTarget (lastCc) > 0)
                     ? audioProcessor.getCcAssignedTarget (lastCc) : 1;
    }
    else if (cur == 1) nextTarget = 3;
    else if (cur == 3) nextTarget = 4;
    else if (cur == 4) nextTarget = 2;
    else               nextTarget = 1;

    audioProcessor.setMidiLearnTarget (nextTarget);
    const char* name = (nextTarget == 1) ? "LEARN: SPEED" : ((nextTarget == 3) ? "LEARN: BODY" : ((nextTarget == 4) ? "LEARN: VERB" : "LEARN: GAIN"));
    midiLearnBtn.setButtonText (name);
}

void UkeItAudioProcessorEditor::openWavFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Select Ukulele Pluck WAV Sample", juce::File {}, "*.wav;*.aiff;*.flac");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile())
                                  {
                                      audioProcessor.loadCustomSampleFromFile (f);
                                      repaint (statusBarBounds);
                                  }
                              });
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
    const uint8_t act    = t.stringActivityMask.load (std::memory_order_relaxed);
    const int step       = t.currentStep.load (std::memory_order_relaxed);
    const int root       = t.activeRoot.load (std::memory_order_relaxed);
    const bool minor     = t.activeMinor.load (std::memory_order_relaxed);
    const uint8_t stroke = t.lastStroke.load (std::memory_order_relaxed);
    const double bpm     = t.currentBpm.load (std::memory_order_relaxed);
    const bool sync      = t.hostSyncActive.load (std::memory_order_relaxed);
    const float pL       = t.peakOutL.load (std::memory_order_relaxed);
    const float pR       = t.peakOutR.load (std::memory_order_relaxed);

    bool fretDirty = (frets != cachedFrets || act != cachedActivity);
    cachedFrets = frets;
    cachedActivity = act;

    for (size_t s = 0; s < 4; ++s)
    {
        if ((act & (1u << s)) != 0)
        {
            stringGlow[s] = 1.0f;
            fretDirty = true;
        }
        else if (stringGlow[s] > 0.01f)
        {
            stringGlow[s] *= 0.82f;
            fretDirty = true;
        }
        else
        {
            stringGlow[s] = 0.0f;
        }
    }
    if (fretDirty)
        repaint (fretboardBounds);

    if (step != cachedStep)
    {
        cachedStep = step;
        stepPulse = 1.0f;
        repaint (stepStripBounds);
    }
    else if (stepPulse > 0.01f)
    {
        stepPulse *= 0.84f;
        repaint (stepStripBounds);
    }

    if (root != cachedRoot || minor != cachedMinor || stroke != cachedStroke || std::abs (bpm - cachedBpm) > 0.2 || sync != cachedHostSync)
    {
        cachedRoot = root;
        cachedMinor = minor;
        cachedStroke = stroke;
        cachedBpm = bpm;
        cachedHostSync = sync;
        repaint (statusBarBounds);
    }

    if (audioProcessor.getMidiLearnTarget() < 0 && audioProcessor.getLastLearnedCc() >= 0)
    {
        const int cc = audioProcessor.getLastLearnedCc();
        const int slot = audioProcessor.getCcAssignedTarget (cc);
        const char* sName = (slot == 1) ? "SPD" : ((slot == 3) ? "BDY" : ((slot == 4) ? "VRB" : "OUT"));
        midiLearnBtn.setButtonText ("CC" + juce::String (cc) + "->" + sName);
    }

    cachedPeakL = juce::jmax (pL, cachedPeakL * 0.85f);
    cachedPeakR = juce::jmax (pR, cachedPeakR * 0.85f);
    repaint (meterBounds);
}

void UkeItAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (kBgDark));

    // Tier 1: Header Bar
    auto header = getLocalBounds().removeFromTop (84);
    g.setColour (juce::Colour (kHeaderBg));
    g.fillRect (header);
    g.setColour (juce::Colour (kGold).withAlpha (0.35f));
    g.drawHorizontalLine (header.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

    g.setColour (juce::Colour (kGoldBright));
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("UkeIt", 16, 8, 120, 32, juce::Justification::centredLeft);

    g.setColour (juce::Colour (kTextMuted));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("COOK ISLANDS UKULELE STUDIO", 16, 40, 190, 14, juce::Justification::centredLeft);
    g.setColour (juce::Colour (kGold));
    g.drawText ("KAVEA MUSIK", 16, 54, 140, 14, juce::Justification::centredLeft);

    // Segmented L/R Peak Meter
    auto drawSegMeter = [&g] (juce::Rectangle<int> row, float level)
    {
        constexpr int kSegs = 12;
        const float segW = static_cast<float> (row.getWidth()) / static_cast<float> (kSegs);
        const int lit = static_cast<int> (std::round (juce::jlimit (0.0f, 1.0f, level) * kSegs));
        for (int s = 0; s < kSegs; ++s)
        {
            auto seg = juce::Rectangle<float> (row.getX() + s * segW + 1.0f, static_cast<float> (row.getY() + 1),
                                               segW - 2.0f, static_cast<float> (row.getHeight() - 2));
            juce::Colour col (0xFF232732u);
            if (s < lit)
                col = (s >= 10) ? juce::Colour (0xFFEF4444u) : ((s >= 8) ? juce::Colour (kGoldBright) : juce::Colour (kTeal));
            g.setColour (col);
            g.fillRoundedRectangle (seg, 1.5f);
        }
    };
    auto meterL = meterBounds.withHeight (meterBounds.getHeight() / 2 - 2);
    auto meterR = meterBounds.withTop (meterL.getBottom() + 4);
    drawSegMeter (meterL, cachedPeakL);
    drawSegMeter (meterR, cachedPeakR);

    // Section Labels
    g.setColour (juce::Colour (kGold));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("LIVE FRETBOARD (G4 - C4 - E4 - A4)", fretboardBounds.getX(), fretboardBounds.getY() - 18, 280, 16, juce::Justification::centredLeft);
    g.drawText ("16-STEP GROOVE SEQUENCER  —  CLICK STEP TO EDIT (D / U / R / X / B / .)", stepStripBounds.getX(), stepStripBounds.getY() - 18, 520, 16, juce::Justification::centredLeft);

    // Tier 2: 12-Fret Woodgrain Fretboard with subtle grain lines & animated string vibration
    juce::ColourGradient woodGrad (juce::Colour (0xFF4E2D19u), 0.0f, static_cast<float> (fretboardBounds.getY()),
                                   juce::Colour (0xFF25140Au), 0.0f, static_cast<float> (fretboardBounds.getBottom()), false);
    g.setGradientFill (woodGrad);
    g.fillRoundedRectangle (fretboardBounds.toFloat(), 8.0f);

    g.setColour (juce::Colour (0xFF1A0D06u).withAlpha (0.35f));
    for (int line = 1; line < 7; ++line)
    {
        const float gy = fretboardBounds.getY() + line * (fretboardBounds.getHeight() / 7.0f);
        g.drawHorizontalLine (static_cast<int> (gy), static_cast<float> (fretboardBounds.getX() + 6),
                              static_cast<float> (fretboardBounds.getRight() - 6));
    }

    g.setColour (juce::Colour (kGold).withAlpha (0.55f));
    g.drawRoundedRectangle (fretboardBounds.toFloat(), 8.0f, 1.4f);

    constexpr int numFrets = 12;
    const float startX = static_cast<float> (fretboardBounds.getX() + 34);
    const float fretW  = static_cast<float> (fretboardBounds.getWidth() - 48) / static_cast<float> (numFrets);

    for (int inlay : { 5, 7, 10 })
    {
        const float ix = startX + (static_cast<float> (inlay) - 0.5f) * fretW;
        const float iy = static_cast<float> (fretboardBounds.getCentreY());
        g.setColour (juce::Colour (kTeal).withAlpha (0.45f));
        g.fillEllipse (ix - 6.0f, iy - 6.0f, 12.0f, 12.0f);
    }

    for (int f = 0; f <= numFrets; ++f)
    {
        const float x = startX + f * fretW;
        g.setColour (f == 0 ? juce::Colour (kGoldBright) : juce::Colour (0x77CBD5E1u));
        g.drawLine (x, static_cast<float> (fretboardBounds.getY() + 8),
                    x, static_cast<float> (fretboardBounds.getBottom() - 8), f == 0 ? 3.5f : 1.3f);
        if (f > 0)
        {
            g.setColour (juce::Colour (kTextMuted));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (juce::String (f), static_cast<int> (x - fretW), fretboardBounds.getY() + 2,
                        static_cast<int> (fretW), 12, juce::Justification::centred);
        }
    }

    static constexpr std::array<const char*, 4> kStrNames = { "G4", "C4", "E4", "A4" };
    const float strTop = static_cast<float> (fretboardBounds.getY() + 24);
    const float strGap = static_cast<float> (fretboardBounds.getHeight() - 38) / 3.0f;

    for (int s = 0; s < 4; ++s)
    {
        const float glow = stringGlow[static_cast<size_t> (s)];
        const float y = strTop + s * strGap + std::sin (glow * 18.0f) * glow * 2.2f;
        const bool lit = glow > 0.05f;
        g.setColour (lit ? juce::Colour (kGoldBright).interpolatingWith (juce::Colour (0xFFDCE6F2u), 1.0f - glow)
                         : juce::Colour (0xFFDCE6F2u).withAlpha (0.80f));
        g.drawLine (startX, y, startX + numFrets * fretW, y, lit ? (1.5f + glow * 1.4f) : (s == 1 ? 1.8f : 1.3f));

        g.setColour (juce::Colour (kGold));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (kStrNames[static_cast<size_t> (s)], fretboardBounds.getX() + 4, static_cast<int> (y) - 7, 26, 14, juce::Justification::centred);

        const int fret = static_cast<int> ((cachedFrets >> (s * 8)) & 0xFFu);
        if (fret == 0)
        {
            g.setColour (juce::Colour (kGold));
            g.drawEllipse (startX - 11.0f, y - 5.0f, 10.0f, 10.0f, 1.5f);
        }
        else if (fret > 0 && fret <= numFrets)
        {
            const float dotX = startX + (static_cast<float> (fret) - 0.5f) * fretW;
            const auto dotCol = (s == 3 && fret == 5) ? juce::Colour (kTeal) : juce::Colour (kGoldBright);
            g.setColour (dotCol.withAlpha (0.20f + 0.25f * glow));
            g.fillEllipse (dotX - 11.0f, y - 11.0f, 22.0f, 22.0f);
            g.setColour (dotCol);
            g.fillEllipse (dotX - 6.5f, y - 6.5f, 13.0f, 13.0f);
        }
    }

    // Tier 3: 16-Step Sequencer Cells with smooth playhead pulse
    const float cellW = static_cast<float> (stepStripBounds.getWidth()) / 16.0f;
    for (int s = 0; s < 16; ++s)
    {
        auto cell = juce::Rectangle<float> (stepStripBounds.getX() + s * cellW + 2.0f,
                                            static_cast<float> (stepStripBounds.getY()),
                                            cellW - 4.0f,
                                            static_cast<float> (stepStripBounds.getHeight()));
        const bool active = (s == cachedStep);
        const float alphaBoost = active ? (0.18f + 0.18f * stepPulse) : 0.0f;
        g.setColour (active ? juce::Colour (kTeal).withAlpha (alphaBoost) : juce::Colour (kCellDark));
        g.fillRoundedRectangle (cell, 5.0f);
        g.setColour (active ? juce::Colour (kTeal) : juce::Colour (kGold).withAlpha (0.28f));
        g.drawRoundedRectangle (cell, 5.0f, active ? 1.8f : 1.0f);
        g.setColour (active ? juce::Colour (kTextMain) : juce::Colour (kGoldBright));
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (juce::String::charToString (audioProcessor.getGrooveStepChar (s)),
                    cell.toNearestInt(), juce::Justification::centred);
    }

    // Bottom Status Telemetry Bar with stroke badge
    g.setColour (juce::Colour (kHeaderBg));
    g.fillRect (statusBarBounds);
    g.setColour (juce::Colour (kGold).withAlpha (0.25f));
    g.drawHorizontalLine (statusBarBounds.getY(), 0.0f, static_cast<float> (getWidth()));

    static constexpr std::array<const char*, 12> kNoteNames = { "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B" };
    const juce::String chordStr = juce::String (kNoteNames[static_cast<size_t> (juce::jlimit (0, 11, cachedRoot))])
                                + (cachedMinor ? " MINOR" : " MAJOR");
    const char* strokeTag = (cachedStroke == 2) ? "UP" : ((cachedStroke == 3) ? "ROLL" : ((cachedStroke == 4) ? "CHUCK" : ((cachedStroke == 5) ? "BUBBLE" : "DOWN")));
    const juce::String leftStatus = "READY [" + juce::String (strokeTag) + "]  •  " + chordStr + "  •  " + audioProcessor.getCustomSampleLabel();
    const juce::String midStatus  = "TEMPO: " + juce::String (cachedBpm, 1) + " BPM  •  " + (cachedHostSync ? "DAW SYNC" : "INTERNAL CLOCK");
    const juce::String rightStatus = "KAVEA MUSIK  •  VST3 / STANDALONE  •  v1.0.0";

    g.setColour (juce::Colour (kTextMuted));
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    auto sb = statusBarBounds.reduced (14, 0);
    g.drawText (leftStatus,  sb, juce::Justification::centredLeft);
    g.drawText (midStatus,   sb, juce::Justification::centred);
    g.drawText (rightStatus, sb, juce::Justification::centredRight);
}

void UkeItAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    statusBarBounds = area.removeFromBottom (26);

    auto header = area.removeFromTop (84).reduced (12, 6);
    header.removeFromLeft (195);
    meterBounds = header.removeFromRight (110).reduced (4, 16);

    auto headerRow1 = header.removeFromTop (32);
    styleBox.setBounds (headerRow1.removeFromLeft (126).reduced (2));
    bodyBox.setBounds (headerRow1.removeFromLeft (138).reduced (2));
    prevPresetBtn.setBounds (headerRow1.removeFromLeft (26).reduced (2));
    abBtn.setBounds (headerRow1.removeFromRight (46).reduced (2));
    nextPresetBtn.setBounds (headerRow1.removeFromRight (26).reduced (2));
    presetNameLabel.setBounds (headerRow1.reduced (2));

    auto headerRow2 = header.removeFromTop (32);
    strumEnabledBtn.setBounds (headerRow2.removeFromLeft (108).reduced (2));
    highABtn.setBounds (headerRow2.removeFromLeft (94).reduced (2));
    brakeBtn.setBounds (headerRow2.removeFromLeft (104).reduced (2));
    resetGrooveBtn.setBounds (headerRow2.removeFromLeft (96).reduced (2));
    playModeBox.setBounds (headerRow2.removeFromLeft (94).reduced (2));
    capoBox.setBounds (headerRow2.removeFromLeft (74).reduced (2));
    scaleBox.setBounds (headerRow2.removeFromRight (64).reduced (2));
    clearWavBtn.setBounds (headerRow2.removeFromRight (54).reduced (2));
    loadWavBtn.setBounds (headerRow2.removeFromRight (56).reduced (2));

    area.reduce (14, 6);

    area.removeFromTop (18);
    fretboardBounds = area.removeFromTop (132);

    area.removeFromTop (24);
    auto stepRow = area.removeFromTop (34);
    midiDragHandle.setBounds (stepRow.removeFromRight (88).reduced (2, 0));
    stepRow.removeFromRight (6);
    stepStripBounds = stepRow;

    area.removeFromTop (12);
    auto knobRow = area.removeFromTop (124);
    const int knobW = knobRow.getWidth() / 6;
    for (size_t i = 0; i < 6; ++i)
    {
        auto cell = knobRow.removeFromLeft (knobW).reduced (4, 0);
        knobSubs[i].setBounds (cell.removeFromBottom (16));
        knobTitles[i].setBounds (cell.removeFromBottom (16));
        knobs[i].setBounds (cell);
    }

    area.removeFromTop (10);
    auto padRow = area.removeFromTop (64);
    midiLearnBtn.setBounds (padRow.removeFromRight (108).reduced (4));
    const int padW = padRow.getWidth() / 8;
    for (size_t i = 0; i < 8; ++i)
        chordPads[i].setBounds (padRow.removeFromLeft (padW).reduced (3));
}
