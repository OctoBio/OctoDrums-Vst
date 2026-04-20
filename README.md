# OctoDrums

Boom bap drum pattern generator — VST3 plugin (JUCE 8).

OctoDrums loads your WAV drum kit (kicks, snares, hats, perc) and generates
authentic boom bap patterns synchronized to the host transport. You can
regenerate the whole groove or just a single track (e.g. shuffle the hats
only), and swap the active sample inside any bucket to taste without
reloading the kit.

Sibling to [Octopus](../NovaSynth/) (synth) and [Larcene](../Larcene/)
(feedback/larsen FX). Shares the local JUCE at `../JUCE/`.

## Features (v0.1)

- **Drum kit folder loader** — drop a folder of WAV/AIF/FLAC/OGG files;
  filenames are auto-classified into Kick / Snare / Closed Hat / Open Hat /
  Perc buckets.
- **Multi-sample buckets** — each bucket keeps every matching sample; the
  active one is swappable with `<` / `>` buttons per track.
- **Boom bap pattern generator** — probabilistic rules for:
  - kick downbeat + syncopated second kick
  - snare backbeat (2 & 4) with ghost snares
  - closed hats on 8ths or 16ths with velocity breath
  - sparse open hats (and-of-4)
  - end-of-phrase **fills / rolls** (snare roll, kick roll, alternating, triplet)
- **Per-track regenerate** — re-roll just the hats / just the kicks /
  just the fill, keeping the rest intact.
- **Manual step edit** — click a step in the grid to toggle it.
- **Host-sync playback** — steps follow the DAW transport (PPQ).
- **MIDI trigger** — any note-on fires the matching drum
  (C = Kick, D = Snare, E = Closed Hat, F = Open Hat, G = Perc).

## Building (local dev)

```bash
cd OctoDrums
cmake -B build -G Ninja
cmake --build build --config Release -j
```

VST3 ends up in `build/OctoDrums_artefacts/Release/VST3/`.

## Filename classification rules

A sample is classified by the first match in this order:

- Open hat  : `openhat`, `open_hat`, `ohh`, `open hat`, `-oh`, `_oh`
- Closed hat: `hat`, `hihat`, `hi-hat`, `hh`, `chh`, `cymbal`
- Snare     : `snare`, `snr`, `sd`, `clap`, `rim`
- Kick      : `kick`, `bd`, `bassdrum`, `bass drum`, `bass_drum`
- Everything else → Perc

## Controls

| Knob       | What it does                                                  |
|------------|---------------------------------------------------------------|
| Swing      | 0.5 straight → 0.66 triplet-feel (boom bap sweet spot ~0.56)  |
| Density    | Hat subdivision (8ths ↔ 16ths) + ghost probability             |
| Complexity | Kick variations, off-beat accents, open hat probability       |
| Ghost      | Ghost snare density                                           |
| Humanize   | Velocity jitter amount                                        |
| Fill       | Last-bar fill length & intensity                              |
| Bars       | 1 / 2 / 3 / 4 bars per loop                                   |
| Gain       | Master output                                                 |

## Roadmap ideas

- Multi-sample round-robin inside a bucket (each trigger picks a different sample)
- Pitch / tune / start-offset per track
- Lo-fi chain: bitcrush (SP-1200), tape saturation, vinyl noise
- MIDI drag-out to export the generated pattern to the DAW
- Drop-on-key: dedicated MIDI notes that trigger a full fill/drop build-up
- Preset / groove templates (Dilla, Premo, RZA…)
