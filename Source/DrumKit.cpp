#include "DrumKit.h"

namespace OctoDrums
{
    DrumKit::DrumKit()
    {
        formatManager.registerBasicFormats();
        selected.fill(0);
    }

    // Parent folder names that mean "skip these files entirely" — they hold
    // loops, ambiences or SFX that shouldn't be mapped into one-shot buckets.
    static bool folderShouldBeSkipped(const juce::String& lower)
    {
        return lower.contains("loop")
            || lower.contains("atmos")       // catches "Atmosphere" and the kit's typo "Atmoshpere"
            || lower.contains("ambien")
            || lower.contains("sfx")
            || lower.contains("fx ")
            || lower == "fx"
            || lower.contains("bgm");
    }

    static std::optional<DrumType> classifyByFolder(const juce::String& lower)
    {
        // Order matters: check the more specific names first.
        if (lower.contains("open hat") || lower.contains("openhat")
            || lower.contains("open_hat"))
            return DrumType::OpenHat;

        if (lower.contains("crash"))            return DrumType::OpenHat;  // crashes live with open hats
        if (lower.contains("hi hat") || lower.contains("hihat")
            || lower.contains("hi-hat") || lower == "hats" || lower.contains("closed hat"))
            return DrumType::ClosedHat;
        if (lower.contains("ride"))             return DrumType::ClosedHat; // rides as sustained hat alt

        if (lower.contains("snare") || lower.contains("clap") || lower.contains("rim"))
            return DrumType::Snare;

        if (lower.contains("kick") || lower.contains("bass drum") || lower == "bd")
            return DrumType::Kick;

        if (lower.contains("perc") || lower.contains("tom")
            || lower.contains("shak") || lower.contains("tambour")
            || lower.contains("conga") || lower.contains("bongo"))
            return DrumType::Perc;

        return std::nullopt;
    }

    static std::optional<DrumType> classifyByFilename(const juce::String& filename)
    {
        auto f = filename.toLowerCase();

        if (f.contains("openhat") || f.contains("open_hat") || f.contains("ohh")
            || f.contains("open hat") || f.contains("-oh") || f.contains("_oh"))
            return DrumType::OpenHat;

        if (f.contains("crash")) return DrumType::OpenHat;

        if (f.contains("hihat") || f.contains("hi-hat") || f.contains("hi hat")
            || f.contains(" hat") || f.contains("_hat") || f.contains("-hat")
            || f.contains("hh") || f.contains("chh") || f.contains("cymbal"))
            return DrumType::ClosedHat;

        if (f.contains("ride")) return DrumType::ClosedHat;

        if (f.contains("snare") || f.contains("snr") || f.contains(" sd ")
            || f.contains("clap") || f.contains("rim"))
            return DrumType::Snare;

        if (f.contains("kick") || f.contains(" bd ") || f.contains("bassdrum")
            || f.contains("bass drum") || f.contains("bass_drum"))
            return DrumType::Kick;

        if (f.contains("perc") || f.contains(" tom") || f.contains("shaker")
            || f.contains("tambourine") || f.contains("conga") || f.contains("bongo"))
            return DrumType::Perc;

        return std::nullopt;
    }

    std::optional<DrumType> DrumKit::classify(const juce::File& file)
    {
        // Walk up the parent chain; if any ancestor folder is a "skip" folder, bail.
        // Also use the nearest meaningful ancestor as a category hint.
        auto parent = file.getParentDirectory();
        for (int depth = 0; depth < 4 && parent.exists(); ++depth)
        {
            auto name = parent.getFileName().toLowerCase();
            if (folderShouldBeSkipped(name))
                return std::nullopt;
            if (auto t = classifyByFolder(name))
                return t;
            parent = parent.getParentDirectory();
        }
        // Fall back to filename-based classification
        if (auto t = classifyByFilename(file.getFileName()))
            return t;

        // Last-resort: unknown drums end up in Perc
        return DrumType::Perc;
    }

