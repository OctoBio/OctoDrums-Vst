#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>
#include <memory>
#include <array>
#include <optional>

namespace OctoDrums
{
    enum class DrumType
    {
        Kick = 0,
        Snare,
        ClosedHat,
        OpenHat,
        Perc,
        NumTypes
    };

    inline const char* toString(DrumType t)
    {
        switch (t)
        {
            case DrumType::Kick:      return "Kick";
            case DrumType::Snare:     return "Snare";
            case DrumType::ClosedHat: return "Closed Hat";
            case DrumType::OpenHat:   return "Open Hat";
            case DrumType::Perc:      return "Perc";
            default:                  return "?";
        }
    }

    struct DrumSample
    {
        juce::String name;
        juce::AudioBuffer<float> buffer;
        double sourceSampleRate = 44100.0;
        bool isLoaded() const { return buffer.getNumSamples() > 0; }
    };

    // Loads a folder of WAV/AIFF files and classifies them by filename into
    // kick / snare / closed hat / open hat / perc buckets.
    // Each bucket keeps ALL matching samples; the user can select which one
    // is active per bucket (selectedIndex). This lets you swap the active
    // hi-hat / kick / snare without reloading the folder.
    class DrumKit
    {
    public:
        DrumKit();

        using SamplePtr = std::shared_ptr<const DrumSample>;

        // Scans folder recursively and loads all matching samples.
        // Returns true if at least one sample was loaded. Thread-safe: disk I/O
        // is done into a staging array, then swapped in under a brief lock.
        bool loadFromFolder(const juce::File& folder);

        // Number of samples loaded in the given bucket. (UI thread)
        int getNumSamples(DrumType type) const;

        // Currently-selected sample for the bucket. Returns nullptr if empty.
        // Returning a shared_ptr means the caller keeps the sample alive even
        // if the kit is reloaded concurrently.
        SamplePtr getActive(DrumType type) const;

        // Name of the currently active sample, "" if empty. (UI thread)
        juce::String getActiveName(DrumType type) const;

        int  getSelectedIndex(DrumType type) const;
        void setSelectedIndex(DrumType type, int idx);
        void cycleSelected(DrumType type, int direction); // +1/-1

        bool hasAny() const;

        juce::String getKitName() const;

    private:
        // Classify by (parent folder, filename). Returns nullopt if the file
        // should be skipped (e.g. lives in a "Drum Loops" / "SFX" / "Atmosphere"
        // folder). Parent-folder hints take precedence over filename hints.
        static std::optional<DrumType> classify(const juce::File& file);
        bool loadSampleFile(const juce::File& file, DrumSample& out);

        using Bucket = std::vector<SamplePtr>;
        std::array<Bucket, (size_t)DrumType::NumTypes> buckets;
        std::array<int,    (size_t)DrumType::NumTypes> selected{};
        juce::String kitName;
        juce::AudioFormatManager formatManager;
        mutable juce::CriticalSection kitLock; // guards buckets, selected, kitName
    };
}
