#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include "DrumKit.h"

namespace OctoDrums
{
    // 16 steps per bar (16th notes). A pattern spans `numBars` bars.
    // For each step, we store velocity (0..1) — 0 means silent.
    static constexpr int STEPS_PER_BAR = 16;
    static constexpr int MAX_BARS = 4;
    static constexpr int MAX_STEPS = STEPS_PER_BAR * MAX_BARS;

    struct Pattern
    {
        int numBars = 2;
        std::array<std::array<float, MAX_STEPS>, (size_t)DrumType::NumTypes> velocities{};
        float swing = 0.56f;
        float humanize = 0.02f;
        bool lastBarIsFill = false;

        int totalSteps() const { return numBars * STEPS_PER_BAR; }

        float getVel(DrumType d, int step) const
        {
            if (step < 0 || step >= totalSteps()) return 0.0f;
            return velocities[(int)d][(size_t)step];
        }
        void setVel(DrumType d, int step, float v)
        {
            if (step < 0 || step >= totalSteps()) return;
            velocities[(int)d][(size_t)step] = juce::jlimit(0.0f, 1.0f, v);
        }
        void clearTrack(DrumType d)
        {
            velocities[(int)d].fill(0.0f);
        }
        void clear()
        {
            for (auto& row : velocities) row.fill(0.0f);
            lastBarIsFill = false;
        }
    };

    struct GenParams
    {
        float swing      = 0.56f;  // 0.5 = straight, 0.66 = triplet swing
        float density    = 0.5f;   // affects hat subdivision + ghost probability
        float complexity = 0.5f;   // kick variations / off-beat accents
        float ghost      = 0.4f;   // ghost snare probability
        float humanize   = 0.15f;  // timing + velocity jitter
        float fillAmount = 0.5f;   // chance/intensity of fill on last bar
        int   numBars    = 2;      // 1,2,4
        juce::int64 seed = 0;      // 0 = random each call
    };

    class PatternGenerator
    {
    public:
        PatternGenerator();

        // Generate a brand-new full pattern.
        Pattern generate(const GenParams& params);

        // Regenerate ONE track (kick/snare/hat/openhat/perc) inside an existing
        // pattern, leaving the other tracks untouched.
        void regenerateTrack(Pattern& pattern, DrumType type, const GenParams& params);

        // Regenerate only the fill on the last bar (keeps the main groove).
        void regenerateFillOnly(Pattern& pattern, const GenParams& params);

        // Produce a standalone fill/roll of N steps on a given drum.
        // Useful for drops triggered by a MIDI key.
        Pattern generateFill(const GenParams& params, int steps, DrumType target);

    private:
        juce::Random rng;
        void seedFrom(const GenParams& params);

        void placeKicks(Pattern& p, const GenParams& params);
        void placeSnares(Pattern& p, const GenParams& params);
        void placeClosedHats(Pattern& p, const GenParams& params);
        void placeOpenHats(Pattern& p, const GenParams& params);
        void placePerc(Pattern& p, const GenParams& params);
        void placeFill(Pattern& p, const GenParams& params);
    };
}
