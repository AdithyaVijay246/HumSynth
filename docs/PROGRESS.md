# HumSynth progress

This file tracks what has actually been built. The design lives in
`humsynth-architecture.md`. If this file and `git log` disagree, git is right
and this file is stale.

## Next action

**Phase 1: manual test of the `HumSynth` VST3 in FL Studio 21.** Steps 1 to
9 of `docs/superpowers/plans/2026-12-17-phase1-capture-core.md` are built:
73 unit tests green, pluginval strictness 5 passes. Next: install the VST3
(elevated copy, ask the user first), then the user hums a known tune in FL,
checks the notes, and drags the take onto a piano-roll track. Fix whatever
that turns up, then Phase 1 is done.

## Phase 0 decision (2026-12-17)

**Result.** Spike E passed M1, M2, M6 and M7, which meets the viability bar.
The plugin opened the laptop mic through "Windows Audio" (WASAPI shared) at
48 kHz with a 480-sample buffer. The meter followed the user's hum while FL
kept playing, both on FL Studio ASIO and on a non-ASIO device. Two instances
read the same mic at once. Every Start in the log has a matching Stop. Quitting
FL released the mic, and reopening the project didn't reopen it. M3 (USB-C
IEMs), M4 (long hum) and M5 (Windows mic access off) weren't run. They don't
change the decision, but M5 should be checked before release so the error
message is sensible.

During M6 the taskbar mic icon stayed on after both instances stopped. It
stayed on after both were deleted too, so FL itself held the mic, not Spike E.
The user chose to leave this for later.

**The four options, with what we now know:**

- **(d) The plugin opens the OS mic itself.** Works in FL 21 on Windows, and
  HumSynth stays an instrument as the architecture says. The costs: the mic
  runs on its own clock, separate from the host's, so captured audio isn't
  sample-aligned with the timeline. That's fine for hum, then review, then
  drag MIDI out, but it would need resampling or drift handling for anything
  synced to playback. Plugins rarely open the mic themselves, so the UI has to
  make it obvious when the mic is on. macOS is untested; it would go through
  CoreAudio and the host app's microphone permission, neither verified yet.
- **(b) HumSynth as an effect on the mic track.** Host-clocked and standard,
  but it changes the architecture's "instrument" choice (§3.1/§9.4) and puts
  the embedded synth in an effect slot.
- **(c) Two plugins, MIDI over an FL port** (the OVox pattern). Works in FL
  per Waves' own guide, but the user has to wire up two plugins and a MIDI
  port, which is a lot to ask of the target user.
- **Tier 2, a companion capture app.** The most work, and a second program
  to install and run.

**Recommendation: (d).** The user approved it on 2026-12-17, and
architecture §3.1/§9.4 now record it (v0.4). It's the only option tested end to end in FL, it
keeps the one-instrument design, and its clock limit doesn't matter for the
offline hum-then-review flow. Keep the host sidechain path in the design as a
second input for hosts that do pass audio to instruments, since it costs
little and avoids the clock issue there.

## Component status

| Component | Phase | Status |
|---|---|---|
| Mic-routing spikes A to E | 0 | Done; Spike E (plugin-owned mic) passed M1, M2, M6, M7 |
| Mic-input decision | 0 | Done: plugin-owned capture (architecture v0.4, §9.4) |
| CMake project scaffold + test target | 1 | Done: `humsynth_core` + Catch2 `humsynth_tests` under ctest |
| `PitchTracker` (YIN/pYIN) | 1 | Done: `YinPitchTracker`, 6 tests green |
| `MidiExporter` | 1 | Done: SMF type 1, 960 PPQ, tempo + 4/4; 5 tests green (read back with `juce::MidiFile`) |
| `TakeRecorder` + `analyseTake` pipeline | 1 | Done: 12 tests green, incl. a synthesized C-D-E hum end to end. The device glue (from Spike E) comes with the plugin in step 9 |
| `NoteSegmenter` | 1 | Done: 10 tests green |
| `TempoTapper` | 1 | Done: 9 tests green |
| `ClickTrack` | 1 | Done: 7 tests green (beat-exact, block-size independent, accented downbeat) |
| `RhythmQuantizer` | 1 | Done: 10 tests green |
| `TakeModel` (immutable snapshots, versioned state) | 1 | Done: value type + versioned binary format, 7 tests green; the atomic snapshot swap comes with the plugin (step 9) |
| `TakeDisplayComponent` (read-only, drag-out MIDI export) | 1 | Built; needs the manual FL test |
| `HumSynth` VST3 (processor, editor, `MicDevice`) | 1 | Built; pluginval strictness 5 passes; needs the manual FL test |
| Session persistence (`getStateInformation`/`setStateInformation`) | 1 | Done: `PluginState` (7 tests) wired into the processor; pluginval "Plugin state" passes |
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
4. **Option (d) spike is Spike E, a new target in the existing
   `spikes/phase0-sidechain` project** (2026-12-16). Keeping it in the same
   project reuses the JUCE fetch and diagnostics patch, avoiding a second
   ~100 s configure. It also gives E C's exact layout (single input as aux,
   on at load) and unchanged sidechain behaviour, so the two are directly
   comparable. The mic code is in `src/MicCapture.{h,cpp}`, compiled only
   into E (`HS_SPIKE_MIC=1`). A to D build unchanged.
