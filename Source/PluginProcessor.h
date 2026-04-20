#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DrumKit.h"
#include "PatternGenerator.h"

namespace OctoDrums
{
    // Simple polyphonic voice for one-shot samples. Pitch = 1.0 = natural rate.
    // Owns a shared_ptr to the sample so the data stays alive even if the
    // kit is reloaded while the voice is still playing.
    struct SampleVoice
    {
        std::shared_ptr<const DrumSample> sample;
        double position = 0.0;
        double rate = 1.0;
        float  velocity = 1.0f;
        bool   active = false;

        void start(std::shared_ptr<const DrumSample> s, double hostSR, float vel)
        {
            sample = std::move(s);
            position = 0.0;
            double sr = sample ? sample->sourceSampleRate : 0.0;
            rate = sr > 0.0 ? sr / hostSR : 1.0;
            velocity = vel;
            active = (sample != nullptr);
        }
        void render(juce::AudioBuffer<float>& out, int startSample, int numSamples);
    };
}

class OctoDrumsProcessor : public juce::AudioProcessor
{
public:
    OctoDrumsProcessor();
    ~OctoDrumsProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OctoDrums"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ==== Public API for the editor =========================================
    juce::AudioProcessorValueTreeState apvts;

    OctoDrums::DrumKit& getKit() { return kit; }
    const OctoDrums::Pattern& getPattern() const { return currentPattern; }
    int getCurrentStep() const { return displayStep.load(); }

    void loadKitFromFolder(const juce::File& folder);
    void regenerateAll();
    void regenerateTrack(OctoDrums::DrumType type);
    void regenerateFillOnly();

    // For UI step-edit: toggle a step manually
    void setStepVelocity(OctoDrums::DrumType type, int step, float v);

private:
    OctoDrums::GenParams makeGenParams() const;
    void triggerDrum(OctoDrums::DrumType type, float velocity);
    void advanceTransport(const juce::AudioPlayHead::PositionInfo& pos, int numSamples);
    void processStep(int step);

    OctoDrums::DrumKit kit;
    OctoDrums::PatternGenerator generator;
    OctoDrums::Pattern currentPattern;

    static constexpr int MAX_VOICES = 16;
    std::array<OctoDrums::SampleVoice, MAX_VOICES> voices{};

    double hostSampleRate = 44100.0;
    double lastPpqPosition = -1.0;
    int    lastStepPlayed = -1;
    double internalPpq = 0.0;   // fallback clock when host isn't playing
    std::atomic<int> displayStep { -1 };

    juce::CriticalSection patternLock;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OctoDrumsProcessor)
};
