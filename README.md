# HumSynth

**Status: design complete, early prototyping.** HumSynth doesn't turn a hum
into notes yet. What's here today is the design and a few throwaway
experiments about how a plugin can get microphone audio.

## What it's meant to be

HumSynth is a planned VST3 instrument plugin for people who make music without
formal music theory. You hum a phrase, and it gives you MIDI notes, or chords
built around your melody, that you can drag into your DAW. The plan:

- Track the pitch of your hum with the YIN algorithm and turn it into notes.
- Correct notes that drift off pitch by estimating the key and pulling notes
  toward it. Chord mode harmonises each note with a chord from that key.
- Play the result through an embedded synth (Surge XT) that you can shape with
  knobs or by describing the sound in plain language to a small local LLM.
- Show the generated take read-only. Editing happens in your DAW's own piano
  roll after you drag the MIDI out.

The full design and the reasoning behind each decision are in
[`humsynth-architecture.md`](humsynth-architecture.md).

## What exists so far

- The architecture document above.
- Phase 0 experiments in [`spikes/phase0-sidechain/`](spikes/phase0-sidechain/).
  These are small throwaway VST3 plugins that test how a mic can reach an
  instrument plugin. Testing in FL Studio 21 showed that FL gives instrument
  plugins only silence on their audio inputs. The current experiment (Spike E)
  has the plugin open the Windows microphone itself.
- [`docs/PROGRESS.md`](docs/PROGRESS.md), which logs what's been built, what's
  been tried, and what failed, with the evidence.

None of the pitch tracking, key or chord correction, synth or LLM code exists
yet. Those are Phases 1 to 4 of the roadmap in the architecture document.

## Building the spikes

Windows with Visual Studio 2022 (C++ workload) and CMake 3.22 or newer. JUCE
8.0.15 is fetched during configuration. See the
[spike README](spikes/phase0-sidechain/README.md) and the environment notes in
`docs/PROGRESS.md`.

## License

GPL-3.0, the same license as Surge XT. See [`LICENSE`](LICENSE).
