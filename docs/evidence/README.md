# Evidence by revision

## Integration

An independent inspection on 12 December 2026 matched each merged PR, push run, job checkout
and named CTest results. [Offline job ledger](ci.json) records the integrated SHA per run.
Each job inherits that SHA, used the matching Ninja preset with AUTO, and passed every test in
the ordered list. The `times` vector uses this same order. Times and real elapsed `seconds`
are displayed to hundredths of a second. Zeros reflect rounding. Never sum them to estimate
elapsed time or use them as product latency. The seven runs comprise 28 jobs and 280 passing
executions including repeats. No documentation job existed then.

| Task | Integration | Push run | Successful jobs in Ubuntu Debug, Ubuntu Release, Windows Debug, Windows Release order |
| --- | --- | --- | --- |
| 007 | [#2](https://github.com/GProcess/universal-engine/pull/2) | [#7](https://github.com/GProcess/universal-engine/actions/runs/48889190756) | [150350963432](https://github.com/GProcess/universal-engine/actions/runs/48889190756/job/150350963432) · [150350963462](https://github.com/GProcess/universal-engine/actions/runs/48889190756/job/150350963462) · [150350962927](https://github.com/GProcess/universal-engine/actions/runs/48889190756/job/150350962927) · [150350963493](https://github.com/GProcess/universal-engine/actions/runs/48889190756/job/150350963493) |
| 007.1 | [#3](https://github.com/GProcess/universal-engine/pull/3) | [#11](https://github.com/GProcess/universal-engine/actions/runs/48963050636) | [150596463074](https://github.com/GProcess/universal-engine/actions/runs/48963050636/job/150596463074) · [150596462813](https://github.com/GProcess/universal-engine/actions/runs/48963050636/job/150596462813) · [150596462601](https://github.com/GProcess/universal-engine/actions/runs/48963050636/job/150596462601) · [150596462829](https://github.com/GProcess/universal-engine/actions/runs/48963050636/job/150596462829) |
| 008 | [#4](https://github.com/GProcess/universal-engine/pull/4) | [#15](https://github.com/GProcess/universal-engine/actions/runs/48970969035) | [150621462186](https://github.com/GProcess/universal-engine/actions/runs/48970969035/job/150621462186) · [150621462141](https://github.com/GProcess/universal-engine/actions/runs/48970969035/job/150621462141) · [150621461956](https://github.com/GProcess/universal-engine/actions/runs/48970969035/job/150621461956) · [150621462166](https://github.com/GProcess/universal-engine/actions/runs/48970969035/job/150621462166) |
| 009 | [#5](https://github.com/GProcess/universal-engine/pull/5) | [#18](https://github.com/GProcess/universal-engine/actions/runs/48975685631) | [150636492013](https://github.com/GProcess/universal-engine/actions/runs/48975685631/job/150636492013) · [150636492328](https://github.com/GProcess/universal-engine/actions/runs/48975685631/job/150636492328) · [150636492280](https://github.com/GProcess/universal-engine/actions/runs/48975685631/job/150636492280) · [150636492300](https://github.com/GProcess/universal-engine/actions/runs/48975685631/job/150636492300) |
| 010 | [#6](https://github.com/GProcess/universal-engine/pull/6) | [#21](https://github.com/GProcess/universal-engine/actions/runs/48982510119) | [150658422026](https://github.com/GProcess/universal-engine/actions/runs/48982510119/job/150658422026) · [150658422339](https://github.com/GProcess/universal-engine/actions/runs/48982510119/job/150658422339) · [150658422306](https://github.com/GProcess/universal-engine/actions/runs/48982510119/job/150658422306) · [150658422227](https://github.com/GProcess/universal-engine/actions/runs/48982510119/job/150658422227) |
| 011 | [#7](https://github.com/GProcess/universal-engine/pull/7) | [#24](https://github.com/GProcess/universal-engine/actions/runs/48989802749) | [150681490581](https://github.com/GProcess/universal-engine/actions/runs/48989802749/job/150681490581) · [150681490554](https://github.com/GProcess/universal-engine/actions/runs/48989802749/job/150681490554) · [150681490274](https://github.com/GProcess/universal-engine/actions/runs/48989802749/job/150681490274) · [150681490622](https://github.com/GProcess/universal-engine/actions/runs/48989802749/job/150681490622) |
| 012 | [#8](https://github.com/GProcess/universal-engine/pull/8) | [#28](https://github.com/GProcess/universal-engine/actions/runs/49001838019) | [150720180142](https://github.com/GProcess/universal-engine/actions/runs/49001838019/job/150720180142) · [150720180340](https://github.com/GProcess/universal-engine/actions/runs/49001838019/job/150720180340) · [150720180355](https://github.com/GProcess/universal-engine/actions/runs/49001838019/job/150720180355) · [150720180483](https://github.com/GProcess/universal-engine/actions/runs/49001838019/job/150720180483) |

Reproduce at the indicated revision with `cmake --preset debug`, `cmake --build --preset debug`
and `ctest --preset debug`, then repeat with `release`. These are historical results from hosted
runners. Exact images, hardware, flags beyond presets and power settings are unknown here.
Feature heads, local trees and synthetic PR merges are excluded from these totals.

[Task 012.1 checks](local.md) cover the documentation working tree and its later branch run.

## Other CI observations

Earlier project reports supply this context. Only push runs in the [integration table](#integration)
count toward the 280. For PR #1 the [catalog](../capabilities.md#current-capabilities) records
runs #3 and #4. Run #4 took 1.67, 0.11, 0.08 and 0.20 CTest seconds in Windows Debug,
Windows Release, Ubuntu Debug and Ubuntu Release order. PR #2
[run #6](https://github.com/GProcess/universal-engine/actions/runs/48887580766) passed 5/5
in each job in 0.35, 0.08, 0.08 and 0.10 seconds in the same order. No times for #3 or
checkout SHAs for these three runs were supplied.

For Task 012 the initial head `7cb90a033fe4ae89561c7fcfe774e5142ad24d75` preceded the
[corrected branch](#task-012) tested by #26. Run #27 tested synthetic merge
`006be12c9e15df6d8ea1a0a9a73bd8851d01cb40`. Each job below passed 21/21.
Together with #28 that makes 252 passes in 12 jobs. Only #28 tested the integrated revision.

| Run | Ubuntu Debug | Ubuntu Release | Windows Debug | Windows Release |
| --- | --- | --- | --- | --- |
| [#26](https://github.com/GProcess/universal-engine/actions/runs/49001226107) | [150718196180](https://github.com/GProcess/universal-engine/actions/runs/49001226107/job/150718196180) | [150718196347](https://github.com/GProcess/universal-engine/actions/runs/49001226107/job/150718196347) | [150718196419](https://github.com/GProcess/universal-engine/actions/runs/49001226107/job/150718196419) | [150718196462](https://github.com/GProcess/universal-engine/actions/runs/49001226107/job/150718196462) |
| [#27](https://github.com/GProcess/universal-engine/actions/runs/49001406044) | [150718785992](https://github.com/GProcess/universal-engine/actions/runs/49001406044/job/150718785992) | [150718785913](https://github.com/GProcess/universal-engine/actions/runs/49001406044/job/150718785913) | [150718786010](https://github.com/GProcess/universal-engine/actions/runs/49001406044/job/150718786010) | [150718785713](https://github.com/GProcess/universal-engine/actions/runs/49001406044/job/150718785713) |

## Local history

The observations below come from owner-supplied local implementation reports for engine
0.0.1 and the logs identified under [measurement series](#measurement-series). Use the same
[build steps](../guides/start.md) and `ctest --preset debug -V -R '^error'` or the suite
patterns below to inspect current behavior. Commands here are reproduction paths. Exact
original command lines, measured tree hashes, machine specifications, load, power and
additional flags are unknown unless specifically recorded.

Tasks 008–012 used Windows x64 with MSVC 19.51.36260 and Fedora WSL x64 with GCC 16.2.1
in Debug and Release. Tasks 009–012 specify Fedora 44, CMake 4.2.3 on Windows and 4.3.0
on Fedora, and Ninja 1.13.2 on both. [Sizes in bytes](sizes.csv) record one `sizeof`
observation per layout and build, including inline storage and excluding heap payloads.
They establish no ABI guarantee.

### Earlier checks

On Windows, Tasks 002 and 004 reported 3/3 and 5/5 tests respectively per configuration.
Task 007.1 initially passed 5/5 in both Debug and Release at 0.27 CTest seconds each.
It recorded 159 link and anchor checks and 12 static diagrams. Five corrections affected
52 references, left six targets unchanged and retained 5/5 per configuration. Local visual
rendering remained unchecked.

Reported SHA-256 comparisons counted source paths across hosts. These counts cannot
reconstruct the unstaged trees. Documentation counts describe static checks only.

| Task | Paths compared | Documentation checks |
| --- | ---: | --- |
| 008 | 51 | 60 references, then 16 affected references |
| 009 | 55 | 83 references |
| 010 | 65 | 101 references and 14 authoritative sources |
| 011 | 74 | 101 links and 41 anchors |
| 012 | 87 | 133 links, 57 anchors and 12 diagrams |

## Task 008

Fedora first used Unix Makefiles, then both original presets with Ninja 1.13.2 and
CMake 4.3.0. Each of the four final Ninja configurations passed 7/7 plus 2/2 focused tests.
The [sizes](sizes.csv) held before and after the correction. The combined Result row
applies separately to void, int and unique_ptr of int.

The [allocation probe](../../tests/error_allocation_test.cpp) observed ordinary scalar
new on the current thread only. Its positive control counted two allocations on Windows
Debug and one elsewhere. Minimal construction, move construction and move assignment
each recorded zero with and without native detail. The synthetic values exercised no
native acquisition. The report identified a separate MSVC Debug risk for populated text.
An iterator bookkeeping allocation failure during a `noexcept` move could terminate the process.

Injected failures targeted requests of 2,064 B on Windows and 2,049 B on Fedora. Both
diagnostic attachments returned false, preserving prior state and allowing retry. Copy
assignment propagated the exception. Before correction the destination combined the source
error code and native detail with its old operation. The fix copies before replacing the
destination. `check_failed_copy_assignment` confirmed that both objects survived, retry
succeeded and alias self-assignment was safe.

[check_names](../../tests/error_test.cpp) tests current names. Inspection of
[src/error.cpp](../../src/error.cpp) at PRs #4, #7 and #8 confirmed nine, then ten
(including invalid_state), then twelve (adding not_found and ambiguous).

## Task 009

All four configurations passed 8/8. The [layout observations](sizes.csv) include the
three section types, SystemInfo and its Result. In each provider test, the simulated
[check_all_masks](../../tests/system_provider_test.cpp) exercised all 32 masks and found
one complete report, 30 partial reports and one original OS failure.
`check_repeated_reads` accepts absent model, version and core count, then fails the CPU
section on a simulated retrieval error. `check_invalid_measurements` rejects out-of-range
values even when a provider skips validation. Use `-R system_provider`.
Clock bounds permit zero elapsed time. No acquisition or authorization was tested here.

## Task 010

Windows build 26300 and Fedora 44 WSL ran real reads. The [24 native samples](native.csv)
record one steady-clock observation in microseconds per method and configuration.
`read_X` corresponds to the suite label `system.X.read`. The suite timed `read_info`
independently of the five direct calls. These single samples establish no distribution.
Separate CTest elapsed times were 0.42 s and 1.24 s on Windows and 0.13 s and 0.10 s
on Fedora, in Debug then Release order.

AUTO and ON passed 10/10 and OFF passed 8/8. Invalid mode input was rejected. The x86
compile-only check rejected ON and omitted native in AUTO. Windows Generic simulation
stopped at compiler detection. After an initial uptime failure, the
[Windows adapter](../../src/native_system/windows.cpp) checked the already-loaded KernelBase
when Kernel32 lacked QueryInterruptTime. The subsequent success leaves the exact fallback
path unconfirmed. Use `-R system_native`.
[Integration](../../tests/native_system/integration.cpp) requires five valid successes
and a complete report. [Windows helpers](../../tests/native_system/windows.cpp) cover
encoding, architecture inputs, simulated multi-group records and sizing.
[Linux helpers](../../tests/native_system/linux.cpp) exercise sparse topology, simulated
inconsistencies, file errors, precedence and budgets.
Synthetic cases are platform-specific. Actual emulation, wider hardware, suspend transitions
and deterministic Windows uptime API fallback remain unverified.

## Task 011

Both hosts together reported 80/80 executions plus 60 concurrency repetitions.
The four Runtime suites also passed verbose reruns. Both documented examples compiled
on each host. Tests used controlled components, real threads, real and controlled expiry
and injected faults. Integrity-compromising termination paths received inspection only.

| Configuration | Passed per host | Windows CTest s | Fedora CTest s |
| --- | ---: | ---: | ---: |
| Debug AUTO | 14/14 | 0.69 | 0.13 |
| Release AUTO | 14/14 | 0.74 | 0.08 |
| Debug OFF | 12/12 | 1.02 | 0.07 |

Use `-R runtime_`. [Controlled time](../../tests/runtime/deadline.cpp)
exercises shared expiry and rollback. [Allocation failure](../../tests/runtime/allocation.cpp)
preserves retained detail through a failed diagnostic copy and retry.
At PR #8, [optional_failure](../../tests/runtime/lifecycle.cpp) checks degraded startup,
accepted stop, successful finish and retained diagnostics. The
[shutdown requirements](../architecture/runtime.md#component-obligations-and-failure-order)
preserve external resources. These resolve earlier review questions at this revision.
Noncooperative components can still block indefinitely.

## Task 012

Use `-R registry_`. The initial report concerns an unstaged tree based on PR #7. AUTO
returned complete native aggregates after one lazy activation. OFF omitted native targets.
The corrective review was associated with head `5af0459472e06d5a1406156955f99ffeceaaf14e`.
Each stage recorded 120/120 executions plus 40 focused repetitions, ten Release reruns
each of registry_concurrency and registry_stop per host. Keep the reports separate. Overlap and
exact measured trees cannot be reconstructed. The original review visually inspected both
registry diagrams on GitHub. Corrections left their sources unchanged.

### R1

[Shared activation](../design/DD005.md#dd005-h1) initially returned `unsupported` to the
initiator and `unavailable` to a waiter. After correction all 16 authorized participants
received sanitized `unsupported` in the shared failure case.
[contenders and restricted_waiters](../../tests/registry/concurrency.cpp) check one factory,
no reads on failure, stripped text and native detail, `unsupported` for entitled participants,
`unavailable` for filtered and late callers and `permission_denied` after member revocation.
`revoke` checks that a different authorized caller still succeeds. The
[system test](../../tests/registry/system.cpp) checks hidden membership, zero work on
denial and sanitized nested and outer errors. No atomic external revocation is established.

### R2

An earlier ordinary error could obscure the quarantine cause.
[quarantine_after_failure](../../tests/registry/lifecycle.cpp) retains `unsupported`,
independent `internal_error` quarantine and cleanup `timeout` through shutdown.
[Reverse cleanup](../../tests/registry/stop.cpp) checks actual publication order,
one deadline and one destruction. Size changes are in the initial and review rows.

### R3

Review reproduced a throwing final transfer and disclosure of private text.
[Compile-time assertions](../../tests/registry/composition.cpp) now reject throwing final
transfers and fallible projections.
The resolution case separately tests uniform denial with or without a hidden sibling,
ambiguity even with a disabled or failed sibling and exact selection. These controlled
policies provide no production security qualification.

<a id="initial-run-durations"></a>

### Run durations

Elapsed seconds include configure, build and the first CTest run for each stage.
Only the initial report gives separate CTest seconds. Its Windows builds were incremental
and Fedora used a fresh native copy. Further verbose, stress and measurement runs are
excluded. These figures describe verification work only.

| Host | Configuration | Passed per stage | Initial CTest s | Initial elapsed s | Corrected elapsed s |
| --- | --- | ---: | ---: | ---: | ---: |
| Windows | Debug AUTO | 21/21 | 2.56 | 9.78 | 3.77 |
| Windows | Release AUTO | 21/21 | 2.59 | 10.28 | 12.67 |
| Windows | Debug OFF | 18/18 | 2.40 | 7.63 | 34.12 |
| Fedora | Debug AUTO | 21/21 | 0.33 | 12.23 | 15.01 |
| Fedora | Release AUTO | 21/21 | 0.29 | 15.39 | 30.33 |
| Fedora | Debug OFF | 18/18 | 0.28 | 11.48 | 11.70 |

### Measurement series

The 216 [registry observations](registry.csv) preserve displayed means in nanoseconds
and total ordinary scalar allocations. Early, initial and review distinguish preliminary
logs, the pre-correction verification series and separate corrective review logs, each
with 72 observations. Initial verification used Windows 11 and Fedora 44 WSL.
Select `initial`, Release for the original report. Round ns to two decimals or divide
construction ns by one million and round to two decimals for the reported ms.
Recovered means include Debug and intermediate contract counts. Individual raw samples
are absent. Review timings do not re-establish the earlier latency figures. Both initial
and corrected stages recorded zero allocations across 50,000 warm invocations per
measured build, with nonzero positive controls.

After an AUTO build run `build/release/universal_registry_allocation_tests --measure`
(add `.exe` on Windows). [benchmarks](../../tests/registry/allocation.cpp) uses steady-clock
means over `n` operations, a text attachment control, construction excluding input assembly
and destruction, absent lookup, rotating successful owned descriptions including policy,
direct counter calls, first lazy call and warm calls on the transferred counter.
The checksum consumes results. Synthetic definitions share a type. The counter misses
other threads, direct allocators and over-aligned allocation. Optimizer and scheduling
effects preclude OS rankings. None of these samples qualifies the
[minimal profile](../architecture/performance.md#aspirational-v010-targets).

## Push 32

The reviewed [PR #9](https://github.com/GProcess/universal-engine/pull/9) integration
report matched all five [push #32](https://github.com/GProcess/universal-engine/actions/runs/49036000449)
checkouts to integrated main `71fcf54779cbc2e99dc35602bfc044e8ea951755`.
This separate [ledger](ci.json) entry carries that review forward. Original logs were
unavailable locally for reinspection. No per-case times inferred. Exclude branch #30,
synthetic PR #31 and local results.

| Successful job | Passed | CTest real seconds |
| --- | --- | ---: |
| [Documentation](https://github.com/GProcess/universal-engine/actions/runs/49036000449/job/150830888397) | 24/24 Python | — |
| [windows-latest debug](https://github.com/GProcess/universal-engine/actions/runs/49036000449/job/150830888596) | 21/21 CTest | 2.62 |
| [ubuntu-latest release](https://github.com/GProcess/universal-engine/actions/runs/49036000449/job/150830888649) | 21/21 CTest | 0.26 |
| [windows-latest release](https://github.com/GProcess/universal-engine/actions/runs/49036000449/job/150830888668) | 21/21 CTest | 2.50 |
| [ubuntu-latest debug](https://github.com/GProcess/universal-engine/actions/runs/49036000449/job/150830888723) | 21/21 CTest | 0.38 |

84/84 CTest executions across four builds. Documentation reported 46 documents,
1,579 links, 332 nodes, zero errors and two cautions covering diagram review and historical
gaps. See [013.0](security.md) separately.

## Push 35

The supplied independent review of 13 December 2026 reconciled GitHub metadata, comparison,
job states and checkout logs for [PR #10](https://github.com/GProcess/universal-engine/pull/10).
The authorized squash advanced main from `71fcf54779cbc2e99dc35602bfc044e8ea951755`
to `ec1bd207932d3d104fece5c6a6f076ade3893161`. The closed PR changed 29 files
with 2,317 insertions and 24 deletions. Engine version stayed at 0.0.1.
[Push #35](https://github.com/GProcess/universal-engine/actions/runs/49114928421)
completed successfully. All five jobs checked out the integrated revision.

| Job | ID | Passed | Displayed seconds |
| --- | --- | --- | --- |
| Windows Debug | 151082923367 | 21/21 CTest | 2.88 |
| Windows Release | 151082923547 | 21/21 CTest | 2.74 |
| Ubuntu Debug | 151082923597 | 21/21 CTest | 0.36 |
| Ubuntu Release | 151082923614 | 21/21 CTest | 0.25 |
| Documentation | 151082923689 | 29/29 Python | 0.223 unittest |

The [ledger](ci.json) records 84 CTest executions including repeats and 29 Python tests.
No raw per-test series was supplied. The validator reported 51 documents, 2,146 links,
483 nodes, zero errors and two warnings about review of 16 diagrams and unavailable
historical dates and raw measurements. Preserve the earlier [local report](security.md)
and [push #32](#push-32) separately.

Excluded from integrated totals, branch push #33 (49114039092) ran on reviewed head
`6098418a70cee6c9ec2033aba677d29ff83a7d73` and PR #34 (49114604150) ran on
synthetic merge `f4f05cf107f606bf809c65ff8ce6a33852ff556e`. Both passed five jobs,
84 CTest executions and 29 Python tests each. None included the [013.1 implementation](policy.md).

## Push 40

The supplied independent GitHub review of 13 December 2026 records the authorized
[PR #11](https://github.com/GProcess/universal-engine/pull/11) squash into main.
Two commits became `0244b106db7ca848ecfcd8e430058088662bceb6`, titled
`feat: add portable identity and authorization policy (#11)`, from
`ec1bd207932d3d104fece5c6a6f076ade3893161`. The branch was absent at review.
Local Git confirmed 36 files, +2,736/−105, and the GitHub main lookup matched the
integrated base. Version remained 0.0.1. The supplied reviewer inspected checkout
and logs for every successful job below. This reconciliation did not refetch logs.

[Push #40](https://github.com/GProcess/universal-engine/actions/runs/49128893992)
passed all five jobs at the integrated SHA. The [ledger](ci.json) pins only the push.
The two earlier columns are independent preintegration runs, excluded from push totals.

| Job | [Branch #38](https://github.com/GProcess/universal-engine/actions/runs/49128245770) ID / seconds | [PR #39](https://github.com/GProcess/universal-engine/actions/runs/49128512710) ID / seconds | Push #40 ID / seconds |
| --- | --- | --- | --- |
| Windows Debug | 151124968813 / 2.93 | 151125836087 / 3.18 | 151127061263 / 2.62 |
| Windows Release | 151124968819 / 2.53 | 151125835987 / 2.82 | 151127060377 / 2.56 |
| Ubuntu Debug | 151124968456 / 0.44 | 151125835969 / 0.51 | 151127060430 / 0.39 |
| Ubuntu Release | 151124968712 / 0.33 | 151125836141 / 0.30 | 151127060353 / 0.34 |
| Documentation | 151124968721 / 0.305 | 151125835725 / 0.162 | 151127060006 / 0.256 |

Branch head `14e34a0a0a6ece1a42ef8e6e43b4016fdd3c45b0` and synthetic PR merge
`4a6bb7d3e96e10f0427df7c01625c98906173e50` each passed the same cohort as the push.
Each column represents four 24/24 CTest jobs including all three Security suites
(96 repeated executions, MSVC 19.52.37029.0 and GNU 15.2.0) plus 33/33 Python tests.
Documentation had 53 documents, 2,424 links, 520 nodes, zero errors and two warnings
covering 16 diagrams and unavailable vote dates and raw series. Push #40 had 297
detailed decisions. No individual test durations or native security qualification follow.

[Run #37](https://github.com/GProcess/universal-engine/actions/runs/49126949337) at
`c34fce6ded431d71271e29362abc42ba0769e844` failed GCC 15.2 Release compilation
on `-Werror=mismatched-new-delete`. Three matrix jobs were canceled, including Ubuntu
Debug despite 24 printed passes. Documentation passed 33 tests. Exclude this run.
[R1 and R2](policy.md#review-follow-up) separated allocation replacements and fixed
absent aggregate visibility. See [local enforcement](enforcement.md) separately.

## Push 43

The owner supplied the [PR #12](https://github.com/GProcess/universal-engine/pull/12)
integrated results for [CI #43](https://github.com/GProcess/universal-engine/actions/runs/49134921886).
The [ledger](ci.json) pins this cohort separately at the confirmed Git base
`3018c6a3e0b0e49188625512a4774c4dbdb4a3ee`. No logs were refetched.

| Job | ID | Passes | Seconds |
| --- | --- | --- | --- |
| Windows Debug | 151146356804 | 26/26 | 3.23 |
| Windows Release | 151146357098 | 26/26 | 2.31 |
| Ubuntu Debug | 151146357031 | 26/26 | 0.50 |
| Ubuntu Release | 151146357078 | 26/26 | 0.44 |
| Documentation | 151146356963 | 35/35 Python | 0.218 unittest |

The four jobs total 104 CTest executions including repeats. Documentation reported 55 documents,
2,687 links, 546 nodes, zero errors and two warnings. This qualifies [013.2](enforcement.md)
for controlled portable reads only. The local review limits remain, including no proof of race
freedom, native identity, audit, production controls, IPC or release readiness.

## M0 local checks

Working tree on the push #43 revision, 13 December 2026, version 0.0.1. Affected paths
connect M0, system.info.read, DD002 and DD003 to CLI users and maintainers. The separate
task-013.2 reconciliation above leaves the 314 decision records and historical ADRs intact.
Reviewed the capability-atlas and subsystems updates against ADR 0010. They add future
opportunities only, with no change to Core, supported capabilities or release scope.

Ran the [preset and CLI steps](../guides/start.md) on Windows x64 build 26300 (MSVC 19.51,
CMake 4.3.1) and Fedora 44 x64 WSL2 (GCC 16.2.1, CMake 4.3.0), Ninja 1.13.2.
Each passed 28/28 Debug and 28/28 Release. Repeated the separate Debug OFF steps with
`UNIVERSAL_SYSTEM_NATIVE=OFF` (25/25), `UNIVERSAL_SECURITY=OFF` alone (23/23) and
both OFF (20/20) per platform. Fedora used a hash-checked Linux copy. After temporary
storage expired, rebuilt Release in persistent storage and repeated 28/28 before timing.

Both real runs returned complete reports (0). Native OFF returned unsupported (1) with
help and version intact. Invalid arguments returned 2. Deterministic fixtures covered
optional absence, partial success (3), total failure, diagnostic filtering and text escaping.
Fedora output redirected to `/dev/full` failed with 1. Windows Debug and Release also
returned 1 with the read end of the output pipe closed. No forced native section denial.

| Release executable | Bytes | Min / median / max wall time (ms) |
| --- | --- | --- |
| Windows universal.exe | 52,736 | 10.296 / 11.682 / 13.693 |
| Fedora universal | 229,216 | 0.988 / 1.039 / 1.517 |

Measured executable files alone using default Release flags and Core plus SystemNative.
After one warm-up, timed 30 sequential successful `local system info` launches per OS
using Python 3.14 `perf_counter_ns` around `subprocess.run` with both streams captured.
Includes startup, reads, pipes and exit within each environment. These are single-machine
observations (12 logical processors), with uncontrolled load, cache and power state.
WSL startup, installation footprint and daemon performance are outside these measurements.

[DOC001 checks](../../CONTRIBUTING.md#documentation) passed locally with 35 Python tests,
55 documents, 2,710 links, 553 nodes and zero errors. Reviewed new files, diff whitespace,
trace links and source text for both changed diagrams. The two warnings concern visual review
of 16 diagrams and unavailable historical vote dates and raw series. Rendering, assistive
technology, independent review and M0 hosted and integrated CI remain pending.
