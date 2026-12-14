# Evidence by revision

## Host decoupling

Local changes over e17c4c56e1e5d7664909a245543827ad6ffc9dc6. The requested
a45c86fea3299d84dcd6231fb8ec422507ca51a0 has the same tree
`e2bf371c1cc588ded33ac35ead14231b24d6a59e`. See [ADR 0011](../decisions/0011-first-release-and-implementation-strategy.md)
and [DD006](../design/DD006.md) G5, H5, H10, H12 and H17.

On ordinary Windows x64 (MSVC) and Fedora WSL x64 (GCC, ext4), configure each
[guide preset](../guides/start.md#run-the-presets) with the three `-DUNIVERSAL_` options
below and Security on. Use Ninja, build all and run CTest with output on failure.
Optional builds used cached vcpkg yyjson via `CMAKE_PREFIX_PATH`. Initial Windows Debug
optional runs failed to load the DLL. Staging matching DLLs beside executables and
rerunning the affected configurations resolved this. All listed tests passed in each
of Debug and Release. Sizes are Release executable bytes only, excluding DLLs and symbols.

| AUDIT | IPC | SYSTEM_NATIVE | Windows tests | Linux tests | Windows bytes | Linux bytes |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| OFF | OFF | ON | 30 | 30 | 192512 | 622536 |
| OFF | ON | ON | 33 | 33 | 223744 | 808696 |
| ON | ON | ON | 36 | 37 | 223744 | 922752 |
| ON | OFF | ON | 33 | 34 | 192512 | 896688 |
| OFF | ON | OFF | 27 | 27 | 54272 | 289800 |

[Process tests](../../tests/ipc/daemon.py) observed experimental startup, native stop and
exit 0 without storage. With IPC they checked hello, rejected engine.stop, cancellation
and restart. Audited Linux required storage and retained lifecycle records. Both audited
Linux variants also passed `python3 -B tests/audit/foreground.py build/debug/universal`
and its Release equivalent. Linux Debug with Security off passed 23 tests. Missing Security,
missing native provider, `setpriv --no-new-privs` and selecting an instance without IPC
each produced refusal and exit 1 on Linux.

No new CPU, memory, latency, elevated Windows, crash durability or standalone Linux
qualification evidence. Hosted CI, independent review and integrated revision checks remain
pending. These checks grant no official exposure.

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
technology and independent review remain pending. See [integrated CI](#push-46).

## Push 46

Owner-supplied [PR #13](https://github.com/GProcess/universal-engine/pull/13)
[CI #46](https://github.com/GProcess/universal-engine/actions/runs/49149039219)
matches the checked base `fa95bce1346a936f1a446b445d322246e94eeec7`. The [ledger](ci.json)
keeps this cohort separate. No hosted logs were refetched.

| M0 job | Job ID | Passes | Seconds |
| --- | --- | --- | --- |
| Windows Debug | 151191412895 | 28/28 | 3.59 |
| Windows Release | 151191413156 | 28/28 | 2.72 |
| Ubuntu Debug | 151191412751 | 28/28 | 0.59 |
| Ubuntu Release | 151191412948 | 28/28 | 0.37 |
| Documentation | 151191412902 | 35 Python | 0.183 unittest |

The documentation job counted 55 documents, 2710 links, 553 nodes, zero errors and two
warnings. These 112 CTest executions cover M0 only.

## Audit infrastructure

Working tree based on [push #46](#push-46), version 0.0.1. The affected readers are
maintainers of the [journal](../security/audit.md#implementation-boundary) and
reviewers of [013.3](../design/013.3.md). No user workflow, public ABI, capability,
release claim or Runtime commitment path changes. DD006 D12, E1–E16 and H5–H18 remain
subject to [implementation gates](../security/verification.md).

### Dependency review

The [manifest](../../vcpkg.json) overrides the 0.13.0 baseline with
[yyjson 0.12.0](https://github.com/ibireme/yyjson/releases/tag/0.12.0), MIT.
Verified the official tag archive against the SHA-512 in vcpkg recipe tree
`8636d55ac220c4a4e109cc8b461316830e4096a7` and the
[Arch SHA-256](https://www.mail-archive.com/arch-commits%40lists.archlinux.org/msg771708.html)
`b16246f617b2a136c78d73e5e2647c6f1de1313e46678062985bdcf1f40bb75d`.
No source patch. Both installations selected core, reader and writer only, plus the
vcpkg CMake host helpers. Retain the MIT notice with redistributions.
[GHSA-whx6-m9j4-w2m2](https://github.com/advisories/GHSA-whx6-m9j4-w2m2) affects versions
before 0.9.0. [Upstream 0.13.0](https://github.com/ibireme/yyjson/releases/tag/0.13.0)
reports number parsing fixes. The adapter requests raw tokens and checks the full
unsigned decimal with C++ from_chars. Source inspection found the raw path returns
before numeric conversion. No incremental, floating-point, file or permissive APIs are
used. This scoped review does not certify the library or approve future IPC use.

Prior isolated Windows x64 MSVC /O2 exploration measured 200,000 mixed synthetic round
trips at 0.321 µs for yyjson 0.12.0, 2.160 µs for Boost.JSON 1.88.0 and 4.696 µs for
nlohmann/json 3.12.0. Adapters and allocation strategies differed. The earlier bounded
yyjson harness used 139,296 bytes of explicit workspace plus a 65,536-byte Windows test
stack. These figures describe exploration only. The integrated adapter uses raw numbers.

### Earlier infrastructure tests

On Windows x64 and Fedora WSL2 x64, install from the repository root with the pinned
vcpkg checkout using `vcpkg install --x-feature=audit`. Configure each Ninja preset with
a separate binary directory, `UNIVERSAL_AUDIT=ON`, the vcpkg CMake toolchain,
`VCPKG_MANIFEST_INSTALL=OFF` and `VCPKG_INSTALLED_DIR` pointing to that installation.
Build with `cmake --build` and run `ctest --test-dir` on each directory with
`--output-on-failure`. The minimal Release run omits the toolchain and disables
Audit, Security and SystemNative. Fedora uses a source copy and build on native ext4.

[Tests](../../tests/audit/journal.cpp) cover sample framing, integer range, duplicate
keys, malformed UTF-8, object depth and width, allocator starvation, exact placement,
pins, stale proof reuse, consumption and loss. A semaphore blocks the simulated writer
through expiry or admission closure. No real identity or effect occurs. Native Linux
checks use disposable directories, competing opens, hard links, symlinks, mode changes,
age-gated rotation, sequence gaps and preserved partial or corrupt samples.
The Windows tests use simulated storage. Prior NTFS child termination showed a partial
header could already match the next generation. Neither process termination nor directory
flush success establishes namespace durability under power loss. Windows readiness,
bare-metal Linux, integrated CI, specialist review and production schemas remain open.

| Local x64 environment | Debug | Release | Minimal Release |
| --- | --- | --- | --- |
| Windows MSVC 19.51 | 29/29 in 5.82 s | 29/29 in 4.07 s | 20/20 in 3.94 s |
| Fedora WSL2 GCC | 29/29 in 0.99 s | 29/29 in 0.73 s | 20/20 in 0.31 s |

Also exercised automatic manifest installation on Fedora with Audit enabled and Security
and SystemNative disabled. The audit test passed. GCC `-fstack-usage` reported individual
Debug/Release frames of 608/112 bytes for sample encoding, 560/96 for reading and 528/96
for each shape check. These exclude called functions and library internals. No aggregate
stack guarantee follows. Self-review added startup codec verification, descriptor-pinned
file inspection and explicit refusal of special files. No third-party audit was performed.

DOC001 validation passed with 36 Python tests, 56 documents, 2816 links, 584 nodes and
zero errors. Warnings cover visual review of 16 existing diagrams and unavailable historical
vote dates and raw series. No new diagrams. Hosted integration and release checks are pending.

## Audit event verification

Task 013.3 working tree on [push #46](#push-46), version 0.0.1. The [owner corrections](../security/audit.md#approved-corrections)
refine the [24 decisions](../design/013.3.md). Earlier sample measurements above remain historical.
The changes affect private audit hosts, secured composition maintainers, dependency reviewers
and recovery operators. Core and default CLI behavior are unchanged. The private Registry
visit grants no policy right. No public controls, daemon readiness or release support follow.

| Local x64 environment | Audit Debug | Audit Release | Minimal Release |
| --- | --- | --- | --- |
| Windows MSVC 19.51 | 31/31 in 3.79 s | 31/31 in 3.81 s | 20/20 in 3.46 s |
| Fedora WSL2 GCC 16.2.1 | 31/31 in 1.22 s | 31/31 in 0.88 s | 20/20 in 0.31 s |

Used the [manifest workflow](#earlier-infrastructure-tests) and separate Ninja directories.
The minimal run includes the private Registry change. Later edits were confined to
optional targets and documentation. No hosted run was requested.

The [journal tests](../../tests/audit/journal.cpp) exercise all twenty kinds, missing,
duplicate and unknown fields, wrong types, enum and outcome restrictions, noncanonical
numbers, malformed Unicode, LF framing, object bounds, allocator starvation, saturation,
clock loss, expiry and recovery. The [admission tests](../../tests/audit/admission.cpp)
use the actual secured visit and Runtime with inert counters. Synchronized ordering
covers both stop and invalidation orders, blocking intent I/O, substitution, replay,
generation loss and separate commitment and terminal sync failures. Business success
survives audit failure. The [C4 rule](../security/audit.md#c4-quarantine) is a host
obligation. The tests verify serialization without attaching a real quarantine notifier.

Native Linux tests use private ext4 directories under the Fedora build tree. They check
exclusive writers, ownership and mode, links, special files, ID gaps, size bounds,
expiry just before and at 30 days, pinned retirement, recovery after degradation,
interior corruption, incomplete tails, missing removal receipts and unresolved effects.
The unsupported cases fail closed without repair. Simulated failures exercise write
and sync refusal. There was no hardware fault injection or bare-metal run.

Windows storage remains unavailable. Prior isolated NTFS experiments verified protected
creation, exclusive opens and process termination with complete and incomplete writes.
The four-file experiment refused partial provisioning. Preparation, interrupted clearing,
a partial active marker, synchronized activation and reuse preserved unaffected slots.
An interrupted header matched the new generation before synchronization. The separate
completion experiment refused a 14-byte update and revalidated a complete 4096-byte
marker. An offline model checked 16,388 prefix cuts. This cannot establish persistence
of initial directory entries or atomic generation transitions across power failure.
See [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)
and [WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile).
No fixed-file writer was enabled.

### Codec limits and tools

Rechecked the [pinned archive and advisory review](#dependency-review) locally. The vcpkg
source and the retained release copy of yyjson.c matched SHA-256
`ac2e9bbb2e2d9149d90878d40506a1d624fa0b33c979a11b61075c54782c6d6a`.
The two reader branches return through read_num_raw before numeric conversion.
Tests pass UINT64_MAX through the adapter and reject overflow, fractions, enormous
integer and exponent tokens, signs and leading zeros. These checks cover the numeric
conversion path in use. No remote advisory refresh or library-wide security claim.

The [constrained stack test](../../tests/audit/stack.cpp) runs the production adapter
on a temporary 65,536-byte stack with the codec and input buffer outside that stack.
Windows accounted for 139,272 + 65,536 = 204,808 bytes. Fedora accounted for
139,280 + 65,536 = 204,816 bytes. Both include the fixed allocator pool, output
buffer, scan input and object padding. Exercised full-size input, maximum object
depth and adversarial nesting. This bounds the tested workspace and demonstrates
the tested stack allowance. It is not a proof of every toolchain or library path.

Focused `audit_admission` and `audit_infrastructure` passed under MSVC Release
`/EHsc /Z7 /fsanitize=address` and Fedora Clang 22 Debug
`-fsanitize=undefined -fsanitize-trap=all -fno-omit-frame-pointer`.
GCC trap mode passed the infrastructure test. GCC instrumentation prevented an existing
Registry member-pointer static assertion from compiling in the admission fixture.
Fedora ASan and TSan runtime libraries were unavailable. The vcpkg library was not
rebuilt with sanitizer instrumentation. No proof of race freedom or crash durability.

Self-review replaced clock callbacks under commitment locks with direct readings,
ordered receipt validation after synchronized removal, and added startup and recovery
probes, clock range checks, independent expiry checks and extra negative fixtures.
A regression test checks that degraded admission releases unconsumed reservations
once calls drain, while native recovery still refuses the unresolved intents.
Independent review, integrated CI and official platform qualification are pending.

Local DOC001 checks passed 36 Python tests and validated 56 documents, 2,868
links and 595 nodes with zero errors. Two warnings remain for visual review
of 16 diagrams and unavailable historical vote dates and raw series.

### PR 14 saturation review

Local changes against `e6a5f646fc90e5a74d59b5aef2f077ee1d957ca8` cover DD006-E12,
013.3-A11 and 013.3-B11. The source-limit regression failed before the fix. With the
fix, Debug ran all three Audit tests on Windows MSVC (3/3 in 0.43 s) and Fedora WSL2
GCC on ext4 (3/3 in 0.17 s). Cases include blocked admission, source exhaustion,
storage pressure and pinned retention. Required losses remain visible without revoking
healthy admission. Optional reads and rejected reservations leave the counter unchanged.

The separate Audit workflow job targets Windows and Ubuntu in Debug and Release with
the manifest baseline and yyjson override. Windows storage stays disabled. Local YAML
checks confirmed the existing build and documentation jobs were unchanged. Hosted
execution and independent review remain pending.

### Push 53

[PR #14](https://github.com/GProcess/universal-engine/pull/14) merged as
`67f31cb6a935b44d35c557152be89f308067bbfd`. GitHub Actions push
[CI #53](https://github.com/GProcess/universal-engine/actions/runs/49160492070)
matched that SHA. All nine jobs succeeded. The [ledger](ci.json) records job log totals
for Windows and Ubuntu Debug and Release, each with 28 build and three Audit passes.
Documentation passed 36 tests with zero errors and two warnings. This resolves the hosted
execution gap above. Independent review and native storage qualification remain separate.

## Foreground checks

Task 013.4 working tree on [push #53](#push-53), 0.0.1. Operator, security reviewer and
contributor impact covers DD006-A2/A3, B4–B6, D1, E6–E9, G3–G10, G13–G16, H2/H5/H10/H12,
013.3 C4/C6 and DOC001-C2/G1–G3/H1–H3. See [usage](../guides/start.md#experimental-foreground)
and [process assumptions](../architecture/platforms.md#experimental-process-profiles).

- Configure Debug and Release with the [Audit options](../guides/start.md#experimental-foreground)
  and existing manifest installations (VCPKG_MANIFEST_INSTALL=OFF and VCPKG_INSTALLED_DIR
  pointing to the populated tree). Build with `cmake --build <build>` and run
  `ctest --test-dir <build> --output-on-failure`. Windows x64 MSVC passed 33/33 each,
  4.37 and 4.04 seconds. A separate Debug build with Audit, Security and SystemNative OFF
  built universal and passed four selected CLI checks. Fedora WSL2 x64 GCC 16.2.1 Release
  passed 34/34 in 0.79 seconds. Linux Debug deferred to hosted CI.
- [Control checks](../../tests/audit/admission.cpp) use simulated leases and synchronized
  store doubles. A second Fedora Release run passed 34/34 in 0.58 seconds with an additional
  ext4 check of actual level and shutdown changes, six synchronized phases and successful
  journal reopen under simulated grants. Separate rights, same-level changes, proof expiry, blocked intent versus
  invalidation and stop, committed effects despite terminal write failure and independent
  audit with logging off are covered across these tests. [Provider failures](../../tests/security/enforcement.cpp)
  notify after quarantine. Runtime tests cover the original deadline and reverse cleanup.
  No client, native protected operation or durable control crash experiment is claimed.
- Linux Release on private ext4 ran `python3 -B tests/audit/foreground.py build/release/universal --measure`.
  Expected and observed refusal of official operation, permissive directory and concurrent
  writer. SIGINT and SIGTERM each exited 0 with policy, start and stop records and fresh run IDs.
  PID 1 handles were inaccessible. The owner approved current scope as documented.
- Windows Release in a new isolated console used a Python subprocess with redirected stderr,
  Get-Process samples and GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0). Expected and observed
  experimental warning and exit 0. Initial rejection exposed a one-byte TokenHasRestrictions
  result. Accepted that width with zero-initialized storage and the approved limited-token
  checks. The restricted sandbox was refused. Elevated and root launches were skipped.

### Local observations

Measure from process creation request through the first running line. Idle CPU is the
observed process time delta over a three-second sleep plus sampling overhead. Zero means
no observed increment at counter resolution. Memory is one process sample. Executable
bytes exclude separate libraries. These small samples are independent of release targets.

| Release environment | Startup ms | Idle CPU delta | Memory bytes | Executable bytes |
| --- | --- | --- | --- | --- |
| Windows x64 | 30.54 | 0 s | 6021120 working set | 230400 |
| Fedora WSL2 x64 | 11.33, 48.35 | 0 ticks at 100 Hz each | 4849664 resident each | 892168 |

The accelerated workflow groups authorized Git actions and keeps independent Chat review
and merge approval separate. Diff review corrected the order of lock release before stop notification to match
[authorization](../security/authorization.md#coordinated-admission). Final reruns passed 33/33 on Windows Debug and Release (4.52 and 3.73 seconds)
and 34/34 on Fedora Release (0.63 seconds). Final process samples using the same method
were 18.62 ms and 6037504 working set bytes on Windows, 6.45 and 6.09 ms with 4718592
and 4587520 resident bytes respectively on Fedora. Executable sizes and observed CPU
deltas were unchanged. Local review only. Both DOC001 commands in [Contributing](../../CONTRIBUTING.md#documentation)
passed after adding missing DD006-G8–G10 evidence links. The 36 Python tests passed.
Validation retained warnings for visual review of 16 diagrams and unavailable historical vote
dates and raw series. No new diagram or release claim. Independent review, hosted CI for this
change, post-merge reconciliation, NTFS durability and official qualification remain pending.

## Foreground integration

PR #15 merged at f32d8a5f2b7d46cd8f1868768f6c0353c1c02e3a.
[Push CI](https://github.com/GProcess/universal-engine/actions/runs/49163729062)
reported all nine jobs successful via gh run list by commit and gh run view by job.
Documentation 151238328714, Ubuntu build Debug/Release 151238329168/151238328939,
Windows build 151238329023/151238328991, Ubuntu audit 151238329146/151238329231 and
Windows audit 151238328903/151238329122. This reconciles the preceding pending push
status at job level. Individual logs and test totals were not requalified.

## IPC checks

M2.1 working tree based on that merge. ADR0006, DD006 A2, A8, B2, B5–B9, H8, H12,
OBS-10 and DOC001 C2, D1, E2, G1–G2, H1–H3 apply. Follow the [build and wire guide](../architecture/ipc.md#isolated-hello).
Local equivalents used cached yyjson 0.12.0, Debug Ninja and focused targets, with
Windows MSVC 19.51 x64 using an alternate build directory and Audit enabled, and
Fedora WSL2 x64 kernel 6.6 GCC 16.2 using CMAKE_PREFIX_PATH with Audit off.
Initial harness runs preceded the Python fixture and the restricted Windows token
was refused. Ran the complete fixture as ordinary users. Windows passed ipc_native,
ipc_protocol and audit_official_refusal. Fedora passed both IPC tests.

[Native subprocess checks](../../tests/ipc/native.py) observed version 1, collision and
endpoint refusal, anonymous Windows or no-new-privileges Linux denial, fragmented maximum
frame, empty and oversized declarations, invalid UTF-8, nested and malformed JSON,
duplicates, notification silence, batches, version and method rejection, truncation,
deadline, cancellation and repeated instance reuse. [Controlled replies](../../tests/ipc/protocol.cpp)
checked correlation, extra fields, incompatible results and refusal before sending.
No cross-account matrix, kernel fault injection, fuzzing, Release local run, independent
Chat review, integrated CI or release qualification. No production security claim.

DOC001 local checks from [Contributing](../../CONTRIBUTING.md#documentation) passed
36 Python tests and validation with zero errors. Warnings retain the 16-diagram visual
review and unavailable historical vote dates and raw series. No new diagram. Reviewed
new sources and test files locally. Hosted PR and post-merge results remain pending.

## Daemon hello checks

M2.2 working tree based on 14ea5df53e585ec1605d1868b8729e9fdd33dfe1. ADR0006,
DD006 A2, A8, B7, G12–G13, H12 and DOC001 C2, D1, E2–E3, G1–G2, H1–H3 apply.
Follow the [foreground guide](../guides/start.md#experimental-foreground) and
[listener contract](../architecture/ipc.md#experimental-listener). Local Debug Ninja
builds used Audit and IPC ON with cached yyjson 0.12.0. Windows x64 MSVC 19.51 used
build/ipc-debug. Fedora WSL2 x64 GCC 16.2 used build/debug on local ext4.

Built universal, ipc_probe and ipc_protocol. The focused CTest runs passed ipc_native,
ipc_protocol and audit_official_refusal on both hosts, plus cli_help and cli_no_args on
Windows. The first Windows rejection check saw Python EINVAL on pipe disconnect. The
[test](../../tests/ipc/daemon.py) now verifies native disconnect status and zero reply
bytes. Final `ctest --test-dir BUILD -R "^ipc_daemon$" --no-tests=error` passed on each
ordinary account. Observed explicit selection, missing and invalid arguments, wrong and
duplicate instances, repeated version 1 replies, refusal of engine.stop followed by another
hello, idle and partial-input cancellation via Ctrl+C or SIGTERM, clean exit, endpoint
release and restart. Linux checked both lifecycle record sequences. Windows reported
durable storage unavailable. Elevated Windows CI checks startup refusal only.

Local source and fixture review covers this experimental boundary. No local Release or
full regression run, independent Chat review, post-merge evidence or official qualification.
The existing hosted IPC filter includes ipc_daemon when both components are enabled.

DOC001 checks passed all 36 Python tests and validation with zero errors. Warnings cover
visual review of 16 existing diagrams and unavailable historical vote dates and raw series.
No new diagram. Git whitespace review passed.
