# HumSynth — Architecture & Design Document

**A VST3 plugin that turns hummed melodies into MIDI (notes or chords), with an embedded, chat-controllable synth (Surge XT).**

Status: v0.4 design doc (v0.4: mic input decided by the Phase 0 spike, see §9.4), based on the "solid MVP" scope (monophonic YIN/pYIN pitch tracking, auto key-detection with manual override, diatonic triad/7th chord completion, Surge XT as the sound engine).

---

## 1. Goals and non-goals

**Goals**
- Let a user with no music theory hum into a mic and get a usable MIDI melody, or a fleshed-out chord progression, without manual note entry.
- Show the user what got generated — a read-only, auditionable preview of the take — so they can judge it before exporting.
- Ship a real synth in the box (not just a MIDI-out plugin) so the whole "hum → song idea" loop works without a second instrument track.
- Let a non-technical user shape that synth by typing what they want, in addition to the usual knobs.

**Non-goals for v1**
- Polyphonic humming/singing (chords hummed simultaneously, e.g. throat singing or hummed harmony) — out of scope; input is treated as monophonic.
- Full DAW-replacement sequencing (multi-track arrangement, automation lanes) — HumSynth captures one phrase at a time, not a timeline.
- **In-plugin note editing.** HumSynth is not a piano roll editor and doesn't try to replace the one already in the DAW. It generates a take and shows it to the user; correcting or rearranging individual notes happens after export, in the DAW's own piano roll — or the user just re-hums to regenerate the take from scratch. There's no drag/resize/delete-note UI inside the plugin. See §9.14.
- On-device LLM — v1 assumes an API-based LLM call for the chat panel (see §8), which has privacy and latency implications called out below.
- **Live/real-time performance monitoring.** HumSynth v1 is an offline, hum-then-review workflow: the user hums a phrase, the plugin listens, and once the phrase ends the notes are shown in the take display — not a live pitch-to-synth performance instrument (unlike, e.g., Dubler 2, which is referenced in §9.4 only for its mic-routing precedent, not its live-performance UX). This is confirmed in §9.6 and matters throughout: it's why the pitch tracker's analysis window and the rhythm quantizer's "offline pass over the just-recorded phrase" don't need to hit live-performance latency targets.

---

## 2. High-level architecture

```
                          ┌─────────────────────────────────────────────┐
                          │                 VST3 / JUCE shell             │
                          │  (host sync, transport, MIDI I/O, audio I/O)  │
                          └───────────────┬───────────────────────────────┘
                                          │
        ┌─────────────────────────────────┼─────────────────────────────────┐
        │                                 │                                 │
┌───────▼────────┐               ┌────────▼─────────┐              ┌────────▼─────────┐
│  CAPTURE PATH   │               │   MUSIC ENGINE    │              │   SOUND ENGINE    │
│                 │               │                    │              │                    │
│ Mic in          │──raw pitch──▶│ Pitch→Note          │              │ Surge XT DSP core  │
│ Pitch tracker   │  trace        │ quantizer           │              │ (embedded, GPL3)   │
│ (YIN/pYIN)      │               │                    │              │                    │
│ Tempo tapper /  │──tempo───────▶│ Rhythm quantizer    │              │ Parameter bus      │
│ click track     │               │                    │              │ (normalized patch  │
│ Scale selector  │──key/scale───▶│ Key/scale engine    │──MIDI──────▶│  schema)           │
│ (Auto or manual)│               │ (auto-detect or     │  events      │                    │
│                 │               │  locked)            │              │                    │
│                 │               │                    │              │                    │
│                 │               │ Chord completion    │              │                    │
│                 │               │ engine              │              │                    │
└─────────────────┘               └────────┬────────────┘              └─────────▲──────────┘
                                            │                                    │
                                   ┌────────▼────────────┐                      │
                                   │      TAKE MODEL       │                      │
                                   │  (source of truth:    │──plays back──────────┘
                                   │  note/chord events,   │
                                   │  read-only, replaced   │
                                   │  wholesale on re-hum,  │
                                   │  persisted in host     │
                                   │  session state)        │
                                   └────────┬───────────────┘
                                            │
                                   ┌────────▼────────────┐
                                   │   TAKE DISPLAY        │
                                   │  (JUCE component —    │
                                   │   view + export only)  │
                                   └───────────────────────┘

                                   ┌───────────────────────┐
                                   │   CHAT / LLM PANEL      │
                                   │  NL request → patch diff│──patch diff──▶ Parameter bus
                                   │  (invoked only when the  │
                                   │   user opens the chat    │
                                   │   panel and sends a       │
                                   │   request; async, off      │
                                   │   audio thread)              │
                                   └───────────────────────┘
```

Everything left of "Take Model" is about *getting notes*; everything right of it is about *making them sound like something*. The take model is the seam between the two — it's what the capture pipeline writes into once per take, and it's the only thing that ever emits MIDI to the synth or to the host. It is not edited in place; a new hum replaces it wholesale (§3.5, §9.14).

---

## 3. Module breakdown

### 3.1 Plugin shell (JUCE + VST3)

- **Framework**: JUCE 8, CMake-based build (matches Surge XT's own toolchain, see §7).
- **Plugin category: Instrument** (`kVstInstrumentClass`), confirmed as the right call after further research — see §9.4 for the full reasoning and the mic-input plan the Phase 0 spike settled on. In short: it's a VST3 instrument that opens the microphone itself through the OS audio API when the user clicks a record/mic button (tested working in FL Studio 21, where hosts give instruments no usable audio input), plus an optional audio *sidechain input bus* as a second route for hosts that do pass audio to instruments (the same bus mechanism vocoder-style instrument plugins already use), a main audio *output* bus (the embedded Surge-based synth's rendered audio), and a MIDI event output for drag-and-drop export (§3.5).
- Hosts the audio input (mic, captured by the plugin from the OS audio device, or arriving via the sidechain input bus where the host supports it), the audio output (from the embedded synth), and MIDI output (for dragging a captured phrase onto another track as a `.mid` file, or routing it live to another instrument).
- Reads host transport (tempo, play/stop) when available, but must not *require* it — many users will run this as a standalone-feeling instrument on a track with no tempo set, which is exactly why the plugin has its own tap-tempo control.
- All real-time-unsafe work (pitch analysis smoothing, chord-theory computation, LLM calls, UI updates) happens off the audio thread; the audio thread only ever reads lock-free queues/atomics. This is the single most important real-time constraint in the whole design and should be enforced with a thread-sanitizer pass and a "no allocation on the audio thread" static check in CI.
- **Session persistence.** The plugin implements `AudioProcessor::getStateInformation`/`setStateInformation` to serialize everything needed to fully restore a take when the host project is reopened: the `TakeModel` (notes/chords, take metadata), the key/tempo/quantize settings, and the current `SynthPatch`. Each serialized blob carries a schema-version field from day one, so a later release that changes the `TakeModel` or `SynthPatch` layout can detect and migrate (or at least fail gracefully on) state written by an older version. See §9.7.

