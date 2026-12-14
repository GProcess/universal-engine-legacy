# Universal Engine development instructions

- Write source code, comments, documentation, and commit messages in English.
- Read the [contribution standards](CONTRIBUTING.md) and check Git status before editing. Preserve
  existing user changes and keep the diff focused on the assigned task.
- Check the [architecture overview](docs/architecture/overview.md) and its linked ADRs and
  specifications before changing contracts or introducing a dependency. Obtain owner approval for
  foundational changes and unresolved design decisions before implementation. Decide routine
  details within accepted contracts.
- Keep the C++23 core portable. Follow the repository's naming, formatting, ownership, and error
  handling conventions. Implement concrete use cases with the simplest design that meets their
  requirements.
- Review the [threat model](docs/security/threat-model.md) for security-sensitive changes. Identify
  permissions and trust boundaries, validate inputs, and account for resource usage and failure paths.
- Update the relevant documentation and [capability catalog](docs/capabilities.md) when behavior or
  support changes. Follow the
  [visual documentation standard](CONTRIBUTING.md#visual-and-interactive-documentation).
  Use the [roadmap](ROADMAP.md) for sequencing, the catalog for current status, and the
  [Capability Atlas](docs/vision/capability-atlas.md) for prospective domains.
- Prefer one delivery per task. Run focused local configure, build, and test presets and
  `git diff --check`. Review new files separately and report actual results, skipped checks, and blockers.
- Apply [DOC001](docs/design/DOC001.md) and the [impact checklist](CONTRIBUTING.md#documentation).
  Record affected IDs and scoped evidence or explain why readers and contracts are unaffected.
  Run `python3 -B -m unittest discover -s tools/docs` and `python3 -B tools/docs/validate.py`
  (use `python` on Windows). Report warnings, review limits and pending integration evidence.
- Use comprehensive hosted CI and independent Chat review. Obtain explicit owner approval
  for consequential design changes and merges. Require authorization for Git actions. One
  task approval may cover commit, push and PR creation together. Authorize publication separately.

## Autonomous execution

- Execute approved tasks autonomously without routine questions.
- Reuse accepted decisions and existing evidence.
- Choose the simplest safe implementation.
- Resume from [project state](docs/PROJECT_STATE.md). Refactor incrementally in small usable
  slices. Integrate Runtime and Registry before simplifying them against demonstrated needs.
- Keep experimental hosting independent of persistent audit. Defer full audit qualification
  while keeping every operation that requires unavailable evidence closed.
- Maintain comprehensive, structured, visual, offline documentation for people and LLMs.
- Do not repeatedly inspect unchanged files or rerun valid checks.
- After two unsuccessful attempts, change strategy.
- Document and defer blocked nonessential items.
- Continue independent work rather than blocking the entire task.
- Never weaken security requirements.
- Escalate only consequential unresolved decisions or hard blockers.
- Stop once acceptance criteria are satisfied.
- Keep progress updates and reports concise.
