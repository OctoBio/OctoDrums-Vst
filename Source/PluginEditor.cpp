#include "PluginEditor.h"

using namespace OctoDrums;

// ============================================================================
// TrackRow
// ============================================================================
TrackRow::TrackRow(OctoDrumsProcessor& p, DrumType t) : proc(p), type(t)
{
    titleLabel.setText(toString(type), juce::dontSendNotification);
    titleLabel.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
    addAndMakeVisible(titleLabel);

    sampleLabel.setText("-", juce::dontSendNotification);
    sampleLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    sampleLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(sampleLabel);

    prevBtn.onClick = [this]
    {
        proc.getKit().cycleSelected(type, -1);
        refreshSampleLabel();
    };
    nextBtn.onClick = [this]
    {
        proc.getKit().cycleSelected(type, +1);
        refreshSampleLabel();
    };
    regenBtn.onClick = [this]
    {
        proc.regenerateTrack(type);
    };

    addAndMakeVisible(prevBtn);
    addAndMakeVisible(nextBtn);
    addAndMakeVisible(regenBtn);
}

void TrackRow::refreshSampleLabel()
{
    auto& kit = proc.getKit();
    int n = kit.getNumSamples(type);
    if (n == 0)
    {
        sampleLabel.setText("(none)", juce::dontSendNotification);
    }
    else
    {
        int idx = kit.getSelectedIndex(type);
        auto name = kit.getActiveName(type);
        if (name.isEmpty()) name = "?";
        sampleLabel.setText(juce::String(idx + 1) + "/" + juce::String(n) + "  " + name,
                            juce::dontSendNotification);
    }
}

void TrackRow::resized()
{
    auto r = getLocalBounds().reduced(2);
    titleLabel.setBounds(r.removeFromLeft(80));
    prevBtn.setBounds(r.removeFromLeft(24));
    sampleLabel.setBounds(r.removeFromLeft(180));
    nextBtn.setBounds(r.removeFromLeft(24));
    r.removeFromLeft(6);
    regenBtn.setBounds(r.removeFromLeft(60));
    r.removeFromLeft(6);
    gridArea = r;
}

void TrackRow::paint(juce::Graphics& g)
{
    // row background
    g.setColour(juce::Colour(0xff1e1e24));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.0f);

    // step grid
    auto& pat = proc.getPattern();
    int total = pat.totalSteps();
    if (total <= 0 || gridArea.isEmpty()) return;

    int currentStep = proc.getCurrentStep();

    float cellW = (float)gridArea.getWidth() / (float)total;
    float cellH = (float)gridArea.getHeight();
    float y = (float)gridArea.getY();

    for (int s = 0; s < total; ++s)
    {
        float x = gridArea.getX() + s * cellW;
        auto cell = juce::Rectangle<float>(x + 1, y + 1, cellW - 2, cellH - 2);

        bool bar4 = (s % 4 == 0);
        bool beat = (s % 16 == 0);

        float v = pat.getVel(type, s);

        juce::Colour base = beat ? juce::Colour(0xff2d2d3a)
                                 : (bar4 ? juce::Colour(0xff26262f) : juce::Colour(0xff222229));
        g.setColour(base);
        g.fillRect(cell);

        if (v > 0.01f)
        {
            // coloured per track
            juce::Colour c;
            switch (type)
            {
                case DrumType::Kick:      c = juce::Colour(0xffe24a4a); break;
                case DrumType::Snare:     c = juce::Colour(0xfff0b84a); break;
                case DrumType::ClosedHat: c = juce::Colour(0xff4ad7e2); break;
                case DrumType::OpenHat:   c = juce::Colour(0xff7a4ae2); break;
                case DrumType::Perc:      c = juce::Colour(0xff4ae27a); break;
                default:                  c = juce::Colours::white; break;
            }
            c = c.withAlpha(juce::jlimit(0.25f, 1.0f, v));
            g.setColour(c);
            g.fillRect(cell);
        }

        if (s == currentStep)
        {
            g.setColour(juce::Colours::white.withAlpha(0.7f));
            g.drawRect(cell, 1.5f);
        }
    }
}

void TrackRow::mouseDown(const juce::MouseEvent& e)
{
    if (! gridArea.contains(e.getPosition())) return;
    auto& pat = proc.getPattern();
    int total = pat.totalSteps();
    if (total <= 0) return;

    float cellW = (float)gridArea.getWidth() / (float)total;
    int step = (int)std::floor((e.x - gridArea.getX()) / cellW);
    step = juce::jlimit(0, total - 1, step);

    float cur = pat.getVel(type, step);
    proc.setStepVelocity(type, step, cur > 0.01f ? 0.0f : 0.8f);
    repaint();
}

