# Roadmap

## Current state and release milestone

M0 delivers a [standalone system diagnostic](docs/guides/start.md#try-the-cli).
The first release remains [v0.1.0](docs/releases/v0.1.0.md) on Windows x64 and Linux x64.
The [completed foundations](#initial-work-items) include the portable contracts, native
reads, runtime lifecycle and [in-process dispatch](docs/architecture/registry.md).

**Next delivery** — Exercise one native System read through the existing secured Runtime and
Registry in a trusted integration test. Verify refusal and shutdown alongside success before
considering simplification. Keep the public listener limited to hello.

## Implementation phases

- **M0 · Local System CLI** — Read system information with the caller's permissions using
  `universal local system info`. [Local verification](docs/evidence/README.md#m0-local-checks)
  covers the standalone command.
- **M1 · Secure Foreground Engine** — Follow the [security sequence](#security-sequence)
  for identity, authorization and trusted host integration. Exercise native shutdown now.
  Qualify audit separately before exposing protected controls.
- **M2 · Local IPC** — Authenticate peers over Named Pipes and Unix Domain Sockets.
  Qualify framing, limits, restricted JSON-RPC, compatibility and transport security.
- **M3 · Functional Client** — Expose authorized discovery, system reads and runtime controls
  through the daemon client. Add JSON output and configuration.
- **M4 · Release 0.1.0** — Complete end-to-end testing, fault injection, security review,
  sanitizer and fuzzing checks, performance baselines, portable packaging and documentation.
  Require owner approval before release.
- **M5+ · Continuous Expansion** — Expand general-purpose computing, execution,
  integration and orchestration across domains and platforms. The [Capability Atlas](docs/vision/capability-atlas.md)
  maps possibilities, the catalog records implementation status and the runtime registry
  exposes the bindings visible to each caller.

```mermaid
flowchart LR
    accTitle: Delivery sequence from local diagnostic to ongoing expansion
    accDescr: The standalone CLI comes first. Experimental hosting and IPC feed the functional client. Audit qualification gates release alongside client coverage.
    m0["M0 Local CLI"] --> m1["M1 Experimental host"] --> m2["M2 Local IPC"]
    m1 --> audit["Required audit qualification"] --> m4
    m2 --> m3["M3 Client"] --> m4["M4 Release 0.1.0"] --> more["M5+ Expansion"]
```

## Initial work items

| Task | Scope | Status |
| --- | --- | --- |
| 007 | Foundation Design Specification | Completed through PR #2 |
| 007.1 | Foundation Design Supplement | Completed through PR #3 |
| 008 | Error and Result Contracts | Completed through PR #4 |
| 009 | System Provider Contracts | Completed through PR #5 |
| 010 | Native System Provider | Completed through PR #6 |
| 011 | Runtime Lifecycle | Completed through PR #7 |
| 012 | Registry and provider activation | Completed through PR #8 |
| 012.1 | Documentation and traceability | Completed through PR #9 |

Keep later numbering flexible and adjust the order using reviewed requirements and actual
dependencies. Expand the [Capability Catalog](docs/capabilities.md) and validation as features land.
Use [open design questions](docs/architecture/overview.md#open-design-questions) to identify decisions
needed before implementation and [subsystem tracks](docs/vision/subsystems.md) to plan later work.

## Security sequence

[DD006 H17](docs/design/DD006.md#dd006-h17) sets the following order. All implementation
requires [gate resolution](docs/security/verification.md) and separate authorization.

| Task | Scope and acceptance boundary | Dependency and status |
| --- | --- | --- |
| 013.0 | Specification, traceability, evidence and offline checks only | Integrated in [PR #10](docs/evidence/README.md#push-35) |
| 013.1 | Portable identity, host association, restrictive grants and Authority adapter. Negative tests with simulated evidence only | Integrated via [PR #11, push #40](docs/evidence/README.md#push-40) |
| 013.2 | Joint enforcement, wait lifetime, activation, aggregate and publication ordering. Deterministic races and critical review without client mutations | Integrated and qualified for controlled portable reads in [PR #12, push #43](docs/evidence/README.md#push-43) |
| 013.3 | Persistent audit, proof, loss and recovery. Fake sinks and native storage tests without exposed controls | [Typed journal and inert admission](docs/security/audit.md#implementation-boundary) implemented under [24 decisions](docs/design/013.3.md). Qualification is incomplete. Windows persistent audit is disabled and its qualification is deferred. |
| 013.4 | Trusted host integration, native process profile, audited controls, safety stop and lifecycle tests | [Experimental foreground](docs/guides/start.md#experimental-foreground), qualification pending |

The [approved sequencing revision](docs/decisions/0011-first-release-and-implementation-strategy.md)
supersedes strict completion of 013.3 before experimental 013.4 and M2 work. Foreground
startup and version exchange can proceed together without storage. Full audit qualification
is deferred. Client handlers, configuration and release qualification remain open.
