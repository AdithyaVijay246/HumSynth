# HumSynth

**Status: early prototype.** The hum-to-notes core is built and covered by
unit tests, and the VST3 plugin passes pluginval. It hasn't yet been checked
end to end with a real hummed melody in a DAW. Key/chord correction, the
built-in synth and the LLM sound controls are designed but not built.

## What it is

HumSynth is a VST3 instrument plugin for people who make music without formal
music theory. You hum a phrase into your mic, and it gives you the notes as
MIDI that you can drag straight into your DAW.

## What works today (Phase 1)

- HumSynth opens the microphone itself, only while you're recording, and
  shows a red "MIC ON" indicator. This route came out of Phase 0 testing in
  FL Studio 21, which passes only silence to an instrument plugin's audio
  input (details in `docs/PROGRESS.md`).
- Pitch tracking uses the YIN algorithm, implemented from the paper (de
  Cheveigné and Kawahara, 2002) rather than taken from a library.
- A note segmenter turns the pitch track into notes. It copes with breathy
  gaps, single-frame octave errors and light vibrato.
- Timing comes from tap tempo and a quantizer that snaps notes to a 1/4, 1/8
  or 1/16 grid at an adjustable strength. An optional click plays while you
  hum.
- The take shows up read-only, and you drag it into the DAW as a standard
  MIDI file.
- The take and settings are saved with the project, in a versioned format so
  later releases can still read old projects.

There are 73 unit tests in `tests/`, written before the code they test. One of
them synthesizes a hummed three-note melody and checks that the whole pipeline
gives back the right notes on the right beats.

## Not built yet

These are designed in [`humsynth-architecture.md`](humsynth-architecture.md)
and come later in its roadmap:

- Key detection and scale correction, plus a chord mode that harmonizes each
  note (Phase 2).
- An embedded synth (Surge XT) so the plugin makes sound by itself (Phase 3).
- Shaping that synth by describing the sound in plain words to a small local
  LLM (Phase 4).

## Repository layout

- `src/capture/`: pitch tracker, note segmenter, tap tempo, quantizer, click
  track, recorder and the analysis pipeline. Plain C++20 with no JUCE, so it's
  fast to build and test.
- `src/model/`, `src/export/`: the take data model and MIDI file export.
- `src/plugin/`, `src/ui/`: the JUCE plugin, mic device handling and window.
- `tests/`: Catch2 unit tests.
- `spikes/phase0-sidechain/`: throwaway Phase 0 experiments that settled how
  the mic reaches the plugin. They aren't part of the product build.
- `docs/PROGRESS.md`: the build log, with each decision, what was tried, what
  failed and the evidence.

## Building

Windows, Visual Studio 2022 with the C++ workload, and CMake 3.22 or newer.
JUCE 8.0.15 and Catch2 are fetched during configuration.

```
cmake -S . -B build/main -G "Visual Studio 17 2022" -A x64
cmake --build build/main --config Release
ctest --test-dir build/main -C Release --timeout 60
```

The plugin ends up in `build/main/HumSynth_artefacts/Release/VST3/`. Only
Windows and FL Studio 21 have been tested so far.

## License

GPL-3.0, the same license as Surge XT. See [`LICENSE`](LICENSE).
