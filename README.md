# HumSynth

Hum a melody, get MIDI. HumSynth is a VST3 instrument plugin for people who
make music without formal music theory: you hum a phrase into your mic and
get the notes back as MIDI you can drag straight into your DAW.

## How it works

- The plugin opens the microphone itself while you record, with a red
  "MIC ON" indicator. Testing showed that FL Studio 21 passes only silence
  into an instrument plugin's audio input, so HumSynth doesn't depend on the
  host for mic audio. `docs/PROGRESS.md` has the experiments behind that
  choice.
- Pitch comes from the YIN algorithm (de Cheveigné and Kawahara, 2002),
  implemented from the paper. It gives a pitch and a confidence value every
  10 ms, and quiet or low-confidence frames count as silence.
- A segmenter turns the pitch track into notes. It ignores breathy gaps,
  single-frame octave errors and light vibrato, and takes each note's pitch
  from the median of its stable frames.
- Timing comes from tap tempo, an optional click to hum along to, and a
  quantizer that pulls notes onto a 1/4, 1/8 or 1/16 grid at an adjustable
  strength.
- The take shows up in the plugin window. Drag it into the DAW and it lands
  as a standard MIDI file. Takes and settings are saved with the project in a
  versioned format.

It runs as a VST3 in FL Studio 21 on Windows, and has been tested end to end
there: hum in, notes out, MIDI dragged onto a track and played back.

## Roadmap

The full design is in [`humsynth-architecture.md`](humsynth-architecture.md).

- Key detection with scale correction, and a chord mode that harmonizes each
  hummed note.
- An embedded synth (Surge XT), so the plugin plays the take by itself.
- Shaping that synth by describing a sound in plain words to a small local
  language model.

## Code

- `src/capture/`: pitch tracker, note segmenter, tap tempo, quantizer, click
  track, recorder and the analysis pipeline. Plain C++20 with no framework
  dependency.
- `src/model/`, `src/export/`: the take data model and MIDI file export.
- `src/plugin/`, `src/ui/`: the JUCE plugin, mic device handling and window.
- `tests/`: 73 Catch2 unit tests, including one that synthesizes a hummed
  melody and checks the whole pipeline returns the right notes on the right
  beats.
- `spikes/phase0-sidechain/`: the small experimental plugins used to work out
  how mic audio could reach the plugin.

## Building

Windows, Visual Studio 2022 with the C++ workload, and CMake 3.22 or newer.
JUCE 8.0.15 and Catch2 are fetched during configuration.

```
cmake -S . -B build/main -G "Visual Studio 17 2022" -A x64
cmake --build build/main --config Release
ctest --test-dir build/main -C Release --timeout 60
```

The plugin is built to `build/main/HumSynth_artefacts/Release/VST3/`.

## License

GPL-3.0, the same license as Surge XT. See [`LICENSE`](LICENSE).
