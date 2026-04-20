#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace OctoDrums
{
    void SampleVoice::render(juce::AudioBuffer<float>& out, int startSample, int numSamples)
    {
        if (! active || sample == nullptr) return;
        const auto& buf = sample->buffer;
        if (buf.getNumSamples() <= 0) { active = false; sample.reset(); return; }
        const int srcChans = buf.getNumChannels();
        const int srcLen = buf.getNumSamples();
        if (srcLen <= 0) { active = false; return; }

        const int outChans = out.getNumChannels();

        for (int i = 0; i < numSamples && active; ++i)
        {
            int idx = (int)position;
            if (idx >= srcLen - 1) { active = false; sample.reset(); break; }

            float frac = (float)(position - (double)idx);

            for (int c = 0; c < outChans; ++c)
            {
                int srcC = juce::jmin(c, srcChans - 1);
                const float* src = buf.getReadPointer(srcC);
                float s0 = src[idx];
                float s1 = src[idx + 1];
                float s  = s0 + (s1 - s0) * frac;
                out.addSample(c, startSample + i, s * velocity);
            }

            position += rate;
        }
    }
}

using namespace OctoDrums;

juce::AudioProcessorValueTreeState::ParameterLayout OctoDrumsProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using I = juce::AudioParameterInt;
    using B = juce::AudioParameterBool;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<P>(juce::ParameterID{"swing",      1}, "Swing",      juce::NormalisableRange<float>(0.5f, 0.75f), 0.56f));
    params.push_back(std::make_unique<P>(juce::ParameterID{"density",    1}, "Density",    0.0f, 1.0f, 0.5f));
    params.push_back(std::make_unique<P>(juce::ParameterID{"complexity", 1}, "Complexity", 0.0f, 1.0f, 0.5f));
    params.push_back(std::make_unique<P>(juce::ParameterID{"ghost",      1}, "Ghost",      0.0f, 1.0f, 0.4f));
    params.push_back(std::make_unique<P>(juce::ParameterID{"humanize",   1}, "Humanize",   0.0f, 1.0f, 0.15f));
    params.push_back(std::make_unique<P>(juce::ParameterID{"fill",       1}, "Fill",       0.0f, 1.0f, 0.5f));
    params.push_back(std::make_unique<I>(juce::ParameterID{"bars",       1}, "Bars",       1, 4, 2));
    params.push_back(std::make_unique<P>(juce::ParameterID{"gain",       1}, "Gain",       0.0f, 2.0f, 1.0f));
    params.push_back(std::make_unique<P>(juce::ParameterID{"bpm",        1}, "BPM",        juce::NormalisableRange<float>(50.0f, 180.0f, 0.1f), 90.0f));
    params.push_back(std::make_unique<B>(juce::ParameterID{"running",    1}, "Play",       true));

    return { params.begin(), params.end() };
}

OctoDrumsProcessor::OctoDrumsProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "OctoDrums", createLayout())
{
    currentPattern.numBars = 2;
    // Seed an initial pattern so playback isn't silent before the user clicks Regenerate.
    regenerateAll();
}

bool OctoDrumsProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    return mainOut == juce::AudioChannelSet::stereo() || mainOut == juce::AudioChannelSet::mono();
}

void OctoDrumsProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    hostSampleRate = sampleRate;
    for (auto& v : voices) v = SampleVoice{};
    lastPpqPosition = -1.0;
    lastStepPlayed = -1;
}

GenParams OctoDrumsProcessor::makeGenParams() const
{
    GenParams g;
    g.swing      = apvts.getRawParameterValue("swing")->load();
    g.density    = apvts.getRawParameterValue("density")->load();
    g.complexity = apvts.getRawParameterValue("complexity")->load();
    g.ghost      = apvts.getRawParameterValue("ghost")->load();
    g.humanize   = apvts.getRawParameterValue("humanize")->load();
    g.fillAmount = apvts.getRawParameterValue("fill")->load();
    g.numBars    = (int)apvts.getRawParameterValue("bars")->load();
    g.seed       = 0;
    return g;
}

void OctoDrumsProcessor::regenerateAll()
{
    auto params = makeGenParams();
    auto newPat = generator.generate(params);
    const juce::ScopedLock sl(patternLock);
    currentPattern = newPat;
}

void OctoDrumsProcessor::regenerateTrack(DrumType type)
{
    auto params = makeGenParams();
    const juce::ScopedLock sl(patternLock);
    // Make sure pattern is sized to current params
    if (currentPattern.numBars != params.numBars)
        currentPattern.numBars = params.numBars;
    generator.regenerateTrack(currentPattern, type, params);
}

void OctoDrumsProcessor::regenerateFillOnly()
{
    auto params = makeGenParams();
    const juce::ScopedLock sl(patternLock);
    generator.regenerateFillOnly(currentPattern, params);
}