5. **Spike E drives `AudioIODeviceType`/`AudioIODevice` directly, not
   `AudioDeviceManager`.** This is forced by JUCE 8.0.15 source:
   `AudioDeviceManager::setCurrentAudioDeviceType()` calls
   `insertDefaultDeviceNames()` and `setAudioDeviceSetup()`, which opens the
   type's default *output* as well, and `initialise()` picks a type itself.
   `createDevice("", inputName)` gives an input-only device. ASIO is left out
   of the picker (user deferred to me). It needs `JUCE_ASIO=1` plus
   Steinberg's SDK, and ASIO drivers are often single-client. The FIFO stores
   samples in plain pre-allocated `std::vector<float>`s, not an
   `AudioBuffer`, because `AudioBuffer`'s write paths set a non-atomic
   `isClear` flag that its read paths check. That would be a data race
   between the device callback and the editor.

6. **Phase 1 analysis runs after Stop, not on the audio thread** (user left
   it to me, 2026-12-17). The device callback copies the hum into a
   pre-allocated 60 s buffer; YIN and segmentation run on a background thread
   once the user presses Stop. Simpler real-time path, testable without a
   device, and hum-then-review (§9.6) needs no live analysis. Architecture §5
   updated to match.
7. **Phase 1 test framework is Catch2 v3 via FetchContent** (user approved).
   BSL-1.0, GPL-compatible, integrates with ctest.

8. **`humsynth_core` is plain C++ with no JUCE.** JUCE's CMake docs say
   module libraries must be linked `PRIVATE` or their sources get compiled
   into a target more than once. Keeping the algorithms JUCE-free avoids that,
   builds fast and stops them touching devices or GUI. JUCE-dependent code
   (MIDI export, capture, plugin) gets its own targets from step 6 on.
9. **YIN window = longest lag** (`ceil(sr / minF0)`, 686 samples at 48 kHz
   with minF0 70 Hz), so each frame sees one full period of the lowest note.
   Unvoiced frames report f0 = 0. Frames under -46 dBFS RMS skip analysis.

10. **Quantizer origin and collisions.** The caller passes where beat 1 sits:
    record start when the click track is on (the user hummed against it),
    otherwise the first note's start. Two notes that snap to the same grid
    slot are both kept: the later one moves to the next slot and the earlier
    one is shortened, so a melody never overlaps itself. Ticks are 960 per
    quarter note (`hs::ticksPerQuarter`). Velocity is a fixed 100 in Phase 1.

11. **`TakeModel` format v1** is plain little-endian binary: "HSTK", uint32
    version, bpm, divisions, strength, note count, then 32 bytes per note.
    `deserialize` rejects wrong magic, unknown versions, truncation, trailing
    bytes, and a note count that doesn't match the data (checked before
    allocating). Phase 2's key/scale fields will be version 2, with a v1
    migration in `deserialize`.

12. **JUCE-dependent code is compiled into each target that needs it**
    (`HUMSYNTH_JUCE_SOURCES`), and `humsynth_tests` is a `juce_add_console_app`
    like JUCE's own UnitTestRunner, with Catch2WithMain providing `main`. The
    root project fetches JUCE 8.0.15 without the spike's diagnostics patch.

13. **Click track plays on the host's clock, the mic records on its own.**
    Beat 1 sounds on the first plugin output sample after Record, and the
    quantizer treats record start as beat 1. Input and output latency mean
    the hum lags the click slightly; Phase 1 ignores this, and quantizing
    absorbs small offsets. Revisit if real takes land consistently late.

14. **Plugin shell choices (Phase 1).** The mic is open only while
    recording: Record opens it, Stop closes it, and closing the editor stops
    recording so the mic is never on without its red indicator showing.
    Device lists appear only after Refresh; the last choice is saved in the
    project. The take lives on the message thread and is replaced wholesale
    when analysis finishes (`std::async`, polled by the editor timer); the
    atomic snapshot swap from §3.5 is needed once the audio thread plays the
    take (Phase 3). Tempo, grid and strength apply to the next take, not the
    current one. The processor, editor and `MicDevice` are thin glue over
    unit-tested parts; they can't run without a host or a mic, so pluginval
    and the manual FL test cover them.

## Open items

