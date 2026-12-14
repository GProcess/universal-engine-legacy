# Resume Universal Engine development

Universal Engine is an Apache-2.0 general-purpose computing, integration and orchestration
engine. The [vision](../README.md) spans domains and platforms. The [Atlas](vision/capability-atlas.md)
maps possibilities. Use the [catalog](capabilities.md) for what works today.

Keep the portable C++23 core small, fast and maintainable. Bound resource use, validate
input, verify native identity, deny by default and preserve least privilege through cleanup.
Follow [AGENTS](../AGENTS.md) and [contribution standards](../CONTRIBUTING.md) for English
content, visual documentation, review and authorization.

## Where work stands

- **Implemented** — Local system diagnostics, portable Runtime, Registry and Security,
  experimental current-user hosting and optional hello on Windows and Linux x64.
  See [architecture](architecture/overview.md) and [local checks](evidence/README.md#host-decoupling).
- **Functional gap** — Hello returns a protocol version. No daemon client discovery,
  System reads or Runtime controls are exposed. Configuration and packaging remain open.
- **Qualification gap** — [Audit](security/audit.md) is optional for experiments. Linux
  storage requires private local ext4 when selected. Windows durability remains unresolved.
  Official startup stays closed. See [security gates](security/verification.md) and
  [v0.1.0 readiness](releases/v0.1.0.md#release-readiness).

## Next delivery

Follow the [roadmap](../ROADMAP.md) and [sequencing revision](decisions/0011-first-release-and-implementation-strategy.md).
Exercise one native read in a trusted, secured Runtime and Registry integration test,
including denial and cleanup. Simplify only where that exercise demonstrates a need.
Keep protected operations closed without their required evidence.

## Reproduce locally

Follow the [build guide](guides/start.md) for toolchains and optional features. From the
root in a Linux shell or x64 MSVC developer PowerShell run the following. Substitute
`python` on Windows and repeat the CMake and CTest commands with `release`.

```sh
git status --short --branch
cmake --preset debug -DUNIVERSAL_AUDIT=OFF -DUNIVERSAL_IPC=OFF
cmake --build --preset debug
ctest --preset debug --output-on-failure
python3 -B -m unittest discover -s tools/docs
python3 -B tools/docs/validate.py
git diff --check
```

Try the [experimental host](guides/start.md#experimental-foreground) as an ordinary user.
Review new files separately. Trace requirements and evidence via the [offline index](metadata/README.md).
