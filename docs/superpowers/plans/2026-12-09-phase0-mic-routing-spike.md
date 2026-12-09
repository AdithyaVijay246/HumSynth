# Phase 0: Mic-Routing Spike Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Find out whether a user can route a mic or another track into a
sidechain input bus on a VST3 *instrument* in each target host, and record the
resulting Tier 1 vs Tier 2 decision in `docs/PROGRESS.md`.

**Architecture:** A throwaway JUCE 8 instrument plugin, built from one source
file in two bus-layout variants. It declares a stereo main output and an
optional sidechain input. `processBlock` copies the sidechain straight to the
output and publishes a peak level through an atomic so a small editor can
show whether audio is arriving. It has no pitch tracking, no synth, and no
state. The spike lives in `spikes/phase0-sidechain/`, outside the future
product build.

**Tech Stack:** JUCE 8 (pinned tag, fetched with CMake `FetchContent`),
CMake >= 3.22, MSVC (Visual Studio 2022 Build Tools), C++20, VST3 only.

**Spec:** `humsynth-architecture.md` §8 (Phase 0) and §9.4 (two-tier mic
input plan). Also `CLAUDE.md` and `AGENT_RULES.md`.

## TDD exemption (stated explicitly)

This plugin is a **throwaway spike**, labeled as such by the user, so it
falls under the exemption in `AGENT_RULES.md` §4. It gets no unit tests. Its
"test" is the manual host matrix in Task 3. None of this code carries into
Phase 1. Phase 1 starts a fresh CMake project with a real test target, and
the TDD loop applies from there.

## Global Constraints

- Plugin category: Instrument (`IS_SYNTH TRUE`, VST3 category `Instrument Synth`) (§3.1, §9.4).
- Format: VST3. AU only if the Logic decision below calls for a Mac build.
- JUCE 8, C++20, CMake (§7).
- The audio thread does no allocation, takes no locks, and makes no blocking calls, even in a spike (`CLAUDE.md`).
- License: GPL-3.0 (§9.2). JUCE 8 is available under AGPLv3/commercial terms. Using it in a GPL-3.0 project is the arrangement Surge XT already uses, so nothing new needs flagging.
- No AI attribution in commits (`AGENT_RULES.md` §7). Ask before pushing.

## Review Focus

These are the conditions most likely to give a misleading test result. Task 3's protocol checks each one.

1. **Bus type mapping.** If an instrument's only input bus gets exposed to the host as a VST3 *main* input instead of an *aux* (sidechain) input, some hosts won't offer it in their sidechain menu. Variant B exists to test this case. Task 2 first checks the JUCE VST3 wrapper source to confirm how JUCE maps bus index to `kMain`/`kAux`. If both variants map the same way, drop one.
2. **Sidechain inactive by default.** A host may load the plugin with the optional bus disabled and only turn it on after the user picks a source. The editor shows bus enabled/disabled and channel count, so "no audio" and "bus off" read differently.
3. **Live mic vs file playback.** Routing a track that plays a file can work while a live, armed/monitored input does not. The matrix tests both.
4. **Mono sidechain.** A mono mic track feeding a stereo bus. The layout check accepts mono, and the passthrough copies channel 0 to both outputs.
5. **Persistence.** Routing that works until the project is saved and reopened isn't usable. The matrix includes a save/reload check.

---

## File structure

```
spikes/phase0-sidechain/
├── CMakeLists.txt          # FetchContent JUCE, two juce_add_plugin targets (A, B)
├── README.md               # one paragraph: throwaway spike, how to build, see results doc
└── src/
    ├── SpikeProcessor.h    # AudioProcessor; bus layout chosen by compile definition
    ├── SpikeProcessor.cpp
    ├── SpikeEditor.h       # text readout: bus state + sidechain peak, 30 Hz timer
    └── SpikeEditor.cpp
docs/
├── phase0-host-test-protocol.md   # Task 3: per-host steps + results table
└── PROGRESS.md                    # decisions, gotchas, final tier decision
```

---

### Task 1: Toolchain check and install (only after the user approves)

**Files:** Modify: `docs/PROGRESS.md` (Environment gotchas)

