#include "PatternGenerator.h"

namespace OctoDrums
{
    PatternGenerator::PatternGenerator() = default;

    void PatternGenerator::seedFrom(const GenParams& params)
    {
        if (params.seed != 0)
            rng.setSeed(params.seed);
        else
            rng.setSeedRandomly();
    }

    static inline float jitter(juce::Random& rng, float amount)
    {
        return (rng.nextFloat() * 2.0f - 1.0f) * amount;
    }

    // ----- KICKS ---------------------------------------------------------
    // Boom bap kicks: strong on step 0 of each bar, plus a syncopated second
    // kick (commonly step 10, sometimes 6 or 11). Higher complexity adds more
    // variations, off-beat kicks, and the occasional ghost kick.
    void PatternGenerator::placeKicks(Pattern& p, const GenParams& params)
    {
        p.clearTrack(DrumType::Kick);
        const int bars = p.numBars;
        for (int bar = 0; bar < bars; ++bar)
        {
            const int base = bar * STEPS_PER_BAR;

            // Downbeat kick, always there
            p.setVel(DrumType::Kick, base + 0, 0.95f + jitter(rng, 0.05f));

            // Syncopated second kick — pick between common boom bap spots
            static const int candidates[] = { 10, 6, 11, 8, 14 };
            float probs[]                 = { 0.70f, 0.40f, 0.25f, 0.15f, 0.10f };

            for (size_t i = 0; i < std::size(candidates); ++i)
            {
                float pr = probs[i] * (0.5f + params.complexity);
                if (rng.nextFloat() < pr)
                {
                    float v = 0.75f + rng.nextFloat() * 0.2f;
                    p.setVel(DrumType::Kick, base + candidates[i], v);
                }
            }

            // Occasional ghost kick on any off step (very low vel)
            if (rng.nextFloat() < params.complexity * 0.25f)
            {
                int step = 1 + rng.nextInt(13);
                p.setVel(DrumType::Kick, base + step, 0.3f + rng.nextFloat() * 0.2f);
            }
        }
    }

    // ----- SNARES --------------------------------------------------------
    // Classic backbeat on 2 & 4 (steps 4 and 12). Ghost snares at low velocity
    // scattered on off-steps to get the Dilla/Premier feel.
    void PatternGenerator::placeSnares(Pattern& p, const GenParams& params)
    {
        p.clearTrack(DrumType::Snare);
        const int bars = p.numBars;
        for (int bar = 0; bar < bars; ++bar)
        {
            const int base = bar * STEPS_PER_BAR;
            p.setVel(DrumType::Snare, base + 4,  0.9f + jitter(rng, 0.08f));
            p.setVel(DrumType::Snare, base + 12, 0.92f + jitter(rng, 0.08f));

            // Ghost snares — avoid the main downbeat/backbeat slots
            static const int ghostSlots[] = { 3, 7, 11, 15, 2, 6, 10, 14 };
            for (int s : ghostSlots)
            {
                if (rng.nextFloat() < params.ghost * 0.35f)
                {
                    float v = 0.15f + rng.nextFloat() * 0.25f;
                    p.setVel(DrumType::Snare, base + s, v);
                }
            }
        }
    }

    // ----- CLOSED HATS ---------------------------------------------------
    // Density low  = 8ths on even steps
    // Density mid  = 16ths
    // Density high = 16ths + random 32nd flams
    // Velocity: accent on downbeats, softer off-beats (boom bap breath)
    void PatternGenerator::placeClosedHats(Pattern& p, const GenParams& params)
    {
        p.clearTrack(DrumType::ClosedHat);
        const int total = p.totalSteps();
        const bool sixteenths = params.density > 0.35f;

        for (int step = 0; step < total; ++step)
        {
            bool onStep = sixteenths ? true : (step % 2 == 0);
            if (! onStep) continue;

            // skip probability grows as density decreases
            float skipProb = juce::jlimit(0.0f, 0.5f, 0.4f - params.density * 0.8f);
            if (rng.nextFloat() < skipProb) continue;

            bool isDownbeat = (step % 4 == 0);
            bool isOffbeat  = (step % 2 == 1);

            float v = isDownbeat ? 0.75f : (isOffbeat ? 0.5f : 0.62f);
            v += jitter(rng, params.humanize * 0.3f);
            p.setVel(DrumType::ClosedHat, step, juce::jlimit(0.0f, 1.0f, v));
        }
    }

    // ----- OPEN HATS -----------------------------------------------------
    // Sparse — typically on the "and" of 4 (step 14) or rare off-beats.
    void PatternGenerator::placeOpenHats(Pattern& p, const GenParams& params)
    {
        p.clearTrack(DrumType::OpenHat);
        const int bars = p.numBars;
        for (int bar = 0; bar < bars; ++bar)
        {
            const int base = bar * STEPS_PER_BAR;
            if (rng.nextFloat() < 0.55f + params.complexity * 0.2f)
                p.setVel(DrumType::OpenHat, base + 14, 0.7f + jitter(rng, 0.1f));

            if (rng.nextFloat() < params.complexity * 0.3f)
            {
                int step = (rng.nextBool() ? 6 : 10);
                p.setVel(DrumType::OpenHat, base + step, 0.55f);
            }
        }
    }

