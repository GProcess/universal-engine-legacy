# Platform architecture and support

**Accepted architecture** · v0.1.0 implementation planned

[ADR 0007](../decisions/0007-platform-architecture.md) sets the platform direction.
The [System Provider specification](system-provider.md) defines the portable interface and the
Task 010 native mappings. PR #6 integrated the native component.

## Implementation boundaries

- Define minimal platform interfaces per domain for concrete needs. Organize implementation files
  by domain, with native implementations selected through CMake. Localize conditional preprocessing.
- Prefer the C++ standard library, followed by native APIs or justified established dependencies.
  Share POSIX behavior only when its semantics are genuinely common. Document meaningful platform
  differences and limitations. Use `std::filesystem` with native adaptations and safe conversions.
- Keep native platform types inside platform-specific implementations. Portable domain contracts
  must remain independent of native platform types. Detect platform features at compile time or
  runtime as needed.
- Adapt execution profiles to restricted platforms. Report unsupported operations and known
  reasons. Implement a capability only where its documented effects and guarantees can be met.

**Target platform boundary.** Shared domain contracts feed minimal native interfaces. CMake selects
the appropriate implementation. Shared contract tests check common behavior and native tests check
platform differences. The diagram does not prescribe a file layout or backend class design.

```mermaid
flowchart LR
    accTitle: Target platform implementation boundaries
    accDescr: A shared domain contract uses a minimal platform interface. CMake selects a native implementation and tests validate common behavior and platform differences.
    domain["Shared domain contract"]
    interface["Minimal platform interface"]
    selection["CMake selects implementation"]
    windows["Native Windows implementation"]
    linux["Native Linux implementation"]
    tests["Shared contract and native platform tests"]
    domain --> interface
    interface -->|Build-time selection| selection
    selection --> windows
    selection --> linux
    tests --> domain
    tests --> windows
    tests --> linux
```

## Support and validation

| Dimension | Evidence it requires |
| --- | --- |
| Source portability | The source configures and builds with the target toolchain. |
| Behavioral portability | A shared contract has verified semantics on each named target. |
| Capability availability | A provider can offer the operation on the current system with applicable conditions met. |
| Tested support | A named feature, platform, architecture, and release or commit have recorded validation. |

Develop first on Windows while progressively validating portable behavior on Linux. Start on
x86-64. Add ARM64 and other architectures according to feasibility and requirements. Introduce
cross-compilation when a target needs it. Combine shared contract tests with native tests and run
them on actual target environments where possible.

| Feature | Windows x64 | Linux x64 |
| --- | --- | --- |
| Bootstrap CLI and version API | Verified in Debug and Release CI | Verified in Debug and Release Ubuntu CI |
| [Local System CLI](../evidence/README.md#m0-local-checks) | Local MSVC Debug and Release | Local GCC Debug and Release on Fedora 44 WSL2 |
| Native C++ System Provider | Local Debug and Release, Windows x64 with MSVC | Local Debug and Release, Fedora 44 WSL x64 with GCC |
| [DD004 lifecycle](runtime.md#lifecycle-and-ownership) | Local MSVC x64 Debug and Release | Local GCC x64 Debug and Release on Fedora WSL |
| Foreground daemon and configuration | Experimental host, configuration planned | Experimental host, configuration planned |
| Local IPC and JSON-RPC profile | Experimental Named Pipe hello | Experimental Unix socket hello |
| [DD005 registry](registry.md) and System Provider activation | Local MSVC x64 | Local GCC x64 on Fedora WSL |
| Daemon logging-level control and graceful shutdown | Planned for v0.1.0 | Planned for v0.1.0 |
| Production identity, grants and security audit | Planned for v0.1.0 | Planned for v0.1.0 |

See the [capability catalog](../capabilities.md#current-capabilities) for bootstrap evidence and
individual capability status. Native System Provider evidence covers Task 010's real platform
reads and synthetic tests. [Post-merge CI #21](https://github.com/GProcess/universal-engine/actions/runs/48982510119)
verified ten CTests per configuration after PR #6.

PR #7 integrated Task 011. Both hosts exercise Debug and Release with
`AUTO` and Debug with `OFF`. The lifecycle tests use controlled components, real threads, a real
steady-clock expiry, deterministic clock readings and isolated allocation failures. No daemon,
production authorization or release qualification is implied.

PR #8 integrated Task 012. See the [CI ledger](../evidence/README.md#integration).
Debug and Release AUTO exercise the native registry path.
Debug OFF exercises the same controlled policies and providers without SystemNative.
See [DD005 verification](registry.md#verification) for the limits of this evidence.
Planned rows have feature validation pending. macOS, BSD, Android,
iOS, embedded systems, and additional platforms and architectures remain feasibility targets with
no verified support recorded. Update the matrix as combinations are validated. A build establishes
source portability for its configuration. Restricted targets may offer a subset of features.

## Planned daemon qualification

Under [G3](../design/DD006.md#dd006-g3), reject elevated/root or incompatible profiles
with an explicit diagnostic, including unknown mandatory facts. Evaluate Windows token
elevation and type, integrity, groups and privileges. Evaluate Linux real, effective and
saved UIDs, effective, permitted and ambient capabilities and relevant namespaces.
No account name, single field or nonzero UID suffices. No automatic privilege drop,
elevation or intentional identity change beyond scoped inspection and restoration.
Qualify process profile, [storage](../security/audit.md) and IPC peers independently
per platform. Official profiles await [approval](../security/verification.md).

The [local portable checks](../evidence/policy.md) exercise structural SID and scoped UID
values in the same Windows process. [PR #11](../evidence/README.md#push-40) also passed Ubuntu x64.
Track [local coordination checks](../evidence/enforcement.md) separately. Native evidence
for both systems remains open. Security can be built with SystemNative disabled.

## Experimental process profiles

The owner approved these restricted profiles for [foreground testing](../guides/start.md#experimental-foreground)
only. [Process inspection](../../apps/cli/profile.cpp) issues a bootstrap principal scoped
to one composition. Process evidence cannot mint a client context. Unknown required facts
fail closed. No identity refresh, peer or endpoint assurance is claimed.

- Linux requires matching nonzero real, effective, saved and filesystem IDs within each
  UID and GID set, zero effective, permitted, inheritable and ambient capabilities, no
  seccomp or NoNewPrivs, initial user namespace inode 4026531837 and a single NSpid matching
  getpid. The owner approved current mount and PID scope with verified private ext4 for audit storage after
  ordinary Fedora WSL access to PID 1 namespace handles failed. This assumes genuine procfs
  and establishes no equivalence to PID 1. Supplementary groups and undetectable confinement
  remain outside the check.
- Windows requires a valid process SID, primary medium token, no thread impersonation,
  elevation, enabled Administrators group, UIAccess, AppContainer or restricting SIDs.
  Only change notification, shutdown, undock, working set increase and time zone privileges
  are eligible. Prior filtering requires limited elevation type with deny-only Administrators.
  No privilege is enabled. The profile does not establish NTFS durability.