1. **Design doc conflict, LLM hosting.** Architecture §1 lists "On-device LLM"
   as a non-goal and says v1 assumes an API-based LLM call. §3.8 and §9.3 make
   a local llama.cpp model the default, with a remote API as an opt-in extra.
   §6 also describes `LlmClient` as "async API calls". Working assumption:
   §9.3 wins because it is the later, explicitly resolved decision. The user
   still has to confirm this, and then §1 and §6 need fixing. It doesn't block
   anything until Phase 4.
2. **macOS hosts untested.** Phase 0 can only test FL Studio on Windows.
   Before HumSynth's mic-input tier counts as settled for macOS, the spike
   needs a Mac build (VST3, plus AU if Logic comes back into scope) and a
   rerun of `docs/phase0-host-test-protocol.md` in FL Studio for Mac.

## Before the first push (user requirements, 2026-12-14; done 2026-12-16)

- Add a `README.md` and a GPL-3.0 `LICENSE` (full license text) before the
  repo is pushed anywhere. No push has happened yet. Ask before pushing, per
  AGENT_RULES §7.
- Keep the README and the GitHub repo description honest about status, along
  the lines of "design complete, early prototyping". Don't describe features
  as working until they are built and tested. The README gets a /humanizer
  pass (AGENT_RULES §6).
- Done 2026-12-16: `LICENSE` is the GPL-3.0 text from
  gnu.org/licenses/gpl-3.0.txt (674 lines, checked as plain text).
  `README.md` states "design complete, early prototyping" and lists only what
  exists. It went through /humanizer. The GitHub repo description can't be
  set from here (no `gh` CLI), so the user sets it by hand.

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
3. **First configure takes about 100 s** (78 s for the root project). CMake clones JUCE through
   FetchContent and builds `juceaide`. Later configures are fast.
4. **pluginval** lives in `tools/pluginval/` (gitignored). To fetch it,
   download `pluginval_Windows.zip` from the Tracktion/pluginval GitHub
   releases (v1.0.4 used here) and unzip it there. Run it with
   `tools/pluginval/pluginval.exe --strictness-level 5 --validate-in-process --validate "<path to .vst3>"`.
5. **`AudioDeviceManager` opens devices as a side effect.** In JUCE 8.0.15,
   `setCurrentAudioDeviceType()` immediately opens that type's default input
   *and output*. Inside a plugin that would grab the default output next to
   the host's. Use `AudioIODeviceType::createDevice("", input)` for input-only
   capture (decision 5).
6. **Installing a rebuilt VST3 on Windows.** `C:\Program Files\Common Files\VST3`
   needs admin rights. A plain `cp` from the shell fails with "Permission
   denied". Close FL first, then run an elevated
   `robocopy "<build>\X.vst3" "C:\Program Files\Common Files\VST3\X.vst3" /MIR`
   (through `Start-Process -Verb RunAs`, which shows the user a UAC prompt),
   and compare file hashes afterwards. Don't trust the `.vst3` folder's
   "modified" date in Explorer. It doesn't change when the binary inside
   (`Contents\x86_64-win\X.vst3`) is replaced, which made a stale install
   look current.
7. **A Debug test that indexes past a vector's end hangs ctest.** MSVC's
   Debug CRT pops up a modal assertion dialog and waits for a click, so the
   test never exits. Always `REQUIRE` the size before indexing, and run
   `ctest ... --timeout 60` so a hang fails instead of blocking. If it
   happens, stop `humsynth_tests.exe` by its PID.

## Session log

### 2026-12-17

- Phase 0 closed: Spike E passed M1, M2, M6, M7; option (d) chosen;
  architecture v0.4 records it (user approved).
- Phase 1 plan approved; steps 1 to 9 built test-first (73 tests green).
- pluginval strictness 5 on `HumSynth.vst3` (Release): SUCCESS, exit 0,
  including Editor, Plugin state and Audio processing.
- pluginval and the mic: no pluginval entry in the Windows microphone usage
  log (CapabilityAccessManager). Weak evidence alone, since that log still
  shows FL's last use as 2026-10-13 despite Spike E's use today. The real
  guarantee is structural: no device code runs before Refresh or Record.

### 2026-12-16
- New idea from the user: option (d), where the plugin opens the Windows mic
  itself. The plan was approved
  (`docs/superpowers/plans/2026-12-16-phase0-option-d-mic-capture.md`).
- Built Spike E (decisions 4 and 5). The build exits 0 with no warnings from
  spike code. pluginval 1.0.4 at strictness 5 gives SUCCESS (exit 0) for A,
  B, C, D and E. E's run included the Editor tests. pluginval didn't touch
  audio devices: `%TEMP%\HumSynthSpikeE.log` (`C:\Users\adith\AppData\Local\Temp`,
  checked against Windows `%TEMP%`) was deleted before the run and wasn't
  created. MicCapture logs every Refresh, Start and Stop there, so the
  user's first Refresh click in FL is the positive check that the log works.
