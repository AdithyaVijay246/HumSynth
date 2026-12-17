# Phase 1 plan: capture core (hum → notes → MIDI drag-out, no synth)

## Decisions I need from you first
1. Test framework: Catch2 v3 via FetchContent (BSL-1.0, GPL-compatible, runs under ctest). I recommend it over JUCE's UnitTest. OK?
2. Pitch tracker: plain YIN first, behind the `PitchTracker` interface; pYIN later only if tests on real hums show octave errors. OK?
3. Where analysis runs. §5 puts pitch tracking on the audio thread, but with plugin-owned capture I'd record the raw hum into a pre-allocated buffer (60 s max) and run YIN on a background thread after Stop. It's simpler, fully testable, and matches hum-then-review. This changes the §5 table, so I'd ask before editing it. OK?
4. Phrase end: the Stop button only for Phase 1, with the silence timeout from §4 added later. OK?
5. Host sidechain input (the secondary route): leave it out of Phase 1, since FL can't use it anyway. OK?

## Setup (config, TDD-exempt)
- New root `CMakeLists.txt` per architecture §6, with JUCE 8.0.15 via FetchContent. The spike stays untouched under `spikes/`.
- `humsynth_core` static library (no GUI) holding all the logic, a `HumSynth` VST3 instrument target, and a `humsynth_tests` target. CLAUDE.md's build section gets the real names.
- Context7/JUCE source checks before each library call (Catch2, `MidiFile`, `performExternalDragDropOfFiles`).

## Build order (each step test first: red, then green, then full suite)
1. `YinPitchTracker`: sines at 110/220/440 Hz within ±10 cents, a harmonic hum-like tone without octave errors, silence and noise read as unvoiced.
2. `NoteSegmenter`: synthetic frame streams covering onset, offset, discarding notes under 70 ms, median pitch, and kept cents error.
3. `TempoTapper`: running average, outlier rejection, BPM clamp, manual override.
4. `RhythmQuantizer`: 1/16 grid at strength 0, 50 and 100 %, plus notes near bar edges.
5. `TakeModel`: an immutable snapshot, a versioned serialize round trip, and rejection of an unknown future version.
6. `MidiExporter`: a take to a .mid file (960 PPQ), read back with `juce::MidiFile` and compared.
7. `CaptureSession`: Spike E's mic code turned into product code. Tests feed fake device blocks and cover buffer fill, overflow at 60 s, and stop/reset. The real device isn't touched in tests.
8. `ClickTrack`: opt-in click at the tapped tempo; tests check click sample positions.
9. Plugin state: `getStateInformation`/`setStateInformation` round trip with a schema version.
10. UI (manual check, Frontend Design pass for layout): mic device picker, Record/Stop with an obvious "mic on" indicator, tap tempo, quantize strength, a read-only take display, and drag-out of the take.

## Done when
- `ctest` all green in-session, and pluginval passes at strictness 5 without opening the mic.
- In FL: hum a known tune (e.g. the first line of "Happy Birthday"), see the notes, drag them onto a piano roll track, and they play back recognisably.
- Small commits, no attribution, PROGRESS.md updated after each step. I'll ask before pushing.

## User answers (2026-12-17)
1. Catch2 v3: yes. 2. Plain YIN first: yes. 3. "Whatever is best": record, then analyse after Stop on a background thread; §5 updated to match.
4. Stop button only: yes. 5. Sidechain out of Phase 1: yes.
