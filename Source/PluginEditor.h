#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>

class UkeItAudioProcessorEditor : public juce::AudioProcessorEditor,
                                  private juce::Timer
{
public:
    explicit UkeItAudioProcessorEditor (UkeItAudioProcessor&);
    ~UkeItAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    void timerCallback() override;
    void configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& title, const juce::String& suffix);

    UkeItAudioProcessor& audioProcessor;

    juce::ComboBox styleBox;
    juce::ComboBox bodyBox;
    juce::ToggleButton strumEnabledBtn { "Strum Engine" };
    juce::ToggleButton highABtn { "High-A 5th" };
    juce::ToggleButton brakeBtn { "Ending Brake" };

    std::array<juce::Slider, 6> knobs;
    std::array<juce::Label, 6> knobLabels;
    std::array<juce::TextButton, 8> chordPads;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> bodyAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> strumAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> highAAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> brakeAtt;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> knobAtts;

    juce::Rectangle<int> fretboardBounds;
    juce::Rectangle<int> stepStripBounds;
    juce::Rectangle<int> meterBounds;

    uint32_t cachedFrets = 0x03000000u;
    int cachedStep = 0;
    float cachedPeakL = 0.0f;
    float cachedPeakR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UkeItAudioProcessorEditor)
};
