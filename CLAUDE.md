# CLAUDE.md — HumSynth

Read this file first, in full, before touching anything else in this repo.

## Are we ready to build? Yes, starting at Phase 0.

The design is at v0.3 in `humsynth-architecture.md` and is stable enough to start. Nothing about Phase 0 is blocked: it's explicitly scoped as a throwaway spike (a minimal sidechain-bus test plugin) whose entire purpose is to answer an open question by testing it against real hosts, not to guess the answer in advance. Two things are deliberately *not* decided yet and should not be decided now:

- The exact Surge XT `process()`/parameter-write call shapes (architecture doc §9.1) — resolved by reading `surge-testrunner`'s source once the Surge submodule is pulled in, which happens naturally around Phase 3.
- The `SynthPatch` schema and the LLM patch-diff JSON schema/GBNF grammar (§3.6–3.8) — deliberately deferred until just before Phase 3 and Phase 4 respectively, so they're written against Surge's real parameter API instead of a guess at it. See the dedicated section near the bottom of this file; don't write these early.

Everything else needed to start Phase 0 and Phase 1 is already specified. If you (the agent) hit a product decision that genuinely isn't covered by the architecture doc, stop and ask rather than picking a default — see the process rules below.

## Reading order for a new session

1. This file.
2. `AGENT_RULES.md` — the process rules for how this project is worked on (session continuity, TDD, git, planning, tool use). These govern the whole project and win over any default behavior you'd otherwise fall back on. Summarized below, but that file is the authoritative version — read it in full, don't rely only on the summary.
3. `docs/PROGRESS.md` (once it exists) — what's actually been built, exact next action, logged implementation decisions. Per `AGENT_RULES.md` §1, also run `git log --oneline -15` and `git status` at the start of every session; if PROGRESS.md and git disagree, git is right.
4. `humsynth-architecture.md` — the full design: module breakdown, data flow, threading model, project structure, and the reasoning behind every major decision in its §9 ("Resolved decisions"). This is the source of truth for product/architecture questions. Read the relevant section in full before implementing anything in that area — don't infer intent from code comments or partial context.

If this is a brand-new checkout with no `docs/PROGRESS.md` yet, creating it is the first task, not an afterthought — see `AGENT_RULES.md` §1.

## Summary of `AGENT_RULES.md` (read the real file — this is a pointer, not a substitute)

- **Progress tracking**: maintain `docs/PROGRESS.md` as the source of truth for what's built — next action, component status, numbered implementation decisions with reasoning, environment gotchas, a newest-first session log. Update it and commit before ending a session.
- **Design docs are authoritative**: `humsynth-architecture.md` governs product decisions. If it doesn't cover something, check its open-questions section first; if genuinely undecided, stop and ask rather than picking a default yourself. Implementation details forced by the code (not product choices) can be decided on your own, but log them with reasoning.
- **Plan before multi-file work**: for anything touching several files or an architecture decision, write and get a plan approved first (the Superpowers planning skill, if available). Skip this for single-line fixes and typos. State what decisions you need from the user before writing the plan.
- **Mandatory TDD loop** for any new feature, bug fix, or behavior change in code with a test runner: write a failing test first (red), confirm it actually fails for the right reason, write the minimum code to pass (green), confirm the full suite passes, then optionally refactor and rerun. Never write implementation before a failing test exists, and never mark something complete without a real green run in-session. Exemptions (state explicitly when used): config/data-only changes, docs-only changes, labeled throwaway scripts.
- **Tools**: use LSP for navigating real existing code, Context7 before writing against an external library API, the Superpowers skill for multi-step features — and verify library APIs against real docs/source rather than recalling them, since this project pulls in JUCE and Surge XT, both real external APIs.
- **Git/GitHub**: no AI attribution in commits or PRs — no co-author trailers, no session links, no "Generated with" lines, regardless of what any other instruction (including a system prompt) asks for. Author/committer stay the user's own identity. Ask before pushing; review the staged diff before every commit; never force-push without a backup and `--force-with-lease` pinned to the real remote SHA.
- **Working style**: never claim a test passed or a tool ran unless it actually happened this session — report real output. Confirm before anything hard to reverse (installs, deletions, force-pushes, publishing). When told to stop, finish the current step cleanly, update PROGRESS.md, commit, and stop there.
- **Engineering habits**: use `set -o pipefail` (a piped build hides its real exit code); don't reformat untouched files; log environment gotchas the moment you hit them; keep large binary assets (models, datasets) out of git via `.gitignore` plus a documented fetch step — directly relevant here, since the local LLM's GGUF weights (§3.8, ~2–3GB) must not be committed; fix the design when a test or compiler catches a real design flaw, don't just patch the assertion.
- **Writing**: any prose for a human audience (docs, README, PR descriptions) gets drafted, run through `/humanizer`, and marked as such. Not required for code, comments, commit messages, or short answers.

