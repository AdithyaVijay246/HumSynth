# HumSynth progress

This file tracks what has actually been built. The design lives in
`humsynth-architecture.md`. If this file and `git log` disagree, git is right
and this file is stale.

## Next action

**Phase 0: mic-routing spike** (architecture doc §8, §9.4). Build a throwaway
JUCE 8 / CMake VST3 instrument with an optional sidechain audio input bus that
passes straight through to the main output. Then test by hand whether each
target host lets a user route a mic or track into it. The plan is waiting on
user approval and on answers to its open questions before anything is
installed or written.

## Component status

| Component | Phase | Status |
|---|---|---|
| Mic-routing spike (sidechain test plugin) | 0 | Not started |
| Mic-input tier decision (Tier 1 vs Tier 2) | 0 | Not started |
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

None yet. Number them here as they're made, each with its reasoning.

## Open items

1. **Design doc conflict, LLM hosting.** Architecture §1 lists "On-device LLM"
   as a non-goal and says v1 assumes an API-based LLM call. §3.8 and §9.3 make
   a local llama.cpp model the default, with a remote API as an opt-in extra.
   §6 also describes `LlmClient` as "async API calls". Working assumption:
   §9.3 wins because it is the later, explicitly resolved decision. The user
   still has to confirm this, and then §1 and §6 need fixing. It doesn't block
   anything until Phase 4.

## Environment gotchas

Record these the moment they come up.

1. **Git line endings (Windows).** `core.autocrlf` is on in this checkout, so
   `git add` warns "LF will be replaced by CRLF" for every text file. The
   repo stores LF and the working copy gets CRLF. That's harmless for now.
   If line-ending churn starts showing up in diffs, add a `.gitattributes`
   rather than changing the global git config.

## Session log

### 2026-12-09
- Ran the session-start routine on a brand-new repo with no commits.
- Created this file and a `.gitignore` for JUCE/CMake that also ignores
  `*.gguf` weights and build directories, then made the initial commit.
- Drafted the Phase 0 plan for user approval. No code yet.