- [ ] **Step 1:** Run read-only checks: `cmake --version`, `git --version`, then use `vswhere.exe` (under `C:\Program Files (x86)\Microsoft Visual Studio\Installer\`) to look for an MSVC toolset with the "Desktop development with C++" workload, and `ninja --version`.
- [ ] **Step 2:** Report what's present and missing. Install only what the user approved (see decision D3). Use `winget` for CMake and VS 2022 Build Tools, since both are machine-wide installs and the Build Tools download is several GB.
- [ ] **Step 3:** Re-run the checks from Step 1. Expected: CMake >= 3.22 and an MSVC v143 toolset found.
- [ ] **Step 4:** Log every gotcha hit (PATH order, the need for a Developer shell, generator choice) in `docs/PROGRESS.md`, then commit `docs/PROGRESS.md`.

### Task 2: Build the spike plugin (TDD-exempt, throwaway)

**Files:** Create everything under `spikes/phase0-sidechain/`.

**Interfaces:**
- Produces: two VST3 bundles, `HumSynth Spike A.vst3` and `HumSynth Spike B.vst3`, loaded by hand in Task 3.
- Compile definition `HS_SPIKE_VARIANT` = `1` (A) or `2` (B).

- [ ] **Step 1: CMake.** In `CMakeLists.txt`: `cmake_minimum_required(VERSION 3.22)`, then `FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG <latest 8.0.x tag, checked with git ls-remote at build time and logged>)`. Add two `juce_add_plugin` targets that share the four source files:
  - `HumSynthSpikeA`: `PRODUCT_NAME "HumSynth Spike A"`, `PLUGIN_CODE Hsa0`
  - `HumSynthSpikeB`: `PRODUCT_NAME "HumSynth Spike B"`, `PLUGIN_CODE Hsb0`
  - both: `IS_SYNTH TRUE`, `NEEDS_MIDI_INPUT TRUE`, `FORMATS VST3`, `PLUGIN_MANUFACTURER_CODE Hums`, `COMPANY_NAME "HumSynth"`, and `COPY_PLUGIN_AFTER_BUILD` plus `VST3_COPY_DIR` according to decision D6
  - link `juce::juce_audio_utils`. Use `target_compile_features(... cxx_std_20)`. Set `JUCE_WEB_BROWSER=0` and `JUCE_USE_CURL=0`.
- [ ] **Step 2: Check bus mapping in real source.** After the first configure, read the JUCE VST3 wrapper (`modules/juce_audio_plugin_client/` VST3 source, under `build/_deps/juce-src`). Find where `getBusInfo` sets `busType`, and log the result as implementation decision #1 in PROGRESS.md. If bus 0 always becomes `kMain` and later buses become `kAux`, keep both variants. If not, drop the redundant one.
- [ ] **Step 3: `SpikeProcessor`** (`juce::AudioProcessor`):
  - Constructor buses. Variant A: `.withOutput("Output", stereo, true).withInput("Sidechain", stereo, false)`. Variant B: `.withInput("Main In", stereo, false).withOutput("Output", stereo, true).withInput("Sidechain", stereo, false)`.
  - `bool isBusesLayoutSupported(const BusesLayout&) const override`: main output must be stereo. The sidechain bus may be disabled, mono, or stereo. Variant B also accepts its main input in any state.
  - `void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override`: clear the output. If the sidechain bus is enabled and has channels, copy it to the output (mono goes to both channels). Store the block peak in `std::atomic<float> sidechainPeak`. No allocation or locks. Ignore MIDI.
  - Public read-only accessors for the editor: `float getSidechainPeak() const`, `bool isSidechainEnabled() const`, `int getSidechainChannels() const`. Bus state is read from the message thread.
  - Empty state methods and `hasEditor() = true`.
- [ ] **Step 4: `SpikeEditor`.** A 400x160 `juce::AudioProcessorEditor` plus `juce::Timer` at 30 Hz. It draws three lines of text: variant name, `Sidechain bus: enabled/disabled, N ch`, and `Sidechain peak: -xx.x dBFS`. Skipping Frontend Design here: this is a throwaway debug readout, not product UI.
- [ ] **Step 5: Build.** `cmake -B build -S spikes/phase0-sidechain -G "Visual Studio 17 2022" -A x64`, then `cmake --build build --config Release`. Expected: exit code 0, with both `.vst3` bundles under `build/HumSynthSpike*_artefacts/Release/VST3/`. Check the exit code directly. Don't pipe the build through `tail`.
- [ ] **Step 6: Sanity check outside a DAW** (if D5 approves it): run pluginval at strictness 5 on both bundles. Expected: "SUCCESS". This proves the bundle loads and survives bus-layout changes before any DAW time gets spent on it.
- [ ] **Step 7:** Write the `README.md` paragraph (throwaway label, build commands). Review the staged diff and commit: "Add Phase 0 sidechain spike plugin (throwaway)".

### Task 3: Host test protocol and manual testing

**Files:** Create `docs/phase0-host-test-protocol.md`

- [ ] **Step 1:** Write the protocol. Each host from D1 gets its own section with exact click-paths where they can be found in that host's docs. Every host runs the same checks, recorded in one results table (host, version, variant, check, pass/fail, step count, notes):
  1. Plugin shows up as an instrument and loads on an instrument/MIDI track.
  2. A sidechain source selector exists for it. Record where it is and how many steps it takes to reach.
  3. **Track source:** an audio track playing a file gets routed in. The editor shows the bus enabled and a moving peak, and the audio is heard at the instrument's output.
  4. **Live mic source:** an audio track with the mic as its input (armed or monitored, whichever the host needs) gets routed in. Same checks as 3. Record the monitoring setup needed and any extra latency you notice.
  5. Mono source into the stereo bus works.
  6. MIDI still reaches the plugin while the sidechain is routed (the track still behaves as an instrument).
  7. Save, close, reopen: the routing is still there.
  8. Discoverability verdict: could a non-technical user follow a five-step written guide? (yes / with difficulty / no)
- [ ] **Step 2:** The user runs the protocol in each host, because I can't drive DAWs. I fill in the table from the user's reports, and screenshots if they send them.
- [ ] **Step 3:** Run the protocol prose through `/humanizer`, review the staged diff, and commit.

### Task 4: Record the tier decision

**Files:** Modify `docs/PROGRESS.md`

- [ ] **Step 1:** Apply the D4 criteria to the results table and propose a decision: Tier 1, Tier 2, or Tier 1 with Tier 2 as a fallback for specific hosts.
- [ ] **Step 2:** Once the user confirms it, record the decision as a numbered implementation decision with its evidence. Mark both Phase 0 rows done. Set Next action to the start of Phase 1, and add a session log entry.
- [ ] **Step 3:** Run the new prose through `/humanizer`. Apply D7 (what happens to `spikes/`). Review the staged diff, commit, and don't push.

---

## Answers (2026-12-09, plan approved; executing natively)

- **D1:** FL Studio 21 is the only host installed. The matrix is FL Studio on Windows, plus any free evaluation hosts the user chooses to add later.
- **D2:** Logic is out of scope for now. The user does want HumSynth usable in FL Studio (and similar hosts) on macOS, so a Mac rerun of the protocol stays a known open item. That needs a Mac build of the spike.
- **D3:** Nothing to install. CMake 3.29.2, Ninja 1.12.0, VS 2022 Build Tools 17.14 (MSVC 14.44) and Windows SDK 10.0.26100 are already present. JUCE is pinned to 8.0.15, the latest 8.x tag.
- **D4:** Tier 1 if FL Studio passes checks 3, 4 and 7 and setup is manageable.
- **D5:** pluginval approved. Download it into a gitignored `tools/` folder.
- **D6:** (a) build without auto-copy. Explain the copy step to the user when we get there.
- **D7:** Keep `spikes/phase0-sidechain/` in the repo for the Mac rerun.
- **D8:** Built-in mic, Windows default audio settings.

## Decisions needed from the user before starting

- **D1. Which DAWs do you have installed on Windows, and which versions?** §9.4 targets Ableton, Logic, FL Studio and Reaper. Cubase is already confirmed in the doc's sources. Reaper has a fully working free evaluation, so it can be added cheaply if you don't own it. Bitwig and Studio One are optional extras, worth testing if you have them.
- **D2. Logic is Mac-only, and it also doesn't load VST3 at all: it hosts Audio Units only.** So Logic can't be tested on this machine, and testing it would also need an AU build, which has to be compiled on a Mac. Options:
  (a) Mark Logic "untested", decide from the Windows hosts, and re-run the protocol on a Mac before any Mac release.
  (b) Borrow a Mac now. Task 2 then adds `AU` to `FORMATS` and builds there. Note that AU instruments (`aumu`) with sidechain buses are an established pattern in Logic (Logic's own EVOC 20 vocoder works this way), but that's precedent, not a test.
  (c) Treat Logic as a likely Tier 2 host up front.
  I recommend (a). Phase 0's question gets answered for 3 to 4 of the 5 hosts, and the Logic gap is written down as a known risk instead of being guessed.
- **D3. Toolchain.** What I need, none of which I've checked yet:
  - **Git**: present (this repo uses it).
  - **CMake >= 3.22** (JUCE 8's minimum).
  - **Visual Studio 2022 or VS 2022 Build Tools** with the "Desktop development with C++" workload (MSVC v143 and a Windows 10/11 SDK). This is a machine-wide install of several GB.
  - **JUCE 8**: nothing to install. CMake fetches it into `build/_deps`, which is gitignored.
  - Optional: **Ninja** for faster builds, and **pluginval** (D5).
  OK to run read-only checks first, then install whatever's missing with `winget`? Or would you rather install it yourself?
- **D4. Pass bar for Tier 1.** Proposed: Tier 1 if, in every tested host, checks 3, 4 and 7 pass and the discoverability verdict is at least "with difficulty". If a host fails, the default from §9.4 is Tier 1 everywhere it works, with Tier 2 built later only for the failing host(s), and that host noted. Is this the bar you want, or is a single failed host enough to move everything to Tier 2?
- **D5. pluginval sanity check.** pluginval is a small open-source (GPL-3.0) download from GitHub. OK to fetch it into a gitignored `tools/` folder? Or skip it and go straight to DAWs?
- **D6. Where the built VST3s go.** JUCE's default copy target, `C:\Program Files\Common Files\VST3`, needs admin rights. Options: (a) build without auto-copy, and you copy the two bundles there yourself once; (b) run the build from an elevated shell with auto-copy; (c) add `build/.../VST3` as a custom scan folder in each DAW. I recommend (a).
- **D7. What happens to the spike code afterwards.** Keep `spikes/phase0-sidechain/` in the repo as evidence for the decision (recommended: it's small and reruns cheaply on a Mac later, which matters if D2 = a). Or delete it after the decision commit.
- **D8. Test hardware.** Which mic and audio interface will you test with (built-in laptop mic, USB mic, interface)? This doesn't change the build. It goes into the results table, because ASIO vs WASAPI drivers change how live input behaves in some hosts.
