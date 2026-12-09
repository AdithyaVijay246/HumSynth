# Phase 0 sidechain spike (throwaway)

This is a throwaway spike, exempt from TDD under `AGENT_RULES.md` §4. It is not
product code, and nothing here carries into Phase 1. It answers a single
question from architecture doc §9.4: can a host route a mic or another track
into a sidechain input on a VST3 instrument? Results and the decision are in
`docs/phase0-host-test-protocol.md` and `docs/PROGRESS.md`.

The build produces two VST3 instruments. Each copies its sidechain input
straight to its output and shows a small readout of the bus state, the
sidechain level and the MIDI events it has received.

- **HumSynth Spike A** has one input bus, reported to the host as an aux
  (sidechain) bus through `VST3ClientExtensions::getPluginHasMainInput()`.
  This is the layout HumSynth itself would ship.
- **HumSynth Spike B** has a disabled main input plus an aux sidechain, in
  case a host only offers routing when a main input exists.

Build on Windows (see PROGRESS.md for why the generator instance is pinned):

```
cmake -B build/spike -S spikes/phase0-sidechain -G "Visual Studio 17 2022" -A x64 -DCMAKE_GENERATOR_INSTANCE="C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools"
cmake --build build/spike --config Release
```

The plugins end up in `build/spike/HumSynthSpike{A,B}_artefacts/Release/VST3/`.
On a Mac, drop the generator arguments, and add `AU` to `FORMATS` if Logic
comes back into scope.
