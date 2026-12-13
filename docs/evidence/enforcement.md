# Task 013.2 enforcement checks

Local working tree on `feat/security-coordinated-enforcement` based on
`0244b106db7ca848ecfcd8e430058088662bceb6`, 13 December 2026. Version 0.0.1.
[PR #11 evidence](README.md#push-40) applies only to the base. The [17 decisions](../design/013.2.md)
affect trusted host, provider, security and IPC implementers. Review the
[lock and lifetime proof](../security/authorization.md#lock-and-lifetime-proof) and
[publication matrix](../security/authorization.md#publication-and-errors) together.

## Scope and reproduction

Use an x64 MSVC developer shell or a Fedora x64 shell from the checkout root.
This is a local simulated read profile with no native issuer. Expected all applicable
suites to pass with no change to legacy authority behavior or version. Run the following
tested commands, using the platform's executable suffix where needed.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
cmake --preset release
cmake --build --preset release
ctest --preset release
cmake -S . -B build/security-off -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DUNIVERSAL_SECURITY=OFF
cmake --build build/security-off
ctest --test-dir build/security-off --output-on-failure
cmake -S . -B build/security-portable -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DUNIVERSAL_SYSTEM_NATIVE=OFF
cmake --build build/security-portable
ctest --test-dir build/security-portable --output-on-failure
build/release/universal --version
build/release/universal_security_allocation_tests --measure
build/release/security_enforcement --measure
```

Ninja 1.13.2, Intel Core i5-11400H. Windows build 26300, MSVC 19.51.36260.0,
CMake 4.3.1, eight build jobs. Fedora 44 WSL2 kernel 6.6.87.2, GCC 16.2.1,
CMake 4.3.0, six build jobs. Security defaults ON. AUTO included native tests.
Both CLIs returned Universal Engine 0.0.1. The Linux base came from a Windows Git
archive. For the working tree, SHA-256 checked the temporary tar copy against the
mounted source before building. The 62 inputs cover apps, include, src, tests and
both root CMake files. The final SHA-256 digest of the sha256sum manifest (relative
paths, case-insensitive order, LF) was
`cd21af3f5cd053a867e024f8614a9c1d3cc48f7a734c0ea71b38dec91eb38c56`.
The same digest was reconstructed on Windows.

| CTest scope | Windows passes / seconds | Fedora passes / seconds |
| --- | --- | --- |
| Debug | 26/26 · 3.75 | 26/26 · 0.48 |
| Release | 26/26 · 4.57 | 26/26 · 0.34 |
| Security OFF | 21/21 · 2.85 | 21/21 · 0.35 |
| SystemNative OFF | 23/23 · 3.68 | 23/23 · 0.50 |

These are 96 repeated executions per environment. The full inventory retains all 24
base suites and adds security_enforcement and security_integrity. Security OFF omits
five suites. SystemNative OFF omits registry_native and the two system_native suites.
Windows Debug also passed ten consecutive security_enforcement runs separately.

[Target definitions](../../CMakeLists.txt) and Windows Ninja link inputs show Core alone
for the CLI, Runtime over Core, Registry over Runtime, Security over Registry.
The test executable compiles the real Registry, Security and SystemRegistry sources
with [private phase observations](../../tests/security/enforcement_points.hpp), linking
Runtime and Core. Only this executable defines UNIVERSAL_ENFORCEMENT_TEST. Test gates
use thread-local hooks before or after actual critical sections. The ordinary suites
still link production libraries. The [scalar replacements](../../tests/security/allocation_probe.cpp)
stay in their own translation unit.

## Assertion map

Read the [enforcement cases](../../tests/security/enforcement.cpp) alongside the
[identity](../../tests/security/identity.cpp), [policy](../../tests/security/policy.cpp)
and [allocation](../../tests/security/allocation.cpp) regressions. Timeouts detect
failed progress. No correctness criterion uses elapsed performance.

| Cases | Actual checks |
| --- | --- |
| COM-01–07, PUB-01/02/07/09/12 | `effect_order` pauses before and after each commitment and publication. Factory, read, close and destruction counts separate commitment from execution. `drain_order` enters cleanup with the visit retained. `aggregate_order` invalidates an active aggregate on either side of commitment. |
| COM-08/09 | `shared_factory` tests independent participants and shared failure suppression. `startup_order` races stop with eager commitment. `startup` tests removed and malformed grants. |
| COM-10–12 | `owner_matrix`, `reductions_and_effects`, `empty_aggregate_scope`, `admission`, `retention`, `composition`, `malformed` and `faults_and_seal` exercise six real contracts, foreign and renewed identities, wrong type, denied scope and broken composition. No transferable decision exists to replay. |
| WAIT-01–05 | `wait_orders` gates acquisition, linked state, callback installation, wake, unlink and removal. Stop or invalidation can finish the waiter with the provider deliberately held. Release before sleep and before registration both permit revalidation. |
| WAIT-06–10 | `targeted` inspects both affected flags and the unrelated flag under the context lock after owner destruction. `rearm` forces a rival to win and inspects a fresh event. `competing_signals` races three sources. `retention` checks actual slot reuse. |
| WAIT-11 and ceilings | `faults_and_seal` injects setup failures before admission, after both links and after callback registration. No fallible half-link exists. `limits_and_links` uses real calls at 15/16/17 and 255/256/257 with metadata and preflight, four exclusive owners and 252 waiters. Four released calls on a fifth instance reach 255 retained records. The last insertion needs a distinct owner, so 256 linked events are unreachable. Invalidated calls retain quota. Also check zero, lower and oversized invocation settings. |
| PUB-03/04/06 | `metadata_order` covers list and describe copying, not_found, ambiguity and malformed selectors on either side of the final gate. |
| PUB-05/08/10/11 | `outcomes` distinguishes returned error, throw, projection allocation failure and unexpected projection exception. It checks retained causes, quarantine, stop and invalidation. `aggregate_order`, `shared_factory` and `disclosure` cover suppressed partial data and filtered errors. |

The old `concurrent_invalidation` success assertion conflicted with publication suppression
when invalidation occurred inside a committed read. It now asserts permission_denied and
one actual read, retaining independent reuse. The publication-first success case lives in
`effect_order`. The [legacy policies](../../tests/registry/lifecycle.cpp), [contention](../../tests/registry/concurrency.cpp),
[stop](../../tests/registry/stop.cpp) and [controlled deadline](../../tests/runtime/deadline.cpp)
regressions retain their assertions, including the original single cooperative budget.
No forced delay of five seconds was added.

SEC-INV-01/03 remain simulated. SEC-INV-02/04/05/06/07/08/11/12 have only the
portable coverage above. OBS-01/02/05/06/07 still require independent integration
review. OBS-11/12, native evidence, durable audit, controls, IPC transmission and
daemon readiness remain open. No release, Atlas, subsystem or public capability change.
No guarantee about illegal borrowed lifetimes, scheduler latency or hostile native code.

## Measurements

Local arithmetic means in ns/operation from the existing allocation executable.
Release used C++23 mode, MSVC /O2 /Ob2 /DNDEBUG /W4 /WX or GCC -O3 -DNDEBUG
-Wall -Wextra -Wpedantic -Werror. Construction excludes input assembly and teardown.
Only dispatch had an explicit initial warm call, with the same fake 20 ms uptime.
The other rows use 10,000 single-thread samples per environment and revision.

| Operation | Windows base | Windows local | Fedora base | Fedora local |
| --- | ---: | ---: | ---: | ---: |
| Construction, 50 | 27746 | 21372 | 8925.04 | 14601.4 |
| Stress construction, 5 | 5362960 | 9506360 | 3394050 | 4912860 |
| Context cycle | 113.32 | 147.37 | 75.3398 | 60.2529 |
| Owner OS | 255.35 | 309.36 | 105.291 | 130.292 |
| Other OS | 19.94 | 22.47 | 6.5105 | 6.3209 |
| Owner aggregate | 1885.12 | 2338.07 | 613.558 | 637.128 |
| Other aggregate | 15.61 | 23.17 | 6.5066 | 6.3944 |
| Trusted uptime | 337.31 | 609.26 | 196.091 | 233.312 |
| Secured uptime with lease | 2859.62 | 3945.40 | 1411.64 | 1637.35 |

Secured means rose by about 38% and 16% respectively. Both trusted controls also
slowed. Stress construction rose substantially. Single runs under variable load
(including overlapping verification work) cannot isolate causality or establish
cross-platform rankings. Preserve the [earlier series](policy.md#measurements).

| Ordinary scalar requests across construction samples | Count unchanged | Base requested bytes | Local requested bytes |
| --- | ---: | ---: | ---: |
| Windows baseline | 5250 | 978400 | 1068800 |
| Windows stress | 52545 | 12485255 | 12494295 |
| Fedora baseline | 5300 | 930100 | 1020900 |
| Fedora stress | 52550 | 12339040 | 12348120 |

Windows State grew from 8672 to 10464 bytes and Fedora from 8632 to 10424.
Both measured Entry 128 to 144, Context and Lease 24 each, Visit 56 and Event
24 including two links. State includes 64 optional slots and 64 association pointers.
Visits and events are stack objects on demand. These figures exclude callback and
other frame storage, vector spare capacity and arbitrary payloads.

The separate `costs` run uses one warm synthetic read and steady-clock timestamps
at unlocked phase boundaries on actual calls. Values are sorted nanoseconds at
zero-based indices floor(n/2) and floor(0.95n), including instrumentation overhead.

| Window | n | Windows median / p95 | Fedora median / p95 |
| --- | ---: | ---: | ---: |
| Entry through resolution and reservation to acquire | 10000 | 1000 / 1400 | 423 / 475 |
| Invocation commitment | 10000 | 100 / 200 | 38 / 57 |
| Publication | 10000 | 100 / 100 | 38 / 46 |
| Busy check and registration | 200 | 100 / 200 | 129 / 157 |
| Deregistration after callback destruction | 200 | 200 / 300 | 185 / 395 |
| Invalidate one waiter | 200 | 2600 / 3900 | 12349 / 25613 |
| Observed wake to call return | 200 | 1100 / 1700 | 922 / 2003 |

For each waiting sample one provider stayed busy and a new thread announced callback
installation before invalidation. A signal can precede physical sleep. Wake time starts
after atomic wait returns, excluding scheduling to that point. Four simultaneous threads
sharing one lease and instance, 1000 calls each, took 4510.30 and 5922.97 ns per call
respectively (wall time including barrier release and join divided by 4000).
Both executables checked a direct 37-byte positive control. All final steady-state
call windows reported zero ordinary scalar requests and bytes. This excludes thread
setup, sample storage, direct allocator APIs and over-aligned allocations. No live heap,
RSS, energy, real-time or latency threshold inference is justified.

## Corrections and review limits

Early Windows test compilation rejected mixed Boolean counter comparisons. The first
Debug concurrency run timed out with allocation failure armed for every allocation.
Narrowing injection to owned row storage left debug iterator setup intact. The original
timeout was not independently isolated. Subsequent full runs and repetitions passed.
An initial timing probe overwrote its start on retry. Another counted 45 sample-vector
growth requests on Fedora. Preserve the first timestamp and preallocate observation
vectors before measuring. Initial shell argument expansion, WSL scratch lifetime and
Git ownership prevented some setups. Fresh copies from a Windows archive avoided
changing Git settings. Initial documentation checks caught an incomplete JSON closing
delimiter and a missing report node, both corrected.

[security_integrity](../../tests/security/integrity.cmake) runs `integrity` in a subprocess
and requires exit 77 from a terminate handler after controlled post-effect failure.
This does not inject real OS mutex failure or corrupt live ownership. The latter remains
unqualified. Tests force logical event order, without observing the kernel sleep state
or proving every possible schedule.

## Sanitizer checks

For each build use `cmake -S . -B build/<name> -G Ninja -DUNIVERSAL_SYSTEM_NATIVE=OFF`
with the flags below, then `cmake --build build/<name> --target security_enforcement universal_security_identity_tests universal_security_policy_tests`
and `ctest --test-dir build/<name> -R 'security_(identity|policy|enforcement)' --output-on-failure`.
These are reproduction snippets. No installation or OS configuration change.

- Windows security-asan used `-DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_CXX_FLAGS=/EHsc /fsanitize=address"`.
  All three passed. An initial flag override omitted /EHsc and failed compilation at
  C4530. Restoring exception handling preserved warnings as errors.
- Fedora Debug used `-DCMAKE_BUILD_TYPE=Debug` and `-DCMAKE_CXX_COMPILER=g++`
  or `clang++` with `-fno-omit-frame-pointer` plus the following CMAKE_CXX_FLAGS.
  GCC and Clang 22.1.8 could not link `-fsanitize=address,undefined` or
  `-fsanitize=thread`. The ASan and TSan runtime libraries were missing.
  GCC `-fsanitize=undefined -fsanitize-undefined-trap-on-error` rejected the existing
  member-pointer constant expression in Binding::bind. A subset including alignment,
  null, return and pointer-overflow checks also rejected it. The assertion remains intact.
- On the final hashed copy Clang passed 3/3 with
  `-fsanitize=undefined -fno-sanitize=vptr -fsanitize-trap=undefined`. GCC passed 3/3
  with `-fsanitize=bounds,shift,signed-integer-overflow,integer-divide-by-zero -fsanitize-undefined-trap-on-error`.
  These trap runs cover only enabled checks. No TSan result or proof of race freedom.

## Documentation checks

From the repository root run `python -B -m unittest discover -s tools/docs`,
`python -B tools/docs/validate.py`, then repeat validation with `--format json` and each
of `--lookup 013.2-A1`, `--lookup 013.2-B7`, `--lookup 013.1-B5`, `--lookup DD006-H3`,
`--lookup push-40` and `--lookup security_enforcement`. Check `git diff --check` and
review untracked files separately. The [ledger](ci.json) retains the original prefix.
Compared the 297 old decision nodes and 11 ADR nodes to the base. The 17 additions
match the approved A and B alternatives. [DD006 clarification](security.md#provenance-clarification-on-13-december-2026)
changes provenance only.

Python 3.13.5 ran 35 unit tests. Both validator formats reported 55 documents,
2,687 links, 546 nodes, all 314 decisions resolved, zero errors and two warnings.
Warnings concern rendering and text equivalents for 16 diagrams and unavailable individual
vote dates and raw historical series. No diagram changed. Rendering, assistive technology,
independent evidence fidelity, exact-head hosted jobs, PR and integrated checks remain
pending. Structural checks cannot establish security or production support.