void OctoDrumsProcessor::setStepVelocity(DrumType type, int step, float v)
{
    const juce::ScopedLock sl(patternLock);
    currentPattern.setVel(type, step, v);
}

void OctoDrumsProcessor::loadKitFromFolder(const juce::File& folder)
{
    kit.loadFromFolder(folder);
}

void OctoDrumsProcessor::triggerDrum(DrumType type, float velocity)
{
    auto sample = kit.getActive(type);
    if (! sample || ! sample->isLoaded()) return;

    // find a free voice (or steal the oldest)
    int freeIdx = -1;
    for (int i = 0; i < MAX_VOICES; ++i)
    {
        if (! voices[(size_t)i].active) { freeIdx = i; break; }
    }
    if (freeIdx < 0) freeIdx = 0;
    voices[(size_t)freeIdx].start(std::move(sample), hostSampleRate, velocity);
}

void OctoDrumsProcessor::processStep(int step)
{
    const juce::ScopedLock sl(patternLock);
    for (int t = 0; t < (int)DrumType::NumTypes; ++t)
    {
        auto type = (DrumType)t;
        float v = currentPattern.getVel(type, step);
        if (v > 0.01f)
            triggerDrum(type, v);
    }
    displayStep.store(step);
}

void OctoDrumsProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChans = buffer.getNumChannels();
    buffer.clear();

    // ------- transport-driven step advancement ---------------------------
    bool running = apvts.getRawParameterValue("running")->load() > 0.5f;

    if (running)
    {
        // Try to sync to the host transport first (DAW playhead).
        bool hostDrove = false;
        if (auto* ph = getPlayHead())
        {
            if (auto posOpt = ph->getPosition())
            {
                const auto& pos = *posOpt;
                if (pos.getIsPlaying() && pos.getPpqPosition().hasValue())
                {
                    double ppq = *pos.getPpqPosition();
                    int totalSteps = currentPattern.totalSteps();
                    if (totalSteps <= 0) totalSteps = STEPS_PER_BAR;

                    // 1 bar = 4 quarter notes = 16 sixteenth-steps
                    double stepsPerQuarter = 4.0;
                    double currentStep = ppq * stepsPerQuarter;
                    int stepIdx = ((int)std::floor(currentStep)) % totalSteps;
                    if (stepIdx < 0) stepIdx += totalSteps;

                    if (stepIdx != lastStepPlayed)
                    {
                        processStep(stepIdx);
                        lastStepPlayed = stepIdx;
                    }
                    lastPpqPosition = ppq;
                    internalPpq = ppq;  // keep internal clock aligned
                    hostDrove = true;
                }
            }
        }

        // Fallback: no host transport (Standalone / host stopped). Drive our own clock.
        if (! hostDrove)
        {
            float bpm = apvts.getRawParameterValue("bpm")->load();
            double quartersPerSecond = bpm / 60.0;
            double ppqDelta = (double)numSamples / hostSampleRate * quartersPerSecond;
            internalPpq += ppqDelta;

            int totalSteps = currentPattern.totalSteps();
            if (totalSteps <= 0) totalSteps = STEPS_PER_BAR;

            double stepsPerQuarter = 4.0;
            double currentStep = internalPpq * stepsPerQuarter;
            int stepIdx = ((int)std::floor(currentStep)) % totalSteps;
            if (stepIdx < 0) stepIdx += totalSteps;

            if (stepIdx != lastStepPlayed)
            {
                processStep(stepIdx);
                lastStepPlayed = stepIdx;
            }
        }
    }
    else
    {
        lastStepPlayed = -1;
    }

    // ------- MIDI trigger: any note-on fires a drum (C2..G2) -------------
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn())
        {
            int note = msg.getNoteNumber();
            float v = msg.getFloatVelocity();
            DrumType t = DrumType::Kick;
            switch (note % 12)
            {
                case 0: t = DrumType::Kick; break;       // C
                case 2: t = DrumType::Snare; break;      // D
                case 4: t = DrumType::ClosedHat; break;  // E
                case 5: t = DrumType::OpenHat; break;    // F
                case 7: t = DrumType::Perc; break;       // G
                default: continue;
            }
            triggerDrum(t, v);
        }
    }
    midi.clear();

    // ------- render active voices ---------------------------------------
    for (auto& v : voices)
        v.render(buffer, 0, numSamples);

    // ------- master gain ------------------------------------------------
    float g = apvts.getRawParameterValue("gain")->load();
    for (int ch = 0; ch < numChans; ++ch)
        buffer.applyGain(ch, 0, numSamples, g);
}

juce::AudioProcessorEditor* OctoDrumsProcessor::createEditor()
{
    return new OctoDrumsEditor(*this);
}

void OctoDrumsProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void OctoDrumsProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

// This creates new instances of the plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OctoDrumsProcessor();
}
