# HumSynth progress

This file tracks what has actually been built. The design lives in
`humsynth-architecture.md`. If this file and `git log` disagree, git is right
and this file is stale.

## Next action

**Before Phase 1 planning: settle the Tier 2 design questions** (Open
items 3 and 4), then plan Phase 1 against Tier 2. Phase 0 closed on
2026-12-09 with the user choosing Tier 2 (decision 4). The FL host tests were
not run, so Tier 1 is untested rather than failed.

## Component status

| Component | Phase | Status |
|---|---|---|
| Mic-routing spike (sidechain test plugin) | 0 | Built, pluginval passes; host tests not run (kept for a later rerun) |
| Mic-input tier decision (Tier 1 vs Tier 2) | 0 | Done: Tier 2, user decision without host testing (decision 4) |
| Tier 2 capture app + plugin link | 1 | Not started; design questions open (Open items 3, 4) |
| CMake project scaffold + test target | 1 | Not started |
| `PitchTracker` (YIN/pYIN) | 1 | Not started |
| `NoteSegmenter` | 1 | Not started |
| `TempoTapper` | 1 | Not started |
| `ClickTrack` | 1 | Not started |
| `RhythmQuantizer` | 1 | Not started |
| `TakeModel` (immutable snapshots, versioned state) | 1 | Not started |
| `TakeDisplayComponent` (read-only, drag-out MIDI export) | 1 | Not started |
| Session persistence (`getStateInformation`/`setStateInformation`) | 1 | Not started |
| `KeyEngine` (auto + manual, scale snapping) | 2 | Not started |
| `ChordEngine` (diatonic harmonization, voice-leading) | 2 | Not started |
| `docs/synth-patch-schema.md` | 3 | Not started |
| `SurgeEngineAdapter` (Surge XT embedded) | 3 | Not started |
| `SynthPatch` (versioned) | 3 | Not started |
| `SynthPanelComponent` + preset browser | 3 | Not started |
| `UndoController` (synth-patch undo) | 3 | Not started |
| `docs/llm-patch-diff-schema.md` | 4 | Not started |
| `LlmClient` (local llama.cpp) | 4 | Not started |
| `PatchDiffApplier` | 4 | Not started |
| `ChatPanelComponent` | 4 | Not started |
| Phase 5 polish items | 5 | Not started |

## Implementation decisions

Number them here as they're made, each with its reasoning.

1. **Phase 0 host matrix is FL Studio 21 on Windows only** (user decision,
   2026-12-09). It's the only DAW installed. Logic is out of scope for now.
   The user wants FL Studio (and similar hosts) on macOS to work eventually,
   so the spike stays in `spikes/` and gets rerun on a Mac later. Until then,
   macOS is an open item (see Open items 2).
2. **Spike pins JUCE 8.0.15 through CMake `FetchContent`.** It was the newest
   8.x tag on 2026-12-09. FetchContent keeps the throwaway spike self-contained.
   How the real Phase 1 project pulls in JUCE (submodule, to match Surge, or
   FetchContent) is decided separately when Phase 1 starts.
3. **Instrument sidechain bus must be marked aux explicitly.** Read in JUCE
   8.0.15 source (`juce_audio_plugin_client_VST3.cpp`, `getBusInfo`): input
   bus 0 is reported to the host as VST3 `kMain` unless the processor returns
   a `VST3ClientExtensions` whose `getPluginHasMainInput()` returns `false`.
   In that case it's reported as `kAux`. Every later input bus is always
   `kAux`. Hosts generally only offer *sidechain* routing for aux buses, so
   HumSynth's mic bus must use this hook (or sit behind a main input). The
   spike builds both shapes: A uses the hook, B has a disabled main input
   plus the sidechain. pluginval 1.0.4 at strictness 5 passes both.
   This only matters if Tier 1 is ever revisited (see decision 4).