    // ----- PERC ----------------------------------------------------------
    void PatternGenerator::placePerc(Pattern& p, const GenParams& params)
    {
        p.clearTrack(DrumType::Perc);
        const int total = p.totalSteps();
        for (int step = 0; step < total; ++step)
        {
            if (rng.nextFloat() < params.density * 0.08f)
                p.setVel(DrumType::Perc, step, 0.4f + rng.nextFloat() * 0.3f);
        }
    }

    // ----- FILL (last bar) ----------------------------------------------
    // Replaces part of the last bar with a fill/roll. Intensity scales with
    // fillAmount. Typical patterns: snare roll on last beat, kick roll, hat
    // crescendo.
    void PatternGenerator::placeFill(Pattern& p, const GenParams& params)
    {
        if (params.fillAmount < 0.05f) { p.lastBarIsFill = false; return; }

        const int lastBar = p.numBars - 1;
        const int base = lastBar * STEPS_PER_BAR;

        int fillLen = 4; // default: last beat (4 steps)
        if (params.fillAmount > 0.75f) fillLen = 8;
        else if (params.fillAmount > 0.45f) fillLen = 6;

        int fillStart = STEPS_PER_BAR - fillLen;

        // Clear that region across kick/snare (keep hat ramp) to make room
        for (int s = fillStart; s < STEPS_PER_BAR; ++s)
        {
            p.setVel(DrumType::Kick,  base + s, 0.0f);
            p.setVel(DrumType::Snare, base + s, 0.0f);
        }

        // Pick a fill flavour
        int flavour = rng.nextInt(4);
        switch (flavour)
        {
            case 0: // snare roll with crescendo
                for (int s = 0; s < fillLen; ++s)
                {
                    float t = (float)s / juce::jmax(1, fillLen - 1);
                    p.setVel(DrumType::Snare, base + fillStart + s, 0.4f + t * 0.55f);
                }
                break;
            case 1: // kick roll (kick on every step)
                for (int s = 0; s < fillLen; ++s)
                {
                    float t = (float)s / juce::jmax(1, fillLen - 1);
                    p.setVel(DrumType::Kick, base + fillStart + s, 0.55f + t * 0.4f);
                }
                break;
            case 2: // alternating kick/snare (flam-like roll)
                for (int s = 0; s < fillLen; ++s)
                {
                    float v = 0.55f + (float)s / juce::jmax(1, fillLen - 1) * 0.4f;
                    if (s % 2 == 0) p.setVel(DrumType::Kick,  base + fillStart + s, v);
                    else            p.setVel(DrumType::Snare, base + fillStart + s, v);
                }
                break;
            case 3: // snare triplet-feel (every other step heavy)
                for (int s = 0; s < fillLen; s += 2)
                    p.setVel(DrumType::Snare, base + fillStart + s, 0.7f + rng.nextFloat() * 0.2f);
                if (fillLen >= 4)
                    p.setVel(DrumType::Snare, base + STEPS_PER_BAR - 1, 0.95f);
                break;
        }

        p.lastBarIsFill = true;
    }

    // ----- PUBLIC API ----------------------------------------------------
    Pattern PatternGenerator::generate(const GenParams& params)
    {
        seedFrom(params);

        Pattern p;
        p.numBars = juce::jlimit(1, MAX_BARS, params.numBars);
        p.swing = params.swing;
        p.humanize = params.humanize * 0.1f;

        placeKicks(p, params);
        placeSnares(p, params);
        placeClosedHats(p, params);
        placeOpenHats(p, params);
        placePerc(p, params);
        placeFill(p, params);

        return p;
    }

    void PatternGenerator::regenerateTrack(Pattern& pattern, DrumType type, const GenParams& params)
    {
        seedFrom(params);
        // Reuse pattern's existing bars/swing/humanize, only rewrite one track.
        switch (type)
        {
            case DrumType::Kick:      placeKicks(pattern, params); break;
            case DrumType::Snare:     placeSnares(pattern, params); break;
            case DrumType::ClosedHat: placeClosedHats(pattern, params); break;
            case DrumType::OpenHat:   placeOpenHats(pattern, params); break;
            case DrumType::Perc:      placePerc(pattern, params); break;
            default: break;
        }
        // If we just rewrote kick/snare, the fill (which lives inside those
        // tracks on the last bar) was cleared — re-apply it so it stays consistent.
        if (pattern.lastBarIsFill && (type == DrumType::Kick || type == DrumType::Snare))
            placeFill(pattern, params);
    }

    void PatternGenerator::regenerateFillOnly(Pattern& pattern, const GenParams& params)
    {
        seedFrom(params);
        placeFill(pattern, params);
    }

    Pattern PatternGenerator::generateFill(const GenParams& params, int steps, DrumType target)
    {
        seedFrom(params);
        Pattern p;
        p.numBars = 1;
        p.swing = params.swing;
        steps = juce::jlimit(1, STEPS_PER_BAR, steps);

        for (int s = 0; s < steps; ++s)
        {
            float t = (float)s / juce::jmax(1, steps - 1);
            float v = 0.4f + t * 0.55f + jitter(rng, 0.08f);
            p.setVel(target, s, juce::jlimit(0.0f, 1.0f, v));
        }
        p.lastBarIsFill = true;
        return p;
    }
}