    bool DrumKit::loadSampleFile(const juce::File& file, DrumSample& out)
    {
        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
        if (reader == nullptr)
            return false;

        auto numChannels = (int)reader->numChannels;
        auto numSamples = (int)reader->lengthInSamples;
        if (numChannels <= 0 || numSamples <= 0)
            return false;

        out.buffer.setSize(juce::jmax(1, numChannels), numSamples, false, true, false);
        reader->read(&out.buffer, 0, numSamples, 0, true, numChannels > 1);
        out.sourceSampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
        out.name = file.getFileNameWithoutExtension();
        return true;
    }

    bool DrumKit::loadFromFolder(const juce::File& folder)
    {
        // Load everything into local staging buckets first (off-lock).
        // Any voices currently playing still hold their shared_ptr samples,
        // so they're safe even when we swap the kit in below.
        std::array<Bucket, (size_t)DrumType::NumTypes> staging;

        if (! folder.isDirectory())
        {
            const juce::ScopedLock sl(kitLock);
            for (auto& b : buckets) b.clear();
            selected.fill(0);
            kitName = {};
            return false;
        }

        // Recursive scan so nested layouts (Kit/Drum Hits/Kicks/*.wav) work.
        auto files = folder.findChildFiles(juce::File::findFiles, true,
                                            "*.wav;*.aif;*.aiff;*.flac;*.ogg");

        std::sort(files.begin(), files.end(),
                  [](const juce::File& a, const juce::File& b) {
                      return a.getFullPathName().compareIgnoreCase(b.getFullPathName()) < 0;
                  });

        bool anyLoaded = false;
        for (auto& f : files)
        {
            auto typeOpt = classify(f);
            if (! typeOpt.has_value()) continue;  // skipped (loops, SFX, atmos...)

            auto s = std::make_shared<DrumSample>();
            if (loadSampleFile(f, *s))
            {
                staging[(int)*typeOpt].push_back(std::move(s));
                anyLoaded = true;
            }
        }

        // Brief lock to swap in. Audio thread will see the new buckets after this.
        {
            const juce::ScopedLock sl(kitLock);
            for (size_t i = 0; i < buckets.size(); ++i)
                buckets[i] = std::move(staging[i]);
            selected.fill(0);
            kitName = folder.getFileName();
        }

        return anyLoaded;
    }

    int DrumKit::getNumSamples(DrumType type) const
    {
        const juce::ScopedLock sl(kitLock);
        return (int)buckets[(int)type].size();
    }

    DrumKit::SamplePtr DrumKit::getActive(DrumType type) const
    {
        const juce::ScopedLock sl(kitLock);
        const auto& b = buckets[(int)type];
        if (b.empty()) return {};
        int idx = juce::jlimit(0, (int)b.size() - 1, selected[(int)type]);
        return b[(size_t)idx];  // copies shared_ptr, bumps refcount
    }

    juce::String DrumKit::getActiveName(DrumType type) const
    {
        const juce::ScopedLock sl(kitLock);
        const auto& b = buckets[(int)type];
        if (b.empty()) return {};
        int idx = juce::jlimit(0, (int)b.size() - 1, selected[(int)type]);
        return b[(size_t)idx] ? b[(size_t)idx]->name : juce::String();
    }

    int DrumKit::getSelectedIndex(DrumType type) const
    {
        const juce::ScopedLock sl(kitLock);
        return selected[(int)type];
    }

    void DrumKit::setSelectedIndex(DrumType type, int idx)
    {
        const juce::ScopedLock sl(kitLock);
        auto n = (int)buckets[(int)type].size();
        if (n <= 0) { selected[(int)type] = 0; return; }
        selected[(int)type] = juce::jlimit(0, n - 1, idx);
    }

    void DrumKit::cycleSelected(DrumType type, int direction)
    {
        const juce::ScopedLock sl(kitLock);
        auto n = (int)buckets[(int)type].size();
        if (n <= 0) return;
        int cur = selected[(int)type];
        cur = (cur + direction + n) % n;
        selected[(int)type] = cur;
    }

    bool DrumKit::hasAny() const
    {
        const juce::ScopedLock sl(kitLock);
        for (auto& b : buckets) if (! b.empty()) return true;
        return false;
    }

    juce::String DrumKit::getKitName() const
    {
        const juce::ScopedLock sl(kitLock);
        return kitName;
    }
}
