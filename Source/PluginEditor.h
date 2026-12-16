#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>

class AutoStemFixProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::AudioProcessorValueTreeState::Listener,
                                   private juce::Timer
{
public:
    explicit AutoStemFixProcessorEditor (AutoStemFixProcessor&);
    ~AutoStemFixProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void timerCallback() override;

    void selectStemMode (int index);
    void refreshModeHighlight();
    void setParameterFloat (const juce::String& paramId, float plainValue);
    void applyAISettings (const AIRecommendedSettings& settings);

    void onAIAutoListenClicked();
    void onApplyAIPromptClicked();
    void applyLocalBilingualPrompt (const juce::String& prompt);
    void launchAsyncGeminiRequest (const juce::String& prompt, const juce::String& apiKey);

    AutoStemFixProcessor& audioProcessor;

    std::array<juce::TextButton, 6> modeButtons;
    const std::array<juce::String, 6> modeNames { "VOCAL", "DRUMS", "BASS", "GUITAR", "PIANO", "OTHER" };

    juce::ToggleButton lockStemButton { "LOCK STEM" };
    juce::ToggleButton limiterButton  { "SAFE LIMIT" };
    juce::ToggleButton bypassButton   { "BYPASS" };

    juce::TextButton aiListenButton { "AI AUTO-SET (10s)" };
    juce::TextEditor aiPromptBox;
    juce::TextEditor geminiKeyBox;
    juce::TextButton aiPromptApplyButton { "APPLY AI" };

    juce::Label statusLabel;

    static constexpr int kNumKnobs = 10;
    std::array<juce::Slider, kNumKnobs> sliders;
    std::array<juce::Label, kNumKnobs>  labels;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::array<std::unique_ptr<SliderAttachment>, kNumKnobs> sliderAttachments;
    std::unique_ptr<ButtonAttachment> lockStemAttachment;
    std::unique_ptr<ButtonAttachment> limiterAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    int lastObservedSamples = -1;
    int stalledTicks = 0;
    std::atomic<bool> geminiRequestInFlight { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoStemFixProcessorEditor)
};