// ============================================================================
// OctoDrumsEditor
// ============================================================================
OctoDrumsEditor::OctoDrumsEditor(OctoDrumsProcessor& p)
    : AudioProcessorEditor(&p), proc(p)
{
    setSize(960, 520);

    title.setText("OctoDrums — boom bap generator", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(18.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(title);

    kitLabel.setText("Kit: (none)", juce::dontSendNotification);
    kitLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(kitLabel);

    loadKitBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser>(
            "Choose a drum kit folder",
            juce::File::getSpecialLocation(juce::File::userHomeDirectory),
            "");
        chooser->launchAsync(juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc)
            {
                auto folder = fc.getResult();
                if (folder.isDirectory())
                {
                    proc.loadKitFromFolder(folder);
                    kitLabel.setText("Kit: " + proc.getKit().getKitName(),
                                     juce::dontSendNotification);
                    for (auto& row : trackRows)
                        if (row) row->refreshSampleLabel();
                }
            });
    };
    addAndMakeVisible(loadKitBtn);

    regenAllBtn.onClick  = [this] { proc.regenerateAll(); };
    regenFillBtn.onClick = [this] { proc.regenerateFillOnly(); };
    addAndMakeVisible(regenAllBtn);
    addAndMakeVisible(regenFillBtn);

    playToggle.setButtonText("Play (host synced)");
    addAndMakeVisible(playToggle);
    playAtt = std::make_unique<BA>(proc.apvts, "running", playToggle);

    // Knobs
    setupKnob(swing,      swingL,      "Swing");
    setupKnob(density,    densityL,    "Density");
    setupKnob(complexity, complexityL, "Complex");
    setupKnob(ghost,      ghostL,      "Ghost");
    setupKnob(humanize,   humanizeL,   "Humanize");
    setupKnob(fill,       fillL,       "Fill");
    setupKnob(gain,       gainL,       "Gain");
    setupKnob(bpm,        bpmL,        "BPM");

    swingAtt      = std::make_unique<SA>(proc.apvts, "swing",      swing);
    densityAtt    = std::make_unique<SA>(proc.apvts, "density",    density);
    complexityAtt = std::make_unique<SA>(proc.apvts, "complexity", complexity);
    ghostAtt      = std::make_unique<SA>(proc.apvts, "ghost",      ghost);
    humanizeAtt   = std::make_unique<SA>(proc.apvts, "humanize",   humanize);
    fillAtt       = std::make_unique<SA>(proc.apvts, "fill",       fill);
    gainAtt       = std::make_unique<SA>(proc.apvts, "gain",       gain);
    bpmAtt        = std::make_unique<SA>(proc.apvts, "bpm",        bpm);

    barsBox.addItem("1 bar",  1);
    barsBox.addItem("2 bars", 2);
    barsBox.addItem("3 bars", 3);
    barsBox.addItem("4 bars", 4);
    addAndMakeVisible(barsBox);
    barsAtt = std::make_unique<CA>(proc.apvts, "bars", barsBox);

    // Track rows
    for (int i = 0; i < (int)DrumType::NumTypes; ++i)
    {
        trackRows[(size_t)i] = std::make_unique<TrackRow>(proc, (DrumType)i);
        addAndMakeVisible(*trackRows[(size_t)i]);
        trackRows[(size_t)i]->refreshSampleLabel();
    }

    startTimerHz(30);
}

void OctoDrumsEditor::setupKnob(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 16);
    addAndMakeVisible(s);

    l.setText(name, juce::dontSendNotification);
    l.setJustificationType(juce::Justification::centred);
    l.setFont(juce::Font(juce::FontOptions(11.0f)));
    addAndMakeVisible(l);
}

void OctoDrumsEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff14141a));
    g.setColour(juce::Colour(0xff1a1a22));
    g.fillRect(0, 0, getWidth(), 40);
}

void OctoDrumsEditor::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop(40);
    title.setBounds(top.removeFromLeft(400).reduced(8));
    kitLabel.setBounds(top.removeFromLeft(300).reduced(8));
    loadKitBtn.setBounds(top.removeFromRight(100).reduced(6));

    auto controls = area.removeFromTop(100).reduced(8);
    auto knobArea = controls;

    int knobW = 72;
    auto place = [&](juce::Slider& s, juce::Label& l)
    {
        auto col = knobArea.removeFromLeft(knobW);
        l.setBounds(col.removeFromTop(16));
        s.setBounds(col);
    };
    place(swing,      swingL);
    place(density,    densityL);
    place(complexity, complexityL);
    place(ghost,      ghostL);
    place(humanize,   humanizeL);
    place(fill,       fillL);
    place(gain,       gainL);
    place(bpm,        bpmL);

    knobArea.removeFromLeft(10);
    auto rightCol = knobArea.removeFromLeft(180);
    barsBox.setBounds(rightCol.removeFromTop(26));
    rightCol.removeFromTop(4);
    playToggle.setBounds(rightCol.removeFromTop(26));
    rightCol.removeFromTop(4);
    regenAllBtn.setBounds(rightCol.removeFromTop(26));
    rightCol.removeFromTop(4);
    regenFillBtn.setBounds(rightCol.removeFromTop(26));

    area.removeFromTop(8);
    int rowH = 52;
    for (auto& row : trackRows)
    {
        if (row)
            row->setBounds(area.removeFromTop(rowH).reduced(8, 2));
    }
}

void OctoDrumsEditor::timerCallback()
{
    // Repaint rows so the playhead indicator follows the transport
    for (auto& row : trackRows)
        if (row) row->repaint();
}