- Positive log check done: `HumSynthSpikeE.log` exists from the user's FL
  session (21:06 to 21:08). It shows one REFRESH, then two START/STOP pairs on
  "Windows Audio" / "Microphone Array (Realtek(R) Audio)", both
  `START OK rate=48000 buffer=480 inputs=2`, each followed by STOP. So the
  device opens inside FL and closes on Stop. This alone doesn't settle M1:
  meter behaviour, FL's driver and FL's own playback are still unreported.
- Installed Spike E with the elevated robocopy (user approved). Hash matches
  the build.
- Added `README.md` and the GPL-3.0 `LICENSE`, then pushed `main` to
  `origin` at the user's request (first push; the remote had no refs).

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
- Phase 0 Task 3: wrote the FL Studio 21 host test protocol.
- The user briefly chose Tier 2 without testing, then reversed it the same
  day (commit 952c8a6, reverted). Phase 0 is back to Tier 1 testing in FL.
- FL Studio 21, Spike A, check C2: the wrapper's Processing > Connections
  showed only an Output option and no input. Hypothesis: FL only lists input
  buses that are active when the plugin loads, and A's sidechain is declared
  off by default. Added Spike C (A's layout, sidechain on at load), which
  passes pluginval at strictness 5.
- FL Studio 21, Spike C, C2: the window was yellow with "Sidechain bus:
  ENABLED, 2 ch", so FL activates the bus. But Connections still showed only
  "1. Output" and "Auto map outputs", with no input side. The hypothesis was
  wrong: FL gives Channel Rack (generator) plugins no audio-input routing,
  whatever state the bus is in. That matches the FL manual ("instrument
  channels can't receive audio input"). The direct Channel Rack route fails
  in FL 21. Next: test hosting the spike inside Patcher in a Mixer effect
  slot.
- FL Studio 21, Patcher on Insert 2 (mic input) hosting Spike C: Patcher's
  Inputs > Audio menu lists C's input as "1. Main Input" (active), and From FL
  Studio -> Spike C -> To FL Studio was linked. The window stayed yellow
  (bus on, silent). The mic itself works: with Patcher removed, the insert
  passes audio (feedback heard). Hypothesis: FL feeds audio only into VST3
  `kMain` inputs, and C's input is `kAux` (decision 3 hook). Added Spike D
  (single input, on at load, left as `kMain`), which passes pluginval at
  strictness 5.
- FL Studio 21, Patcher hosting Spike D: still yellow, "ENABLED, 2 ch". The
  bus-type hypothesis was wrong. Patcher's link from From FL Studio was
  animating, so FL is sending audio. JUCE 8.0.15 source
  (`juce_VST3Common.h`, `ClientBufferMapperData::setUpInputChannels`) copies
  host input only when the bus is client-active **and** host-active.
  `hostActive` starts false and is set only by the host calling
  `IComponent::activateBus`. Otherwise JUCE hands the processor zeros. So the
  spike's "ENABLED" readout only shows the client side. New hypothesis: FL
  never calls `activateBus` on an instrument's audio input. Added diagnostics
  to test it. A throwaway patch to the fetched JUCE wrapper
  (`spikes/phase0-sidechain/patches/`, applied through FetchContent
  `PATCH_COMMAND`) records the host's `activateBus(input)` calls and the raw
  host input peak, and the spike window shows both. The patch script is
  checked as idempotent on the patched tree. A fresh-clone apply wasn't
  re-run.
- FL Studio 21, Patcher hosting diagnostic Spike D, user humming: "HOST
  activateBus(input) calls: 6, last: ON", "HOST inputs given: 1 bus(es), bus
  0 has 2 ch", "HOST raw input peak: -inf dBFS", 3881 blocks processed. The
  activateBus hypothesis is refuted. FL activates the input and supplies
  valid buffers, but they contain digital silence before JUCE touches them.
  FL is the source of the silence, not JUCE or the spike. That's three
  hypotheses refuted (inactive-at-load, aux vs main, activateBus). Not yet
  done: a control run that proves the measurement can show non-silent host
  input in FL (for example the same code built as an effect).
- Precedent found for FL (user-supplied search summary, verified against
  Waves' support article "How to Convert Voice to MIDI with OVox in FL
  Studio", 2020). Shipped voice-to-MIDI in FL works by putting the plugin on
  the **mic's audio track** (an effect, not an instrument), turning on its
  MIDI out, assigning that to a MIDI port in the plugin's Settings, and
  setting the instrument's MIDI input port to match. This matches our
  finding that FL instruments take MIDI, not audio. The article doesn't
  cover VST2 vs VST3, latency, or the FL version.
