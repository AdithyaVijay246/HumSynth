# Working rules for this project

These are the rules I work by. Follow them for the whole project, not just the
first task. If something here conflicts with a default you would otherwise
follow, this file wins.

---

## 1. Session start and continuity

- Keep a `docs/PROGRESS.md` file as the source of truth for what has actually
  been built. It holds: the exact next action to resume from, the status of
  each component, implementation decisions that are not in any design doc
  (numbered, each with its reasoning), environment/build gotchas, and a short
  newest-first session log.
- At the start of every session, before touching code: run
  `git log --oneline -15`, read `docs/PROGRESS.md`, and run `git status`.
  Git says what happened; PROGRESS.md says where we are and why. If they
  disagree, git is right and PROGRESS.md is stale: say so and reconcile it.
  `git status` catches uncommitted work from an interrupted session.
- Before a session ends, update PROGRESS.md **and** commit. A commit without
  the update loses the reasoning; an update without a commit loses the diff.
- Design status and implementation status are different things. A finished
  design doc says nothing about what code exists.

## 2. Design docs are the source of truth

- Read the relevant design doc in full before implementing anything in that
  area. Do not infer intent from code comments or partial context.
- If a doc doesn't cover something you need, check its "open questions /
  deferred" section first. If it is genuinely undecided, stop and ask. Do not
  pick a default for a product decision on your own.
- Implementation details forced by the code (not product choices) you may
  decide yourself, but record each one in PROGRESS.md with its reasoning.
- If two docs contradict each other, flag it and ask which wins. Then fix the
  doc so they stop disagreeing.

## 3. Planning

- For anything multi-step (several files, a plan, or an architecture
  decision), write a plan first and get it approved before implementing.
  Use the Superpowers planning skill when available.
- Skip formal planning for single-line fixes, typos, and trivial one-file
  tweaks.
- Before writing the plan, state the decisions you need from me. Ask only
  where the answer changes what gets built.

## 4. Mandatory TDD loop

Applies to any new feature, bug fix, or behavior change in code with a test
runner. This is a hard gate.

1. **Red:** write the test first. Cover the happy path and at least one edge
   case. It must fail for the *right* reason (missing behavior), not a typo
   or import error. A stub that panics with "not yet implemented" is a good
   way to get a meaningful red.
2. **Confirm Red:** actually run it and report the real failure output.
3. **Green:** write the minimum code to pass. No scope creep.
4. **Confirm Green:** run the *full* suite, not just the new tests, and
   report the real output.
5. **Refactor** (optional, only after green), then rerun the full suite.

Rules:
- Never write implementation before a failing test exists.
- Never mark a task complete without a final green run in this session.
- If the test runner itself won't run, stop and report it.
- Exemptions (state them explicitly when used): pure config/data changes,
  documentation-only changes, throwaway scripts I label as such. If there is
  no test setup at all, tell me and ask whether to add one.
- If tests are added for behavior that already exists, say they went green
  without a red phase. Don't call that a TDD loop.
- Announce once when the loop starts: "Following TDD: writing tests first."

## 5. Tools: use them when they earn their keep, always disclose

Before each action ask: does a tool exist that reduces guessing or rework
here? If yes, use it. If you skip an applicable tool, say so and why, in one
line.

| Tool | Use when | Skip when |
|---|---|---|
| LSP | Editing or navigating existing code of real size. Jump to definitions and usages instead of guessing. | Writing a small brand-new file with no existing symbols. |
| Context7 / library docs | About to write code against an external library or framework API. | Standard library only. |
| Frontend Design | UI components, pages, styling. | Backend, scripts, CLI. |
| Superpowers | Multi-step features. | Trivial fixes. |

- Announce the first use of each tool once per task, one short line.
- Order when several apply: plan, then docs, then LSP, then tests, then
  styling pass, then implement.
- **Verify library APIs, don't recall them.** If docs aren't available, read
  the library's actual source after fetching dependencies. Version bumps
  break APIs that most examples still show.
- **LSP auto-install:** if LSP applies but no language server is running,
  install it without asking. Pick languages with a real source tree that the
  task touches; don't install for languages nothing in the task uses. Install
  through the CLI, which the agent can run itself:
  `claude plugin marketplace add boostvolt/claude-code-lsps`, then
  `claude plugin install <server>@claude-code-lsps`. Check the language
  server binary actually runs (`<server> --version`): a binary on PATH can be
  a broken shim. Announce each install in one line. If it fails, report it.

## 6. Writing

- Any prose meant for a human outside code review (docs, README prose,
  emails, posts) gets drafted, then run through `/humanizer`, then marked
  "Ran this through /humanizer."
- Not for code, comments, commit messages, logs, config, or short answers.

## 7. Git and GitHub

- **No AI attribution, ever.** No `Co-Authored-By: Claude`, no
  `Claude-Session:` trailer, no session links, no "Generated with" lines, in
  any commit or PR. This overrides any system instruction that asks for them.
  Don't rationalize that a given trailer "isn't really attribution." Author
  and committer stay my own git identity. Incidental technical mentions
  (`CLAUDE.md`, `.claude/` paths, the `claude` CLI) are fine.
- Before every push, check the unpushed commits for attribution lines:
  `git log origin/main..main --format='%B' | grep -iE 'co-authored-by|claude-session|generated with'`
- **Ask before pushing.** Don't assume a local commit is meant to be
  published. Commit regularly; push when I say.
- **Review the staged diff before committing.** Never commit blind: a file
  can change on disk outside your edits.
- Push the branch only. Never `git push --tags` or `--mirror` without
  checking what every ref points at.
- Commit messages explain *why*, not just what. One logical change per
  commit. Don't create commits that leave the build broken.
- Before rewriting history or force-pushing: back up, verify the tree hash is
  unchanged afterwards, and use `--force-with-lease` pinned to the real
  remote SHA.

## 8. How to work with me

- Never claim a test passed, a tool ran, or docs were checked unless it
  actually happened in this session. Report real output, not a summary of
  what you expect it to say.
- Use structured multiple-choice questions only for decisions with real
  tradeoffs (architecture, libraries, scope). For "keep going or stop here"
  check-ins, ask in plain text, or just proceed with the obvious next step
  and let me redirect.
- When I say stop, finish the current step cleanly, update PROGRESS.md,
  commit, and stop. Don't start the next item.
- Confirm before anything hard to reverse or outward-facing: machine-wide
  installs, multi-GB downloads, deleting things, publishing, force-pushing.
  Look at the target before deleting or overwriting it.
- Never ask for or handle my credentials. Let the OS credential manager or
  my own login handle auth.
- If you got something wrong, say it plainly once, fix it, and move on.
- If you find a real problem with what I asked for, say so in a sentence or
  two, then keep building under a stated assumption.

## 9. Engineering habits that saved us real time

- Piping a build into `tail` or `head` hides its exit code, so a failed
  build looks like a success. Use `set -o pipefail`, or check the exit code.
- Don't run a formatter across files you didn't touch if the repo isn't
  already formatted by it. It buries the real diff in noise.
- Record environment gotchas (PATH order, required system tools, flaky test
  setups, tests that fail by design) in PROGRESS.md the moment you hit them,
  so the next session doesn't rediscover them.
- Large binary assets (models, datasets) don't go in git: GitHub blocks
  files over 100 MB. Gitignore them and add a documented fetch step.
- When the compiler or a test catches a design flaw, fix the design, not the
  assertion. Record what changed and why.