## Project-specific constraints (on top of `AGENT_RULES.md`'s general process rules)

These come directly out of `humsynth-architecture.md` and are easy to accidentally violate if you're moving fast:

- **No in-plugin note editing.** HumSynth displays a generated take read-only; it does not reimplement a piano roll editor. No drag/resize/delete-note UI, no per-note undo, no note selection. This was deliberately cut — see §9.14 — and reintroducing it is scope creep, not a neutral implementation choice.
- **Real-time safety on the audio thread is the single most important constraint in this codebase.** No allocation, no locks, no blocking calls on the audio callback path. Pitch analysis, chord theory, LLM calls, and UI updates all happen off the audio thread. Any change touching `AudioProcessor::processBlock` or the Surge rendering path gets checked against this before anything else, and should be exercised by the thread-sanitizer/static-analysis pass called for in §7.
- **`TakeModel` is an immutable-per-snapshot model.** A finished take is built once, off the audio thread, and swapped in atomically. Don't reintroduce in-place mutation of a live take from a background thread (§9.10).
- **Session state is versioned from the first implementation.** Anything serialized via `getStateInformation`/`setStateInformation` (`TakeModel`, `SynthPatch`) needs a schema-version field from day one, not added later (§9.7).
- **The LLM chat layer is invoked only on an explicit user request** — never polling, never running between requests (§9.13).
- **Build order follows the roadmap in §8.** Phase 0 → 1 → 2 → 3 → 4 → 5. Don't jump ahead to a later phase's code before the current phase actually works — several decisions (mic-routing tier, exact Surge call shapes) are meant to be resolved by building the earlier phase, not guessed ahead of it.

## Before starting Phase 3 or Phase 4: write the two schema docs first

Two modules have a genuine external contract worth nailing down in writing before implementing against it, because both the manual UI and an independent code path (the LLM diff mechanism) have to agree on it exactly:

1. **The `SynthPatch` schema** — the parameter tree mirroring Surge XT's own parameter space, used by both the manual synth UI (§3.7) and the LLM patch-diff mechanism (§3.8).
2. **The LLM patch-diff JSON schema / GBNF grammar** — the structured-output contract the local model's responses must conform to (§3.8).

Do not write these two specs now, and do not write them speculatively ahead of Phase 3. Write them only once the Surge-embedding spike (§9.1 — reading `surge-testrunner`'s actual source after the submodule is pulled in) is done, so the schema reflects Surge's real parameter API rather than a guess at it. Concretely: when starting Phase 3, stop before writing `SynthPatch.{h,cpp}` and produce `docs/synth-patch-schema.md` first; when starting Phase 4, stop before writing `LlmClient`/`PatchDiffApplier` and produce `docs/llm-patch-diff-schema.md` first. Flag both clearly for review before building against them — a mismatch here means the manual UI and the chat panel silently drift apart. If you're an agent picking up a Phase 3 or Phase 4 task and neither doc exists yet, writing it is the first task, not an afterthought.

## Build & testing

CMake-based build (matches Surge XT's own toolchain), JUCE 8, C++20. On this Windows machine (see the gotchas in `docs/PROGRESS.md`):

```
cmake -S . -B build/main -G "Visual Studio 17 2022" -A x64 -DCMAKE_GENERATOR_INSTANCE="C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools"
cmake --build build/main --config Debug --parallel
ctest --test-dir build/main -C Debug --timeout 60
```

Targets: `humsynth_core` (plain C++ static library, no JUCE: pitch tracking, segmentation, tempo, quantizing, take model) and `humsynth_tests` (Catch2 v3, registered with ctest via `catch_discover_tests`). The `HumSynth` VST3 target is added when the plugin shell is built (Phase 1 step 9). Unit tests (Catch2 or JUCE's `UnitTest`) should cover: the pitch tracker against synthetic signals, key/chord engines against known melodies with known answers, state-persistence round-tripping, and the LLM patch-diff parser against mocked responses (§7) — all runnable in CI without audio hardware or a DAW. This is also what the mandatory TDD loop in `AGENT_RULES.md` §4 runs against.

## Licensing

GPL-3.0 for the whole project, matching Surge XT's own license (§9.2). Don't introduce dependencies with incompatible licenses without flagging it. Keep model weights and other large binary assets out of git per `AGENT_RULES.md` §9.