### 3.2 Capture path

**Pitch tracker.** For the MVP, implement **YIN** (or **pYIN**, which layers a probabilistic HMM on top of YIN's candidate pitches to reduce octave errors) rather than a neural pitch tracker:
- It's monophonic-appropriate (matches the non-goal above), CPU-cheap enough to run continuously in a plugin, has no model weights to ship, and is well-documented with reference implementations to port/adapt.
- Output per analysis frame (~10–20ms hop): estimated f0, a voiced/unvoiced confidence score, and RMS amplitude. Unvoiced or low-confidence frames are treated as "no note" (important for humming, which has soft onsets/offsets and breathy segments).
- Because capture is offline/hum-then-review (§1, §9.6), the pitch tracker's analysis window is sized purely for accuracy — there's no live-performance latency target to hit.
- **Upgrade path (v2)**: swap in or add a small neural pitch model (e.g. an ONNX-exported CREPE-style or newer lightweight model such as SwiftF0) behind the same interface, for better performance on breathy/quiet humming. Keep the pitch tracker behind an abstract `PitchTracker` interface from day one so this is a drop-in replacement, not a rewrite.

**Note segmentation.** Convert the continuous pitch+confidence stream into discrete note events:
- Onset detection via amplitude rise + pitch stability (a new note starts when confidence goes voiced and pitch stabilizes within a semitone-ish band for N consecutive frames).
- Offset via sustained low amplitude/confidence.
- Pitch value per note = median or mode of the stable f0 region (not the raw per-frame value, which is noisy), converted to the nearest MIDI note number, with the residual cents error kept around for optional pitch-bend/expression use later. This per-note MIDI value is already the pipeline's best estimate of "the note" — see §3.3 for how it's used when scale-snapping is off.
- Very short/spurious segments (below a configurable min-duration, e.g. 60–80ms) are discarded as glitches.

**Tempo tapper / click track.** A tap-tempo control (à la delay-plugin tap tempo): running average of the last N tap intervals with outlier rejection, clamped to a sane BPM range, with a manual numeric override. This tempo drives the *rhythm quantizer* below — it is deliberately decoupled from host tempo because a hummed take frequently won't be in the host's tempo, especially for a user without music theory training. Once a tempo is set (tapped or typed), the user can optionally enable an audible click during capture — a simple internal metronome (à la FL Studio's built-in click), generated by the plugin itself and mixed into the user's monitoring, not dependent on the host's own click. This is opt-in, off by default, since not every user will want to hum against a click. See §9.8.

**Rhythm quantizer.** Once notes are segmented in real time (seconds, samples), quantize their start times/durations to the nearest musical subdivision under the tapped tempo (e.g. nearest 1/16), with a "quantize strength" knob (0% = keep raw timing, 100% = hard snap) so timing feel isn't destroyed by default. This runs after capture, on the buffered take, not per-frame — it's an offline pass over the just-recorded phrase.

### 3.3 Scale/key engine

- **Auto mode (default)**: as notes accumulate during/after a take, maintain a pitch-class histogram and score it against the 24 major/minor key profiles (Krumhansl-Schmuckler style correlation, or a simpler weighted pitch-class matching — either is fine at this scope; Krumhansl-Schmuckler is the more "textbook" choice and easy to unit-test against known melodies). The best-scoring key is used to bias both note-snapping (see below) and chord choices.
- **Manual mode**: a scale selector (key root + mode: major, natural/harmonic/melodic minor, and a handful of common modes — Dorian, Mixolydian, etc. — is plenty for v1) locks the engine to that scale explicitly and disables the auto-detector.
- **Snapping**: when a scale is known (auto or manual), off-scale hummed notes can optionally be snapped to the nearest in-scale pitch — this is what actually helps a non-musician "sound right." This is a global on/off setting the user sets before humming, not a per-note edit — consistent with there being no in-plugin note-editing UI at all (§1, §9.14). To compare snapped vs. raw, the user toggles the setting and re-hums.
- **Snapping off**: the take display simply shows the raw MIDI note that `NoteSegmenter` already resolved (§3.2) — the pipeline's own most-probable-note estimate, unaltered. No additional "which note did they mean" logic runs; the note as detected is the note as shown. See §9.9 for how the chord engine handles this case when it doesn't line up with the current scale.

### 3.4 Chord completion engine

Two output modes, selected by the user before capture:

- **Melody mode**: the segmented, quantized, (optionally snapped) notes go to the take display as-is — one voice.
- **Chord mode**: each note (or each rhythmic "chord slot," e.g. per beat or per detected phrase segment) is treated as a chord *tone* and completed into a full chord using the current key/scale:
  - Default harmonization: build the diatonic triad or 7th chord in the current key whose root, third, or a chord tone matches the hummed note (classic "harmonize the melody note" logic — try to keep the hummed note in an upper voice rather than burying it).
  - **Off-scale/chromatic notes** (scale-snapping disabled and the detected note isn't diatonic, §3.3, §9.9): chord *selection* still uses the nearest scale degree to pick which diatonic chord to build — i.e. the snap-to-scale logic runs internally for chord-choice purposes only — but the melody voice keeps the raw detected pitch exactly as placed in melody mode. This keeps chord mode from having an undefined case while never silently altering the note the user actually hummed.
  - Voicing: simple close-position voicing initially, with an octave/inversion rule to avoid large jumps between consecutive chords (basic voice-leading — minimize total semitone movement between chord to chord).
  - Extras for v1.x: secondary dominants, borrowed chords, and 7th/9th color tones as an "complexity" slider, once the diatonic case is solid.
- Chord mode and melody mode both write into the *same* take data model (§3.5) — chords are just multi-note events at the same start time, so the display, playback, and MIDI-out code don't need separate code paths.

### 3.5 Take model + display (read-only — no in-plugin editing)

HumSynth deliberately does not try to be a piano roll editor. There's no dragging, resizing, deleting, or adding notes inside the plugin — that's the DAW's own piano roll's job, once the take has been exported. The plugin's job stops at: generate a take, let the user hear it, let them get it out (or throw it away and re-hum). See §9.14 for why this was cut from earlier drafts of this doc.

- **Data model (`TakeModel`)**: a plain, serializable list of note events (`{ startTick, durationTick, pitch, velocity, chordGroupId? }`) plus take-level metadata (detected/selected key, tempo, quantize settings). This is the single source of truth for the current take — the capture pipeline is its only writer, and playback/MIDI export are its only readers. Because nothing else ever writes to it, a finished take can be produced as one immutable snapshot and swapped in atomically when capture completes, rather than mutated in place — a re-hum simply replaces the current snapshot wholesale. This also sidesteps the write/UI-edit race that an editable model would need to guard against (compare §9.10, which explains why that concern no longer applies here).
- **Display**: a JUCE custom component — vertical pitch axis, horizontal time axis, host-independent internal transport for playback/looping so the user can audition without pressing play in the DAW. Purely a viewer: no note selection/drag handles, no per-note context menu. If the take isn't right, the correction path is re-hum (discarding and replacing the current take) or exporting and fixing it up in the DAW's own piano roll — not editing it here.
- **Undo**: with no note editing, there's nothing to undo at the take level — "undo" for a take is just re-humming. The plugin's dedicated in-plugin undo control (§9.11) is scoped to synth patch changes only (manual knob turns and chat-applied diffs), not take content.
- **Playback**: the take's note events feed the same MIDI event path that would drive the embedded synth live, so "what you hummed" is what you hear before you export it.
- **Export — MIDI drag-and-drop, matching Scaler 2 / Captain Chords / Cthulhu**: this category of plugin (Scaler 2, Captain Chords, Xfer Cthulhu, and Dubler 2's own "MIDI Capture" instrument plugin) is defined as much by this UX as by anything else — you click-drag a region straight out of the plugin's own window onto a track in the host, and a MIDI clip appears there. Technically this is a native OS drag-and-drop of a temporary `.mid` file, not a special VST3 feature or host API: JUCE exposes this directly via `DragAndDropContainer::performExternalDragDropOfFiles`, so on mouse-drag from the take display, HumSynth writes the current take to a temp `.mid` file and hands it to that call — every major host (Ableton, Logic, FL Studio, Reaper, Bitwig, Studio One) already accepts a dropped MIDI file onto a track, since that's standard OS-level drag-and-drop, not a per-host integration. This is the primary "get my take out of the plugin" path — and now the *only* path back into an editable piano roll, since HumSynth's own display is read-only; live VST3 MIDI output (§3.1) is the secondary path for users who've routed the instrument's MIDI out to another track live rather than dragging a finished take.

### 3.6 Sound engine: embedding Surge XT

- **What it is**: Surge XT is a mature, actively maintained open-source synth (hybrid wavetable/subtractive/FM), GPL-3.0 licensed, built with JUCE and CMake. Source: [surge-synthesizer/surge](https://github.com/surge-synthesizer/surge), project site [surge-synthesizer.github.io](https://surge-synthesizer.github.io/).
- **Embedding approach (confirmed against Surge's own architecture doc)**: Surge's engine and UI are cleanly separated already — `SurgeSynthesizer` (in `src/common`) is the DSP/voice engine, and it talks to the UI only indirectly through `SurgeStorage`, which the architecture doc describes as "a named bag of parameters" (each one a `Parameter` object with type, value, and update semantics). The UI (`SurgeGUIEditor`, in `src/surge-xt/gui`) just reads/writes that same parameter bag and polls it on an idle thread to stay in sync with host/automation changes. Surge even ships a working reference for exactly our use case: **`src/surge-testrunner`**, a "headless host" — an executable that runs the Surge engine with no UI attached at all, currently used by the Surge team for their own debugging/testing. Concretely, this means: instantiate `SurgeSynthesizer`, feed it MIDI note-on/off events and parameter writes through `SurgeStorage`, pull rendered audio from its `process()` call — the same shape `surge-testrunner` already does, and the same seam `surgepy` (Surge's Python bindings) drives from the other side. Net result: this is not a novel integration path we'd be inventing, it's a documented, already-exercised seam. Still worth a short spike early on to read `surge-testrunner`'s actual source once the submodule is pulled in, since "documented in an architecture doc" and "stable public API for a third party" aren't quite the same guarantee — but the risk here is low, not open-ended.
- **Preset browsing**: alongside generating patches from scratch via the manual UI or chat, HumSynth exposes Surge XT's own bundled factory/community preset library as a starting point — a preset browser in the synth panel lets the user load an existing Surge patch, then refine it by knob or by chat ("make this wider") rather than always building a sound from nothing. This is the expected starting point for most non-technical users. See §9.12.
- **Licensing**: since you want this fully open source, the simplest and cleanest choice is to accept Surge XT's GPL-3.0 for the whole plugin. Release the whole HumSynth project under GPL-3.0 too — that's not a compromise, it's the same license family, so there's no tension to manage, no dual-licensing bookkeeping, and no need for the MIT `sst-*`-libraries-only fallback path (that path only earns its complexity if you ever want closed-source distribution, which you've said isn't the goal). GPL-3.0 also fits the spirit of the project well: anyone can inspect, fork, and improve the pitch/chord logic or the synth integration, same as they could with Surge itself.
- **Preset space**: Surge XT patches are already a rich, serializable parameter set (oscillators × filters × envelopes × LFOs × effects). This becomes the target of both the manual UI and the LLM layer below — normalize it into an internal `SynthPatch` struct/schema that mirrors Surge's parameter tree, so both control paths (knob-turning and chat) write to the same place.

### 3.7 Manual synth UI

- Standard multi-panel synth UI (oscillators, filter, envelopes, LFOs, effects) driving the same `SynthPatch` schema as the LLM layer, plus the preset browser described in §3.6. If prototyping shows Surge's own JUCE editor component can be embedded directly, that's the fastest path to a full-featured UI (get Surge's actual UI, verified against the underlying engine, for free); otherwise build a custom UI against the parameter schema. This is a build decision to make early, since it affects how much of Surge's editor code is pulled in versus just its DSP.

### 3.8 LLM chat → synth configuration

This is the "make me a lead like X song" / "make this wider" / "add more voices" feature.

- **When it runs**: the LLM is only invoked on-demand, when the user opens the chat panel and sends a request to change the sound — it is not running continuously, polling, or doing any background work between requests. This bounds the CPU/latency cost to the moment a request is made (see §9.13 for the operational implications of even that bounded cost).
- **Architecture**: a chat panel sends the user's request, plus the *current* `SynthPatch` state (so requests like "make this wider" are relative edits, not from-scratch generations), to an LLM with a function-calling / structured-output schema that mirrors the Surge parameter tree (oscillator type/wavetable, unison voice count & detune, filter type/cutoff/resonance, envelope times, LFO routing, effects sends, etc.). The model returns a **patch diff** (only the parameters it wants to change, with reasons/labels for the UI to show, e.g. "increased unison voices to 5, widened detune, added chorus" so the user sees *what* changed and can undo individual pieces), not a full patch replace — this keeps requests composable ("wider," then "now add more voices," should stack sensibly) and keeps the change auditable/undoable through the plugin's own dedicated synth-patch undo stack (§3.5, §9.11).
- **"Like X song" requests**: the LLM cannot know a copyrighted track's actual synth patch, and shouldn't claim to reproduce one. Frame this explicitly as *stylistic approximation*: the system prompt should instruct the model to reason about the general sonic character associated with that kind of reference (e.g. "detuned supersaw lead," "FM electric piano," "warm analog bass") using its own knowledge, and map that character to Surge parameters — never assert it has reproduced the actual sound. This is both an accuracy issue and a copyright-adjacent framing issue worth being deliberate about in the prompt design and in the UI copy shown to the user (e.g. "Here's my take on that vibe" rather than "recreated").
- **Free-form sound requests** ("make me a bass," "make me something like a violin section," "give me a drum-ish pluck"): same structured-diff mechanism, just starting from a broader palette instruction (oscillator type choice, filter character, envelope shape) rather than a relative tweak. Surge's wavetable + FM + subtractive combination is wide enough to cover the "violins to keys to bass to drums" range asked for, though full acoustic realism (physical modeling of bowed strings, sampled drum transients) is out of reach for a subtractive/wavetable engine — worth setting that expectation with the user: it will produce a *synthesized* violin/drum character, not a sample-accurate one.
- **Real-time safety**: whichever LLM path is used (local or remote, see below), inference is not sample-accurate real-time — it must run fully async off the audio thread, with the UI showing a pending state, and must never block audio rendering while a request is in flight. Patch diffs apply atomically once returned (no partial-parameter audible glitches mid-application) — this argues for building the "apply diff" step as a single lock-free parameter-block swap rather than parameter-by-parameter writes.
- **Model choice — local, small, and open, by default**: given the project is meant to be fully open source, the LLM layer shouldn't quietly depend on a proprietary paid API to function. This task also doesn't need a frontier model — it's a bounded translation job (natural language → a small structured diff against a known parameter schema), which small instruction-tuned models handle well. Recommended default: bundle a **local model run through [llama.cpp](https://github.com/ggml-org/llama.cpp)** (itself open source, MIT-licensed, CPU-friendly, no GPU required), using a small (~3–4B parameter) **permissively-licensed** open-weight model, quantized to GGUF Q4_K_M (roughly 2–3GB on disk):
  - **Phi-4-mini-instruct** (Microsoft, 3.8B, **MIT license**) or **Qwen2.5/Qwen3-3B-Instruct** (Alibaba, **Apache-2.0**) are the cleanest fits license-wise — both are strong at instruction-following and structured output, and neither carries the field-of-use restrictions that Meta's Llama license does (Llama 3.2 3B benchmarks slightly better on tool-calling specifically, but its community license isn't a fully open OSI license, which cuts against "fully open sourced").
  - This makes the whole feature **free to run** (no API key, no per-request cost), **private** (the current patch state and the user's text request never leave their machine), and **license-consistent** with the rest of the GPL-3.0 project.
  - Constrain the model's output with a JSON schema / grammar (llama.cpp supports GBNF grammars for exactly this) so "patch diff" responses are always structurally valid — this matters more than raw model size for reliability here.
  - **Optional escape hatch, not the default**: let advanced users plug in a remote API key (OpenAI/Anthropic/Groq/etc., several of which have free tiers) for snappier or more nuanced responses, behind a settings toggle — but ship fully functional and fully offline out of the box.
- **Privacy note**: with the local-model default, sending "current patch state" + text never leaves the user's machine at all, which sidesteps the consent-framing question entirely for v1. Only if a remote-API option or future audio-in-the-loop feature ("make it sound like *this hum*") is added would that need explicit opt-in and consent framing, since it would send user data off-device.

---

## 4. Data flow summary (one hum → one sound)

1. Mic audio → `PitchTracker` (YIN/pYIN) → continuous (f0, confidence, RMS) stream.
2. `NoteSegmenter` turns that stream into discrete raw note events (pitch, start, duration) as the user hums (optionally against the internal click track, §3.2, §9.8).
3. On phrase end (silence timeout, or user presses stop), the buffered raw notes pass through `RhythmQuantizer` (using tapped tempo) and, if enabled, scale-snapping (using the `KeyEngine`'s auto-detected or user-selected scale). If snapping is off, the raw detected pitch is kept as-is (§3.3).
4. If **Melody mode**: quantized notes are written into the `TakeModel` as one immutable snapshot for the take (§3.5).
   If **Chord mode**: each quantized note additionally passes through the `ChordEngine`, which expands it into a chord-tone group in that same snapshot, using the nearest-scale-degree rule for chord selection when the note itself is off-scale (§3.4, §9.9).
5. User reviews the take in the **Take Display** (read-only), auditioning playback through the embedded **Surge XT** engine. If it's not right, they re-hum — there's no in-plugin note editing (§3.5, §9.14).
6. When satisfied, the user drags the take out to the DAW's own piano roll (or uses live MIDI out) to get it onto a track, where the DAW's own editing tools take over (§3.5).
7. Independently, the user shapes the *sound* either via the manual synth UI (including loading a Surge factory/community preset, §3.6) or the **chat panel** (invoked only on an explicit request, §3.8), both of which write to the same `SynthPatch` that Surge's engine reads. Patch changes (not take content) are covered by the plugin's own dedicated undo (§3.5, §9.11).
8. The current take (`TakeModel`), its settings, and the current `SynthPatch` are all persisted into the host project via `getStateInformation`/`setStateInformation` (§3.1, §9.7), so closing and reopening the project restores everything as left.

---

## 5. Threading & real-time constraints

| Component | Runs on | Notes |
|---|---|---|
| Mic capture, then pitch tracking and note segmentation | Device callback thread (capture only) → background thread (analysis after Stop) | The device callback only copies samples into a pre-allocated take buffer (60 s max): no allocation, no locks. YIN and segmentation run over the finished buffer on a background thread, which fits hum-then-review (§9.6) and keeps the real-time path trivial. Changed in v0.4 with plugin-owned capture (§9.4). |
| Rhythm quantization, chord theory, key detection | Message/background thread, triggered on phrase-end | Not real-time critical; can allocate freely. Produces one immutable `TakeModel` snapshot per take, swapped in atomically for the message thread/UI to read — there's no in-place mutation of a live model, so there's nothing to race against (§3.5, §9.10, §9.14). |
| Take display, synth-patch undo stack | Message thread | Standard JUCE component threading; read-only take viewer plus the plugin's own dedicated undo control (§3.5, §9.11) — scoped to synth patch changes only, separate from host undo. |
| Surge XT audio rendering | Audio thread | This is Surge's own real-time-safe rendering path; parameter changes must be applied via whatever lock-free parameter-set mechanism Surge exposes (confirm exact mechanism against current Surge source — this is an implementation detail to verify, not assume). |
| LLM chat requests | Network/background thread, fully async, invoked only per explicit user request (§3.8, §9.13) | Never touches the audio thread directly; writes a patch diff into a lock-free "pending patch" slot the audio thread swaps in between blocks. |

---

## 6. Suggested project structure

```
humsynth/
├── CMakeLists.txt
├── third_party/
│   └── surge/                  # git submodule: surge-synthesizer/surge
├── src/
│   ├── plugin/                 # JUCE AudioProcessor, VST3 entry points, state (de)serialization
│   ├── capture/
│   │   ├── PitchTracker.{h,cpp}        # YIN/pYIN, behind an abstract interface
│   │   ├── NoteSegmenter.{h,cpp}
│   │   ├── TempoTapper.{h,cpp}
│   │   ├── ClickTrack.{h,cpp}           # optional internal metronome during capture
│   │   └── RhythmQuantizer.{h,cpp}
│   ├── theory/
│   │   ├── KeyEngine.{h,cpp}            # auto key-detection + manual scale
│   │   └── ChordEngine.{h,cpp}          # diatonic harmonization + voicing
│   ├── model/
│   │   └── TakeModel.{h,cpp}            # source-of-truth note/chord data for the current take, versioned serialization, immutable per snapshot
│   ├── ui/
│   │   ├── TakeDisplayComponent.{h,cpp} # read-only take viewer + playback + drag-to-export (no note editing)
│   │   ├── SynthPanelComponent.{h,cpp}  # includes Surge preset browser
│   │   ├── ChatPanelComponent.{h,cpp}
│   │   └── UndoController.{h,cpp}       # dedicated in-plugin undo, scoped to synth patch history only
│   ├── synth/
│   │   ├── SurgeEngineAdapter.{h,cpp}   # wraps Surge's core DSP
│   │   └── SynthPatch.{h,cpp}           # normalized parameter schema, versioned serialization
│   └── llm/
│       ├── LlmClient.{h,cpp}            # async API calls
│       └── PatchDiffApplier.{h,cpp}
└── tests/
    ├── pitch_tracker_tests/    # known-frequency synthetic signals
    ├── key_engine_tests/       # known melodies → expected key
    ├── chord_engine_tests/     # known progressions → expected voicings, incl. off-scale note handling
    ├── state_persistence_tests/ # round-trip TakeModel/SynthPatch through getState/setState
    └── patch_diff_tests/       # LLM output schema validation (mocked LLM)
```

---

## 7. Toolchain

- **Framework**: JUCE 8, C++20.
- **Build**: CMake (matches Surge XT's own build, simplifying the submodule integration).
- **Testing**: a plain unit-test target (Catch2 or JUCE's own UnitTest class) exercising the pitch tracker against synthetic sine-sweep/hum-like test signals, the key/chord engines against known melodies with known "correct" answers, state persistence round-tripping, and the LLM patch-diff parser against a mocked LLM response — none of this requires audio hardware or a DAW, so it's fully testable in CI.
- **CI real-time check**: a thread-sanitizer or static-analysis pass specifically checking the audio callback path for allocation/locking, since that's the easiest way to introduce audible glitches later without noticing in normal testing.

---

## 8. Phased roadmap (matches the "solid MVP" scope)

**Phase 0 — Mic-routing spike (do this before Phase 1, not as part of it)**
A minimal, throwaway JUCE/CMake instrument plugin — no pitch tracking, no take display, no synth, just a `BusesProperties`-declared sidechain audio input bus wired straight through to the main output (on the order of tens of lines of real logic). Build it as a loadable VST3 and manually test, by hand, whether and how each target host (Ableton, Logic, FL Studio, Reaper) lets a user route a mic or track into that sidechain bus on an *instrument*. This answers the one open question from §9.4 that depends on host behavior rather than on code we control — Tier 1 (native sidechain bus) vs. Tier 2 (Dubler-style standalone app + virtual MIDI) — and it's deliberately kept separate from Phase 1 so a bad answer here doesn't mean unwinding work already built on top of an untested assumption. Output of this phase is a decision, not a shippable feature: which tier the rest of the roadmap is built against.

**Phase 1 — Capture core (no synth yet)**
YIN pitch tracker → note segmenter → tempo tapper/click → rhythm quantizer → `TakeModel` + read-only take display + MIDI drag-out export + basic session persistence (`getStateInformation`/`setStateInformation` with a versioned schema from the start), MIDI-out only (host's own instrument for sound). No note-editing UI to build here — that scope is cut (§9.14) — which simplifies this phase to capture → display → export. Fully testable/verifiable without Surge integration at all — good first real milestone, built on whichever mic-input tier Phase 0 confirmed.

**Phase 2 — Theory layer**
Key engine (auto + manual scale selector) with scale-snapping as a global capture-time setting; chord completion engine (diatonic triads/7ths + basic voice-leading, including the off-scale-note chord-selection rule from §3.4/§9.9) with a mode switch between melody/chord, chosen before capture.

**Phase 3 — Sound engine**
Surge XT embedded, `SynthPatch` schema defined (versioned, persisted), manual synth UI with factory/community preset browsing and its own dedicated undo, take playback routed through it.

**Phase 4 — LLM layer**
Chat panel, patch-diff schema + function-calling prompt design, async apply pipeline invoked only on explicit user request, "stylistic approximation" framing for song-reference requests, diffs recorded in the plugin's synth-patch undo stack.

**Phase 5 — Polish**
Voice-leading refinements, secondary dominants/borrowed chords as a complexity slider, pitch-bend/expression capture from raw cents error, exportable presets, embedded-vs-custom UI decision finalized for Surge.

---

## 9. Resolved decisions (previously open questions)

### 9.1 Surge headless API — resolved
Confirmed against Surge's own `doc/Surge Architecture.md`: the engine (`SurgeSynthesizer`, in `src/common`) and UI (`SurgeGUIEditor`, in `src/surge-xt/gui`) only talk to each other through `SurgeStorage`, a plain parameter bag. Surge ships `src/surge-testrunner`, a headless (no-UI) executable used by the Surge team for exactly this kind of direct engine access, and `surgepy` (Surge's own Python bindings) drives the same seam from the other side. This is a documented, already-exercised integration path, not something to prototype from scratch — see §3.6 for the updated write-up. Remaining task: read `surge-testrunner`'s actual source once the submodule is pulled in, to pin down the exact `process()`/parameter-write call shapes — a short spike, not an open design risk.

### 9.2 GPL-3.0 distribution — resolved
You want this fully open source, so: release the whole plugin under GPL-3.0, matching Surge XT's own license. No dual-licensing, no MIT `sst-*`-only fallback needed — that path only mattered for a closed-source future, which isn't the goal here. See §3.6.

### 9.3 LLM provider/hosting — resolved
Default to a **local, free, permissively-licensed small model** (Phi-4-mini-instruct, MIT, or Qwen2.5/3-3B-Instruct, Apache-2.0) run through llama.cpp (MIT-licensed) at Q4_K_M quantization (~2–3GB), constrained to valid JSON via a GBNF grammar. Free to run, private by default (nothing leaves the user's machine), and license-consistent with the rest of the GPL-3.0 project. A remote-API option can exist later as an opt-in "faster/smarter" toggle, but isn't the default. See §3.8.

### 9.4 Mic input routing, revised — staying an Instrument; plugin-owned mic capture chosen after Phase 0

Correcting course from the previous version of this doc: HumSynth should ship as an **Instrument** plugin, not an audio effect — that's both what you want and, on closer research, the right category for something meant to sit on its own track with a piano-roll UI and drag-and-drop MIDI export, matching the actual reference products for "MIDI drag-and-drop instrument plugin":

- **Scaler 2** and **Captain Chords** — instrument-category chord/MIDI tools with an embedded piano roll (Captain Chords) and drag-out-to-track MIDI export (Scaler 2) — confirmed as real, existing features.
- **Vochlea Dubler 2** — the closest existing product to HumSynth itself (voice → MIDI). Its own solution to "how does mic audio get into an instrument plugin" is worth taking seriously since it's a shipped, cross-DAW-tested product: Dubler runs mic capture in a **standalone companion app**, entirely outside the DAW's audio graph, and sends the result to the DAW as MIDI over virtual MIDI ports. Its plugin component ("Dubler MIDI Capture") is explicitly an **Instrument plugin, not an audio effect** — confirmed across Vochlea's own Ableton and Logic setup guides — and it doesn't take audio in at all; it just connects to the already-running standalone app over IPC and displays/records the MIDI stream, which the user can then drag into the timeline. This sidesteps DAW audio-routing quirks entirely by never asking the DAW to route live audio into a plugin in the first place. (Note: Dubler is referenced here purely for this mic-routing/plugin-category precedent — HumSynth does not adopt Dubler's live-performance UX; see §9.6.)
- Separately, a Steinberg forum thread confirms VST3 **instruments can and do have sidechain audio input buses** in practice — a user's Arturia-style instrument offered a sidechain option automatically in Cubase once loaded via a proper VST3 wrapper (their earlier failure was a VST2-only host wrapper stripping the extra bus, not a VST3 or host limitation). This matches a broader precedent worth naming directly: **vocoder-style instrument plugins** are a well-established category built exactly this way — an instrument that also declares an audio sidechain input (the "carrier"/modulator signal) alongside its main output. So a mic-input sidechain bus on an instrument is not a novel or fragile idea; it's a known, working VST3 pattern, just with per-host UI discoverability that varies (confirmed clean in Cubase; not independently confirmed here for Ableton/FL/Logic/Reaper's instrument case specifically, versus their well-documented effect-sidechain case).

**Recommended plan, combining both precedents into two tiers:**

1. **Primary path — native VST3 sidechain input bus on the instrument.** Declare an optional audio input bus on the `AudioProcessor` (JUCE supports arbitrary bus layouts including this). In-DAW, the user assigns their mic/vocal track as that bus's source the same way they'd assign a sidechain-compressor trigger — same mental model, one plugin instance, no companion app to run. This is the default, simplest experience, and is the right thing to prototype and test directly against Ableton, Logic, FL Studio, and Reaper *before* any other code is written (Phase 0 of the roadmap, §8) specifically because host support *is* the open variable here, not the VST3 spec.
2. **Fallback path — Dubler-style standalone capture + local IPC**, built only if Tier 1 testing turns up a host where instrument-sidechain routing is genuinely unusable or too confusing for the target (non-technical) user. A small standalone HumSynth Capture app grabs the mic directly via the OS audio API (bypassing the DAW's audio graph entirely, exactly like Dubler) and streams pitch/note data to the plugin instance over local shared memory or a loopback socket. This guarantees a working path on every host at the cost of an extra running process — a real UX cost, which is why it's a fallback, not the default.

This keeps the "instrument with a piano roll and drag-and-drop MIDI export" identity you want, gives a fast default path that should work on modern hosts out of the box, and has a proven fallback in reserve rather than an unproven one.

**Phase 0 outcome (2026-12-17): plugin-owned mic capture is the primary path.** Testing in FL Studio 21 on Windows ruled out Tier 1 as the default. The Channel Rack offers no audio input to instrument plugins, and Patcher activates the input bus but passes digital silence. A third option was then tested and works: the instrument opens the mic itself through the OS audio API (WASAPI shared mode on Windows), only on an explicit click, with no companion app. A spike (Spike E) showed live mic levels inside FL while FL kept playing on its own ASIO driver and on a non-ASIO device, ran two instances on one mic at once, closed the device on stop and on project close, and didn't reopen it on project load. Full evidence is in `docs/PROGRESS.md` and `docs/phase0-host-test-protocol.md`.

The plan is now:

1. **Primary: the plugin captures the mic itself.** Device picker and start/stop in the plugin UI. The device is opened only when the user starts capture and closed when they stop, close the editor, or unload the plugin. The device callback only copies samples into a pre-allocated lock-free FIFO; analysis runs off that thread.
2. **Secondary: the host sidechain input bus**, kept for hosts that do pass audio to instruments. It's cheap to keep and avoids the clock issue below.
3. **Tier 2 (standalone capture app) is no longer planned.** It stays as a documented fallback if plugin-owned capture fails on a target platform.

Known limits of plugin-owned capture: the mic runs on its own clock, separate from the host's, so captured audio isn't sample-aligned with the host timeline. That's fine for the offline hum-then-review flow (§9.6), but anything synced to playback would need resampling or drift handling. The UI must make it obvious when the mic is open, since plugins rarely open it themselves. macOS (CoreAudio, and the host app's microphone permission) is untested, as are hosts other than FL Studio 21.

### 9.5 Will we be training our own pitch-recognition model?
No — and there's no need to. The MVP pitch tracker (§3.2) is YIN/pYIN, a classical DSP algorithm (no training, no weights, just a documented signal-processing procedure to implement). The v2 neural upgrade path mentioned in §3.2 (CREPE, Spotify's Basic Pitch, or a newer lightweight model like SwiftF0) also doesn't require training from scratch: these are already open source with published pretrained weights, trained on large labeled pitch datasets by their original authors — the work there is exporting/quantizing an existing model (e.g. to ONNX) and writing the C++ inference glue, not building a training pipeline or collecting your own labeled humming data. Training a custom model would only become worth considering much later, if pretrained models demonstrably underperform on humming specifically (as opposed to singing/speech, which is what most of these models are trained on) — and even then, fine-tuning an existing open model on a small humming-specific dataset would come well before training one from scratch.

### 9.6 Capture mode — resolved: offline, hum-then-review, not live performance
Confirmed: HumSynth v1 is not a live pitch-to-synth performance instrument. The flow is hum a phrase → the plugin listens → once the phrase ends, notes are shown in the take display for review. This matters architecturally in a few concrete ways: the pitch tracker's analysis window (§3.2) only needs to be tuned for accuracy, not live-performance latency; the rhythm quantizer and chord engine (§3.2, §3.4) are explicitly offline passes over a buffered take, which is now the confirmed design rather than an assumption; and Dubler 2's relevance to this doc (§9.4) is strictly as mic-routing/plugin-category precedent, not as a UX model to follow. Updated throughout §1 and §3.2.

### 9.7 Session/state persistence — resolved: yes, and versioned from day one
Confirmed: the user's take (notes/chords, key/tempo/quantize settings) and the current synth patch must survive closing and reopening the host project — this was an outright gap in v0.1 and is now a first-class requirement. Implementation: `AudioProcessor::getStateInformation`/`setStateInformation` serialize the `TakeModel` and `SynthPatch`, each carrying a schema-version field so future format changes can be detected and migrated rather than silently corrupting old projects. This is called out explicitly in Phase 1 of the roadmap (§8) rather than deferred, since retrofitting versioned serialization after the schemas have shipped is much more painful than building it in from the start. See §3.1, §3.5.

### 9.8 In-capture timing guide — resolved: optional internal click track
Confirmed: the plugin will offer an audible click during capture, generated internally (like FL Studio's built-in click) rather than depending on the host's own metronome, so it works even when the plugin isn't synced to host tempo. Off by default, toggled on by the user once a tempo is set (tapped or typed). See §3.2, §9.

### 9.9 Chord engine behavior when scale-snapping is off — resolved
When snapping is off, the take display keeps whatever `NoteSegmenter` resolved as the note — that's already the pipeline's most-probable-pitch estimate for that segment, and no further "which note did they mean" logic runs on top of it (§3.3). This fully resolves the melody-mode case. For chord mode, where a diatonic-harmonization rule otherwise has no defined output for a genuinely off-scale note, the resolution is: chord *selection* (which diatonic triad/7th to build) uses the nearest scale degree internally, but the melody voice itself always keeps the raw detected pitch — chord choice snaps, the note you hummed doesn't. See §3.3, §3.4.

### 9.10 Concurrency between background capture writes and the UI — explained, and mostly moot after §9.14
Originally: rhythm quantization, key detection, and chord theory (§3.2–3.4) run on a background thread and write their results into the same model that an editable Piano Roll UI would read from and edit on the message thread. Without coordination, a background-thread write landing at the same moment as a user drag/delete in the UI would be a data race — at best it corrupts the undo stack's view of what changed, at worst it's a crash or silently lost edit. This was the same class of problem the doc already takes seriously for the *audio* thread (§3.1), just one level up, between a background worker thread and the UI/message thread. Now that in-plugin note editing has been cut (§9.14), the specific race — background write vs. concurrent user edit — no longer exists, because nothing ever edits the model after capture. The remaining, simpler requirement is just: a completed take is built as one immutable snapshot and handed to the message thread/UI as a single atomic swap (e.g. via JUCE's `AsyncUpdater` or `MessageManager::callAsync`), so the UI never observes a half-written take. See §3.5, §5.

### 9.11 Undo scope — resolved: dedicated in-plugin undo, scoped to synth patch changes only
Confirmed: rather than relying on (or trying to hook into) the host's own undo system, HumSynth has its own undo control inside the plugin UI. With in-plugin note editing cut (§9.14), there's no take-level state left to undo — the only "undo" a take needs is re-humming, which just replaces the current snapshot. So this dedicated undo control's actual scope is synth patch changes, from both manual knobs and chat-applied diffs, as one history local to the plugin instance. This still sidesteps the fact that host undo generally only tracks plugin instantiation/removal/automation, not what happens inside a plugin's own UI. See §3.5, §3.8.

### 9.12 Surge preset browsing — resolved: included
Confirmed: the manual synth UI includes a browser for Surge XT's existing factory/community presets, so users can start from an existing patch and adjust it (by knob or by chat) rather than only ever generating a patch from scratch. See §3.6, §3.7.

### 9.13 LLM invocation scope and operational cost — resolved and flagged
Confirmed: the LLM is invoked only when the user explicitly opens the chat panel and sends a sound-change request — it is not running continuously or polling in the background, which bounds its CPU/latency cost to that moment rather than making it an ongoing background load. Worth flagging as an implementation-phase concern rather than a design gap: even a single on-demand inference burst from a local 3–4B model can be a real CPU/thermal spike on the same machine running the DAW, especially on modest laptops with other plugins already loaded, so the chat UI should show a clear pending/in-progress state and the request should be treated as a deliberate, user-initiated action (not fired on every keystroke or debounced automatically) — this is a testing/UX item for Phase 4, not an architecture change.

### 9.14 In-plugin note editing — cut from scope
Reconsidered and cut: earlier drafts of this doc had HumSynth's piano roll as a fully editable buffer (drag/resize/delete/add notes, a per-note undo stack, ghost-note snap suggestions the user accepts or rejects). That's scope creep against what HumSynth is actually for — it isn't trying to replace the piano roll editor already built into every DAW, and building a second, competing one is real surface area (drag/resize hit-testing, note-level undo, selection/multi-edit, keyboard shortcuts) for a job the DAW already does well. HumSynth's actual job is narrower and clearer: turn a hum into notes, and let the user judge and export the result. So: the plugin now shows the generated take (read-only, auditionable via playback) and gets it out via MIDI drag-and-drop or live MIDI out (§3.5); if a take isn't right, the fix is to re-hum, not to fix individual notes in place; and any real editing (moving a note, fixing a rhythm, splitting a chord) happens after export, in the DAW's own piano roll, which is a better tool for that job anyway. This simplifies several things that were previously open concerns: there's no note-level undo to design (§9.11 now only covers synth patch changes), the background-writer-vs-UI-edit race in §9.10 no longer applies since nothing edits the model after capture, and Phase 1 of the roadmap (§8) is smaller — capture → display → export, no editor to build. See §1, §3.3–§3.5, §4, §5, §6, §8.

---

## Sources consulted

- [Surge Synth Team | The SST Libraries](https://surge-synth-team.org/sst-libraries/) — sst-* library purposes and licenses (MIT tuning-library vs GPL3 components).
- [surge-synthesizer/surge on GitHub](https://github.com/surge-synthesizer/surge) — Surge XT license (GPL-3.0), CMake/JUCE build, Python bindings as evidence of engine/UI separation.
- [Surge Synth Team FAQ](https://surge-synthesizer.github.io/faq/)
- [Surge Architecture.md (surge-synthesizer/surge)](https://github.com/surge-synthesizer/surge/blob/main/doc/Surge%20Architecture.md) — `SurgeSynthesizer`/`SurgeStorage`/`SurgeGUIEditor` separation, `src/surge-testrunner` headless host.
- [surge-synthesizer/surge-python](https://github.com/surge-synthesizer/surge-python) — `surgepy` Python bindings as further evidence of the engine/UI seam.
- General background on YIN/pYIN and neural alternatives (CREPE, SwiftF0, Spotify's Basic Pitch) for the pitch-tracking upgrade path noted in §3.2, and on their pretrained/open-weight nature (§9.5).
- [BentoML: Best Open-Source Small Language Models](https://www.bentoml.com/blog/the-best-open-source-small-language-models) and [LocalAIMaster: Small Language Models Guide 2026](https://localaimaster.com/blog/small-language-models-guide-2026) — small open-weight model comparison (Phi-4-mini, Qwen2.5/3, Llama 3.2 3B) for the LLM chat layer, §3.8/9.3.
- [Ableton: Sidechaining a third-party plug-in](https://help.ableton.com/hc/en-us/articles/209775325-Sidechaining-a-third-party-plug-in) and [FL Studio sidechain routing guide](https://ringmodsidechain.com/tutorials/sidechain-routing-in-fl-studio-complete-guide) — general sidechain-routing patterns referenced in §9.4.
- [Vochlea Dubler 2 setup guides (Ableton](https://vochlea.com/tutorials/setting-up-with-ableton-live), [Logic)](https://vochlea.com/tutorials/setting-up-with-logic-pro-x) and [FAQ](https://vochlea.com/faq) — the standalone-app-plus-virtual-MIDI architecture and "Instrument, not effect" plugin category that informed the Tier-2 fallback plan in §9.4 (referenced only for mic-routing precedent, not live-performance UX — see §9.6).
- [Steinberg Forums: Sidechain Input for VST3 instruments](https://forums.steinberg.net/t/sidechain-input-for-vst3-instruments/735104) — confirms VST3 instruments can carry a sidechain audio input bus in practice (Cubase), informing the Tier-1 plan in §9.4.
- [AudioCipher: Scaler 2 vs Captain Chords](https://www.audiocipher.com/post/scaler-2-vs-captain-chords) — confirms Scaler 2's MIDI drag-and-drop and Captain Chords' embedded piano roll as real, existing reference features for §3.5.
