#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>

class UkeItStudioLookAndFeel : public juce::LookAndFeel_V4
{
public:
    UkeItStudioLookAndFeel();

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class UkeItAudioProcessorEditor : public juce::AudioProcessorEditor,
                                  private juce::Timer
{
public:
    explicit UkeItAudioProcessorEditor (UkeItAudioProcessor&);
    ~UkeItAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    struct MidiDragHandle : public juce::Component
    {
        explicit MidiDragHandle (UkeItAudioProcessor& p) : proc (p) {}
        void paint (juce::Graphics& g) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }
        UkeItAudioProcessor& proc;
        bool dragStarted = false;
    };

    void timerCallback() override;
    void configureKnob (juce::Slider& slider, juce::Label& titleLabel, juce::Label& subLabel,
                        const juce::String& title, const juce::String& subtitle, const juce::String& suffix);
    void refreshPresetLabel();
    void toggleABState();
    void openWavFileChooser();
    void cycleMidiLearnTarget();

    UkeItAudioProcessor& audioProcessor;
    UkeItStudioLookAndFeel studioLnf;

    // Header & Preset Bar
    juce::ComboBox styleBox;
    juce::ComboBox bodyBox;
    juce::ComboBox playModeBox;
    juce::ComboBox capoBox;
    juce::ComboBox scaleBox;
    juce::TextButton prevPresetBtn { "<" };
    juce::Label presetNameLabel;
    juce::TextButton nextPresetBtn { ">" };
    juce::TextButton abBtn { "A/B" };

    // Performance Toggles, Groove Reset, Hybrid WAV & MIDI Learn
    juce::ToggleButton strumEnabledBtn { "STRUM ENGINE" };
    juce::ToggleButton highABtn { "HIGH-A 5TH" };
    juce::ToggleButton brakeBtn { "ENDING BRAKE" };
    juce::TextButton resetGrooveBtn { "RESET GROOVE" };
    juce::TextButton loadWavBtn { "+ WAV" };
    juce::TextButton clearWavBtn { "SYNTH" };
    juce::TextButton midiLearnBtn { "LEARN: SPEED" };
    MidiDragHandle midiDragHandle;

    // 6 Rotary Macro Knobs
    std::array<juce::Slider, 6> knobs;
    std::array<juce::Label, 6> knobTitles;
    std::array<juce::Label, 6> knobSubs;

    // 8 Quick Chord Pads
    std::array<juce::TextButton, 8> chordPads;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> bodyAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> playModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> capoAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> strumAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> highAAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> brakeAtt;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> knobAtts;

    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::ValueTree savedStateA;
    juce::ValueTree savedStateB;
    bool usingSlotB = false;

    // Layout Regions
    juce::Rectangle<int> meterBounds;
    juce::Rectangle<int> fretboardBounds;
    juce::Rectangle<int> stepStripBounds;
    juce::Rectangle<int> statusBarBounds;

    // Cached Telemetry & Animation Decay
    uint32_t cachedFrets = 0x03000000u;
    uint8_t cachedActivity = 0;
    std::array<float, 4> stringGlow { 0.0f, 0.0f, 0.0f, 0.0f };
    int cachedStep = 0;
    float stepPulse = 0.0f;
    int cachedRoot = 0;
    bool cachedMinor = false;
    uint8_t cachedStroke = 1;
    double cachedBpm = 124.0;
    bool cachedHostSync = false;
    float cachedPeakL = 0.0f;
    float cachedPeakR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UkeItAudioProcessorEditor)
};
