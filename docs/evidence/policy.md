# Task 013.1 local review

Uncommitted 0.0.1 working tree based on `ec1bd207932d3d104fece5c6a6f076ade3893161`.
HEAD and origin/main matched the [integrated specification](README.md#push-35).
GitHub comparison with main returned identical after direct Git network access failed.
Independent review, hosted CI, integration and subsequent push evidence are pending.

The [18 decisions](../design/013.1.md) affect host developers and security reviewers.
[Contract and lifetime](../security/authorization.md#portable-policy-contract),
[threats](../security/threat-model.md#portable-policy-boundary), build dependencies,
[catalog](../capabilities.md), navigation and [remaining gates](../security/verification.md)
changed. The CLI, native provider, Runtime, public Registry semantics, protocol, Atlas,
release targets and supported platforms have no new behavior.

## Local checks

Windows x64 build 26300, Intel family 6 model 141, MSVC 19.51.36260, CMake 4.2.3, Ninja 1.13.2, Python 3.14.10.
Run at checkout root in the x64 developer environment. Expect all enabled suites to
pass and optional targets to disappear when disabled.

| Configuration | Procedure and result |
| --- | --- |
| Debug and Release | For each of `debug` and `release`, run `cmake --preset <mode>`, `cmake --build --preset <mode>`, `ctest --preset <mode>`. Both configured, built and passed 24/24 |
| Security OFF | `cmake -S . -B build/security-off -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DUNIVERSAL_SECURITY=OFF` with native AUTO. Passed 21/21 |
| Portable | `cmake -S . -B build/security-portable -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DUNIVERSAL_SECURITY=ON -DUNIVERSAL_SYSTEM_NATIVE=OFF`. Passed 21/21 |

For separate directories use `cmake --build <directory>` and
`ctest --test-dir <directory> --output-on-failure`. The first OFF command passed literal
PowerShell variable names and failed configuration. Quoting the two options fixed it.
Inspected generated Ninja targets and link lines. OFF omits Security. Portable omits
SystemNative and the three native tests. CLI retains only Core among engine libraries.

### Scoped assertions

All evidence is simulated. The [fixture](../../tests/security/check.hpp) counts factory
calls and individual reads. The real System aggregate is nonvirtual. Its five section calls
and the single [bound method](../../src/system_registry.cpp) establish the tested path.

| CTest suite and scenarios | Scoped DD006 evidence |
| --- | --- |
| [security_identity](../../tests/security/identity.cpp) ID-01–04, CTX-01–04 | B1–B4, B8, B11 and SEC-INV-01/03. Canonical values, admission, cross-instance refusal, deterministic slot reuse and retention. The gate blocks inside committed provider work while another client remains eligible |
| [security_policy](../../tests/security/policy.cpp) POL-01–12, INT-01 | C1–C11, D2/D6/D11 and SEC-INV-02/06/07/12. Real DD005 calls, membership, zero collection and factory counts on refused paths, exact metadata, hidden siblings, code filtering and startup. Runtime IDs tested only as denied policy input |
| [security_allocation](../../tests/security/allocation.cpp) LIM-01–02 | D10/H11 and SEC-INV-11. Exact simultaneous ceilings, separate list maxima, checked overflow, ordinary allocation failure at state construction, retry, allocation-free slot and decision paths in the probe |
| Existing suites and [build matrix](../../CMakeLists.txt) INT-02 | Generic Registry and native regression only |

No portable mechanism was used to force OS mutex failure. Fatal lock loss remains a
review-only path. WSL enumeration returned access denied. Linux execution is pending.
No sanitizer preset exists and no tooling was installed. No native credentials, production
restrictions, IPC, concurrent effect or publication ordering, targeted wakeup, audit or
control qualification. OBS-01 through OBS-12 remain open. No daemon readiness claim.

## Measurements

Run `build/release/universal_security_allocation_tests.exe --measure` after the Release
build with `/O2 /Ob2 /DNDEBUG`. Final local series, single thread, steady clock arithmetic means. Ordinary scalar
operator new calls and requested bytes on the measuring thread are totals per row.
Construction includes review and Registry creation, excluding plan assembly and teardown.
Stress uses 256 synthetic bindings and contracts, 256 direct grants, 256 inspect keys,
4,096 nested names and exactly 1 MiB of text. The separate limit test removes all 256
grants. Baseline uses six reads and 1,521 policy text bytes.

| Operation | Samples | Mean ns | Allocations | Requested bytes |
| --- | ---: | ---: | ---: | ---: |
| Baseline construction | 50 | 13,942 | 5,250 | 978,400 |
| Stress construction | 5 | 5,707,980 | 52,545 | 12,485,255 |
| Admit, acquire, invalidate and release | 10,000 | 121.02 | 0 | 0 |
| Owner OS invoke decision | 10,000 | 230.71 | 0 | 0 |
| Other OS invoke decision | 10,000 | 16.80 | 0 | 0 |
| Owner aggregate invoke decision | 10,000 | 1,563.29 | 0 | 0 |
| Other aggregate invoke decision | 10,000 | 16.41 | 0 | 0 |
| Trusted Registry uptime | 10,000 | 356.52 | 0 | 0 |
| Secured Registry uptime including lease | 10,000 | 2,713.07 | 0 | 0 |

Warm dispatch used identical fake uptime values and exact selection after one call per host.
Checksum 430,000. Release sizeof in bytes was 128 for Entry, 8,672 for State including
64 optional slots and 24 each for Context and Lease. Heap requests include temporaries
and exclude direct allocator APIs and over-aligned allocation. Live heap, peak memory,
RSS, tail latency, load and power were not measured. No threshold or release inference.

Scope review found that removing explicit absence knowledge also needs to close any
covering short authorization, even when there are zero bindings. Added that closure,
tested both outcomes and reran all configurations. The table uses the final build.

## Documentation checks

From the checkout root, `python -B -m unittest discover -s tools/docs` passed 33 tests.
`python -B tools/docs/validate.py` and its `--format json` form reported 53 documents,
2,410 links, 516 nodes, zero errors and two existing warnings. The first ledger test
incorrectly expected no historical warning. It now checks for that warning. The first
index pass needed a document node alongside the new evidence record.

Lookup with `--lookup 013.1-A1`, `--lookup 013.1-B8` and `--lookup security_allocation`
resolved forward and reverse edges. Of 297 detailed decisions, DD001–DD005 and DOC001
retain 28, 21, 15, 40, 42 and 24. DD006 retains 109. The new cycle has 10 A-group and
8 B-group decisions with 18 selected A and 18 unselected B options. Compared all 170
historical index rows, DD006 headings and alternatives, 11 ADRs and the full ledger
prefix to HEAD. Historical CSVs and schema v1 are unchanged. The local Git comparison
confirmed the supplied PR #10 diff totals. Job results come from the supplied review.

Ran `git diff --check` and inspected new files separately for content, whitespace and
final newlines. Historical vote dates and raw local series remain unavailable.
Rendering and text equivalents for 16 diagrams still need review. No visual changed.
Print, keyboard and assistive-technology checks were outside this run.

## Review follow-up

Local corrective tree on `feat/security-identity-policy` at reviewed head
`c34fce6ded431d71271e29362abc42ba0769e844`. The original checks and measurements
above describe the earlier implementation. This follow-up affects test maintainers
and trusted host authors. The public API, capability inventory, version, CI policy and
release claims are unchanged. Independent re-review and hosted verification are pending.

### R1 · Allocation instrumentation

Inspected the [Ubuntu Release job](https://github.com/GProcess/universal-engine/actions/runs/49126949337/job/151120832618)
from branch push #37. GNU 15.2.0 at `-O3` inlined sized delete during vector cleanup
and diagnosed `std::free` at allocation.cpp line 27 against scalar operator new
(`-Werror=mismatched-new-delete`). The replacement pair uses malloc and free.
The [replacement definitions](../../tests/security/allocation_probe.cpp) now compile
separately from [measurement call sites](../../tests/security/allocation.cpp), linked
only into `security_allocation`. [Thread-local counters](../../tests/security/allocation_probe.hpp)
retain their scope. No compiler flag changed.

For [B7](../design/013.1.md#013.1-b7) and [B8](../design/013.1.md#013.1-b8),
`probe_control` requires one 37-byte request and an exact byte delta before tests
or measurement. `faults` retains one-shot allocation failure, recovery and zero-allocation
checks. The control is outside every timed interval.

### R2 · Empty aggregate visibility

For [A8](../design/013.1.md#013.1-a8) and [B5](../design/013.1.md#013.1-b5),
the new [security_policy case](../../tests/security/policy.cpp) `empty_aggregate_scope`
failed on Windows Debug before the policy change. With six reviewed contracts, zero
bindings and exact OS inspection removed, exact aggregate inspection denied access.
A diagnostic run confirmed `not_found` on both describe and invoke for capability-only
and provider-only aggregate resolution. The previous check depended on an actual
aggregate binding to examine member visibility.

[Composition](../../src/security_policy.cpp) now checks reviewed exact keys including
absent aggregates and revoked direct member keys within each short scope. The test
requires `permission_denied` before absence or ambiguity can surface. It covers
missing and removed member visibility, removal without an exact aggregate grant,
an unrelated provider, authorized absence and two visible bindings with a hidden
absence on a third instance. Both factory and read counts stay zero. Existing tests
retain independent invocation, inspection, activation and code disclosure coverage.

### Windows follow-up

Used the original Windows developer environment and commands above. Debug and Release
passed 24/24 each. Security OFF and Security ON with SystemNative OFF passed 21/21 each.
Inspected Ninja link lines. Only the allocation test links the probe when Security is on.
The Release rerun of `universal_security_allocation_tests --measure` used the original
sampling method. The baseline and stress allocation counts and requested bytes matched
the original series. Timings below are separate observations.

### Fedora follow-up

Sandboxed WSL enumeration denied access. With permission, used existing Fedora 44 WSL2
x86-64, GCC 16.2.1, CMake 4.3.0 and Ninja 1.13.2. Verified a temporary Linux copy
of 58 build inputs under CMake, src, include, apps and tests by SHA-256. Configured
Release and Debug with the matching presets. Used the separate configurations above
for Security OFF and SystemNative OFF. Built with `cmake --build build/<mode>` and ran
`ctest --test-dir build/<mode> --output-on-failure` for each. Release and Debug passed
24/24 each and the two optional builds passed 21/21 each. Release used
`-O3 -DNDEBUG` and unchanged warnings as errors. The exact Ubuntu GCC 15.2 job
has yet to run on these changes.

### Follow-up measurements

One Release series per host using the original method and sample counts. Fedora
construction totals were 5,300 requests for 930,100 bytes at baseline and 52,550
requests for 12,339,040 bytes under stress. On both hosts the remaining rows recorded
zero ordinary scalar requests and the checksum was 430,000. Fedora sizeof was 8,632 bytes
for State, 128 for Entry and 24 each for Context and Lease. Windows sizes were unchanged.

| Mean ns per operation | Windows | Fedora |
| --- | ---: | ---: |
| Baseline construction | 19,700 | 9,358.44 |
| Stress construction | 6,526,520 | 4,407,620 |
| Context cycle | 125.65 | 75.8013 |
| Owner OS decision | 261.06 | 114.746 |
| Other OS decision | 16.72 | 7.1019 |
| Owner aggregate decision | 1,617.52 | 659.575 |
| Other aggregate decision | 20.21 | 7.1034 |
| Trusted Registry uptime | 367.93 | 199.106 |
| Secured Registry uptime including lease | 2,739.39 | 1,545.32 |

Single runs cannot isolate the cost of the changes. No timing threshold applies.

### Follow-up documentation checks

The original Windows Python commands passed 33 tests. Human and JSON validation reported
53 documents, 2,424 links, 520 nodes, all 297 decisions resolved, zero errors and the
same two warnings about visual review and missing historical data. Checked
`--lookup 013.1-B5`, reverse test traces, `git diff --check` and both new probe files
separately. No visual or qualification status changed.

## Integration reconciliation on 13 December 2026

The owner-provided corrective report covers MSVC 19.51 and Fedora GCC 16.2.1.
Each passed 24 Debug, 24 Release, 21 Security OFF and 21 SystemNative OFF tests
(90 each, 180 executions) with 33 Python tests reported separately. The measurements
above remain scoped to those runs. [Independent integrated evidence](README.md#push-40)
closes Task 013.1 without retroactively expanding this local review. Sanitizer and
real OS synchronization fault coverage were outstanding at integration.
