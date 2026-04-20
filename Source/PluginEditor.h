#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// A small row widget: "Kick   [<] 808_kick   [>]   [Regen]   [step grid...]"
class TrackRow : public juce::Component
{
public:
    TrackRow(OctoDrumsProcessor& p, OctoDrums::DrumType type);
    void paint(juce::Graphics&) override;
    void resized() override;

    void refreshSampleLabel();

private:
    OctoDrumsProcessor& proc;
    OctoDrums::DrumType type;

    juce::Label  titleLabel;
    juce::Label  sampleLabel;
    juce::TextButton prevBtn { "<" };
    juce::TextButton nextBtn { ">" };
    juce::TextButton regenBtn { "Regen" };

    // step grid
    juce::Rectangle<int> gridArea;

    void mouseDown(const juce::MouseEvent& e) override;
};

class OctoDrumsEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit OctoDrumsEditor(OctoDrumsProcessor&);
    ~OctoDrumsEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    OctoDrumsProcessor& proc;

    juce::Label title;
    juce::Label kitLabel;
    juce::TextButton loadKitBtn { "Load Kit..." };
    juce::TextButton regenAllBtn { "Regenerate All" };
    juce::TextButton regenFillBtn { "New Fill" };
    juce::ToggleButton playToggle { "Play" };

    juce::Slider swing, density, complexity, ghost, humanize, fill, gain, bpm;
    juce::Label  swingL, densityL, complexityL, ghostL, humanizeL, fillL, gainL, bpmL;
    juce::ComboBox barsBox;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SA> swingAtt, densityAtt, complexityAtt, ghostAtt, humanizeAtt, fillAtt, gainAtt, bpmAtt;
    std::unique_ptr<BA> playAtt;
    std::unique_ptr<CA> barsAtt;

    std::unique_ptr<juce::FileChooser> chooser;

    std::array<std::unique_ptr<TrackRow>, (size_t)OctoDrums::DrumType::NumTypes> trackRows;

    void setupKnob(juce::Slider& s, juce::Label& l, const juce::String& name);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OctoDrumsEditor)
};
