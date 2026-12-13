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