4. **Mic input: Tier 2 (standalone capture app), "for now"** (user decision,
   2026-12-09). Phase 0's FL Studio protocol was written but **not run**. The
   user chose Tier 2 before testing. So nothing showed Tier 1 failing in FL.
   It is untested. This reverses the default in architecture §9.4, where
   Tier 2 is the fallback, and the cost is real: a second program (HumSynth
   Capture) plus a link between it and the plugin, which every user has to
   run. To revisit, install the spike and run
   `docs/phase0-host-test-protocol.md`. `spikes/phase0-sidechain/` stays in
   the repo for that. HumSynth stays an Instrument plugin (§3.1, matching
   Dubler's plugin), but it no longer needs a sidechain bus.

## Open items

1. **Design doc conflict, LLM hosting.** Architecture §1 lists "On-device LLM"
   as a non-goal and says v1 assumes an API-based LLM call. §3.8 and §9.3 make
   a local llama.cpp model the default, with a remote API as an opt-in extra.
   §6 also describes `LlmClient` as "async API calls". Working assumption:
   §9.3 wins because it is the later, explicitly resolved decision. The user
   still has to confirm this, and then §1 and §6 need fixing. It doesn't block
   anything until Phase 4.
2. **macOS.** The user wants FL Studio (and similar hosts) on macOS. Under
   Tier 2 the capture app has to run on macOS too, including the OS
   microphone permission prompt. If Tier 1 is ever revisited, the spike also
   needs a Mac build and a rerun of the protocol in FL Studio for Mac.
3. **Architecture doc is out of date on mic input.** §3.1, §8 (Phase 0/1)
   and §9.4 still describe Tier 1 (a sidechain bus) as the primary path and
   Tier 2 as the fallback. That contradicts decision 4. The doc needs updating
   once the user confirms the wording.
4. **Tier 2 design questions, undecided. Ask the user before Phase 1
   planning.** §9.4 describes Tier 2 only loosely ("streams pitch/note data
   to the plugin instance over local shared memory or a loopback socket"):
   - Does the capture app run pitch tracking itself and send notes, or send
     raw audio for the plugin to analyse? §9.4 says pitch/note data.
   - Link to the plugin: shared memory or a loopback socket (§9.4), or
     virtual MIDI ports like Dubler?
   - How does the plugin find a running capture app, and what does the
     plugin show when the app isn't running?
   - Is the capture app a separate install, or does it ship in the same
     installer as the plugin?

## Environment gotchas

Record these the moment they come up.

1. **Git line endings (Windows).** `core.autocrlf` is on in this checkout, so
   `git add` warns "LF will be replaced by CRLF" for every text file. The
   repo stores LF and the working copy gets CRLF. That's harmless for now.
   If line-ending churn starts showing up in diffs, add a `.gitattributes`
   rather than changing the global git config.
2. **Two Visual Studio 2022 installs, only one has C++.** VS Community 17.14
   is installed but `vswhere` reports the MSVC toolset (14.44) only in
   "VS 2022 Build Tools" (`C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`).
   `cl.exe` is not on PATH in a normal shell. Use the
   `"Visual Studio 17 2022"` CMake generator, which locates MSVC itself, and
   pin `-DCMAKE_GENERATOR_INSTANCE` to the Build Tools path if CMake picks
   the Community instance. Ninja only works from a Developer shell.
3. **First configure takes about 100 s.** CMake clones JUCE through
   FetchContent and builds `juceaide`. Later configures are fast.
4. **pluginval** lives in `tools/pluginval/` (gitignored). To fetch it,
   download `pluginval_Windows.zip` from the Tracktion/pluginval GitHub
   releases (v1.0.4 used here) and unzip it there. Run it with
   `tools/pluginval/pluginval.exe --strictness-level 5 --validate-in-process --validate "<path to .vst3>"`.

## Session log

### 2026-12-09
- Ran the session-start routine on a brand-new repo with no commits.
- Created this file and a `.gitignore` for JUCE/CMake that also ignores
  `*.gguf` weights and build directories, then made the initial commit.
- Drafted the Phase 0 plan. The user approved it, and their answers are
  recorded in the plan.
- Phase 0 Task 1: toolchain check. Everything needed was already installed.
- Phase 0 Task 2: built spike variants A and B (Release). Both pass pluginval
  at strictness 5. Found that JUCE reports an instrument's first input bus as
  `kMain` by default (decision 3).
- Phase 0 Task 3: wrote the FL Studio 21 host test protocol. The tests
  weren't run.
- Phase 0 closed: the user chose Tier 2 for now (decision 4). Logged the doc
  update and the Tier 2 design questions as Open items 3 and 4.
