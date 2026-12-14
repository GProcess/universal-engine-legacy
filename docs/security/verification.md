# Security implementation gates

[DD006 H1](../design/DD006.md#dd006-h1) requires owner resolution before each affected
implementation. The table below records the original recommendations and alternatives.
The [24 owner summaries](../design/013.3.md) govern Task 013.3. The recommendations below
are historical where resolved. Original alternatives remain with the owner. Review the
[remaining audit gates](audit.md#implementation-boundary) before integration.
The [event checks](../evidence/README.md#audit-event-verification) exercise C1–C6, the
optional admission seam and Linux storage. Windows provisioning and crash persistence,
bare-metal qualification and real control transitions remain outside that evidence.

Use the [sequence](../../ROADMAP.md#security-sequence)
and [invariants](../design/DD006.md#invariants) together. Short IDs refer to DD006.

The owner accepted [013.1 A1–A10 and B1–B8](../design/013.1.md) for portable values,
stable associations, immutable grants, reductions, review and [fixed limits](authorization.md#resource-accounting).
[Local assertions](../evidence/policy.md) cover simulated execution only. Future limits
require separate review.

The [013.2 decisions](../design/013.2.md) resolve the portable mechanism for D1–D12,
H2–H4 and the applicable parts of H9–H11. [Local checks](../evidence/enforcement.md)
address H13–H18 only for simulated reads. OBS-01/02/05/06/07 have portable coverage.
OBS-11/12 still need real control transitions and audit evidence. The proof seam grants
no rights. [PR #12](../evidence/README.md#push-43) integrated and qualified the portable
scope only. Native identity, transport, storage and production controls still need review.

## Decisions still required

| Before | Problem and IDs | Recommendation for review | Alternative and trade-off | Required experiment |
| --- | --- | --- | --- | --- |
| Native integration | Native evidence, owner bootstrap and refresh | Establish verified domains and platform-specific restrictions | Broader profiles need separate review | Prove namespace, token, endpoint and renewal behavior |
| 013.3 and 013.4 | Proof lifetime E7–E11 H5 | Reserve pinned capacity before write, bind single-use proof to attempt and health generation, abandon uncommitted expiring attempts to protect caps | Revalidate individual reservations on health changes for fewer aborts at higher complexity | Race expiry, invalidation, rotation and recovery. Crash before and after commitment. Check release on every path |
| 013.3 and 013.4 | Loss policy E12–E15 G14 H6 | Start with zero degraded client allowance until measured loss/time budgets justify limited reads. Verify recovery by synchronized probe and integrity checks | Explicit count and time windows preserve availability but require saturation accounting | Force repeated failure, counter saturation, false recovery and budget exhaustion |
| 013.3 | Storage qualification E9 E11 E15 H7 | Qualify specific local filesystems and handle-relative operations first. Bound scans, reconcile age at startup and suspend dependent writes on uncertain expiry | Broader filesystem support and persisted clock history raise metadata and recovery cost | Prove permissions, exclusive access, metadata sync, clock jumps, offline expiry, partial tails and interior corruption per OS |
| 013.3 | Codec E4 H8 | Compare typed bounded output plus established streaming validation against a single established JSON library. Prefer shared codec if limits hold to reduce divergence | Specialized output may reduce footprint but duplicates encoding rules | Compare license, maintenance, footprint, portability, IPC reuse, escaping, nesting and malformed recovery. No homemade general parser or Core dependency |
| 013.3 and 013.4 | Stalls E14 G10 G13 H10 | Try synchronous writes on paths independent of stop reception to avoid idle cost | Bounded worker if required for responsiveness adds queue ownership and drain cost | Block sync across stop and deadline, verify acceptance, retained ownership and overrun reporting |
| Each task before coding and exposure | Numeric limits D10 H11 | Set explicit per-instance and targeted caps from worst-case allocation and work to constrain aggregate cost | Fixed profiles simplify tuning but couple unrelated limits | Specify defaults, units and overflow-safe accounting for contexts, IDs, grants, pending requests, fields, records, counters, proofs, storage and recovery. Test below, at and above each cap |
| 013.4 and daemon | Process profile A3 B9 G3–G4 | Enumerate supported [native profiles](../architecture/platforms.md#planned-daemon-qualification) with required properties for reproducibility | Broader property predicates increase coverage and test combinations | Exercise ordinary, elevated, restricted and unknown cases separately per OS |
| 013.4 | Real mutation G7–G15 H9 | Commit actual level or stop transition inside approved admission protocol and defer notifications for bounded lock time | Serialized coordinator simplifies ordering but adds scheduling and stop-latency risk | Race controls, preserve first cause, outcome and terminal audit, bound acknowledgment and test separate safety path |
| Daemon, IPC and configuration | Exposure A8 B7 D7 G11 H12 | Review endpoint ownership and ACLs, peer refresh and transfer, strict bounded framing and JSON, typed handlers, TOML reductions and explicit uncertainty mapping together for end-to-end consistency | Separate adapter specifications permit incremental review but need cross-contract tests | Prove server and peer checks, inheritance limits, malformed framing, configuration precedence, lost responses and CLI behavior |

Derived constraints follow from A2/B7 (no revocation promise for undetectable changes),
C4/C5 (no implicit new rights), D7 (publication can fail after execution), E8/E15
(intent alone cannot establish success or restore health) and G2/G14 (withdraw affected
readiness without escalating every local failure). These leave implementation choices open.

## Acceptance tests

These are full enforcement scenarios. Portable tests cover only the linked subset. Use deterministic barriers or latches, both race
orderings, actual effect counts and resulting state. No sleep-based correctness criteria.
Use isolated temporary storage and injected faults without filling host disks, elevating,
or changing host policy. Test fatal paths in subprocesses.

| Scenario | Expected assertion |
| --- | --- |
| Unknown/unverified/expired context, invalidated or reused address | No rights or effect; no identity aliasing. |
| Same principal but incompatible/unknown mandatory restrictions | Deny; no confused deputy. |
| Wrong provider or instance, unknown grant, wildcard or unapproved changed contract | Deny or reject selected configuration; no widening. |
| Missing member of aggregate | No underlying collection. |
| Missing activation right or invalidation before activation | No factory effect; if activation already committed, recheck invocation separately. |
| Hidden resource or incomplete resolve_scope | No existence disclosure via not_found/ambiguous; prove completeness separately. |
| Policy checked then invalidation wins | Zero new protected effects. |
| Commit wins then invalidation | Contract of committed work applies, no retroactive cancellation claim. |
| Stop wins vs invocation or activation, and reverse ordering | No later commitment; earlier committed work follows drain/cancel contract. |
| Invalidation while waiting | Event-driven wake and capacity release; unaffected clients continue. |
| Context renewal during evaluation | No mixed-context authorization or implicit transfer. |
| Invalidation before publication | Protected result suppressed; no claim to recall transmitted bytes. |
| Authority throws or allocation fails | Fail closed; preserve ownership and internal diagnostic distinction. |
| Invalid selected policy or audit unavailable at startup | Not ready, no fallback, correct rollback. |
| Unauthorized logging/shutdown | No level/lifecycle change. |
| Mandatory audit write or sync fails before commit | No protected mutation. |
| Invalidation while durable intent is written | No effect, abort/unresolved attempt distinguishable. |
| Pre-effect proof replay, substitution or pinned segment rotation | Refuse invalid proof; preserve caps and required evidence. |
| Concurrent logging writes | Defined ordering, audit independent; no unapproved persistence. |
| Effect succeeds, final audit fails | Preserve actual business result and record degraded health where possible. |
| Ordinary logging off | Audit remains enabled. |
| Flood, oversize event, counter overflow, queue/capacity saturation | Bounded memory/disk/work, explicit loss accounting, no mandatory evidence substitution. |
| Partial write, disk full, denied access, sync error, interrupted rotation, truncated final record, middle corruption, symlink/reparse substitution, writer conflict | Safe refusal/recovery, no silent evidence deletion, no path escape, correct health. |
| Native stop during blocked audit, repeated stop | Acceptance independent, no reset of 5 s cooperative deadline. |
| Client does not read shutdown acknowledgment | No indefinite wait or reopened admissions. |
| Provider optional failure, one caller failure, global policy failure | Isolate affected scope; refuse dependent admissions, retain independent operation only as permitted. |
| Fatal integrity/restoration failure | Safe termination in dedicated subprocess test; no unsafe continued execution. |
| Restart | New execution correlation, no stale contexts/implicit mutation replay. |
| Real Windows/Linux execution profile | Ordinary context supported, incompatible elevated/restricted cases refused where tested; skipped cases explicit. |
| Real Windows/Linux IPC peer and server verification | Deferred to IPC, not established by portable tests; include cross-user refusal and relevant restricted context, endpoint tampering, inherited/transferred channel limits. |
| IPC malformed input, size limits, fragmentation, disconnect and end-to-end CLI | Future IPC/protocol tests before exposure/qualification. |

Use [Registry contention](../../tests/registry/concurrency.cpp) including `revoke`,
`restricted_waiters` and `deny_before_factory`, [Registry stop](../../tests/registry/stop.cpp),
[Runtime concurrency](../../tests/runtime/concurrency.cpp), [deadline](../../tests/runtime/deadline.cpp)
and [allocation](../../tests/runtime/allocation.cpp) as regressions only. Exercise portable
builds without optional native composition. Add applicable unit, negative, integration,
fault and race coverage. Evaluate ASan, UBSan, TSan, clang-tidy, dependency review and
targeted journal and IPC fuzzing progressively by toolchain and cost.

For every task require DOC001 traces, offline checks, diff and new-file review,
independent review, resolved blockers and no known critical defects. Record reasons for
skips and inapplicability. Preserve four Windows and Linux x64 Debug/Release jobs and
one documentation job. Check exact-head and integrated push evidence separately.
Require explicit owner authorization at commit, push, PR, merge and publication.
Require [release qualification](../releases/v0.1.0.md) before claiming support.
Specialist review remains desirable before critical use. No certification follows.

## Task 013.4 experimental scope

The owner approved [experimental profiles](../architecture/platforms.md#experimental-process-profiles),
zero degraded client operations, synchronous writes independent of stop reception and actual
effects under joint admission with deferred callbacks. Existing caps apply. See
[local checks](../evidence/README.md#foreground-checks). Official qualification, native
peer qualification and protocol acknowledgment remain open. The
[host checks](../evidence/README.md#host-decoupling) cover the optional storage boundary.
Verify plain startup only in eligible profiles, reject missing required descriptors in audited
Linux builds and keep unsupported client operations closed in both modes.
