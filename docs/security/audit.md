# Persistent security audit

[DD006 E](../design/DD006.md#dd006-e1) requires a portable typed event contract with
interchangeable retention. The official daemon must keep bounded local JSON Lines per
instance even when console logging is off. No Core storage dependency or transmission
without separate policy and consent. Production [qualification](verification.md) remains open.

## Event obligations

Record significant correlated actions across checks. Mandatory intent gates a protected
effect. Required events follow explicit delivery and loss policy. Optional successful reads
need no durable write. The approved envelope below governs local delivery.

## Production contract

Approved with [C1–C6](#approved-corrections) under [013.3-B2](../design/013.3.md#013.3-b2).
The version 1 wire format is one UTF-8 object and
one LF, at most 4096 bytes together. Reject BOM, CR, embedded LF, invalid Unicode, trailing
data, arrays, nulls, duplicate decoded keys, extra or missing fields, coercions, depth above
8 or more than 32 members in any object. Omit absent optional fields.

Every envelope has `v` (integer 1), `kind` (exact table name), `instance` and `run` (32
lowercase hex digits each), `seq`, `utc_us`, `mono_us` and `payload` (closed object).
Use an opaque installation instance and an independent OS-random 128-bit run at startup.
Unsigned 64-bit decimal integers use no sign, fraction, exponent or redundant leading zero.
UTC counts microseconds since the Unix epoch at observation. Monotonic microseconds since
run start order durations only. Refuse an unavailable or unrepresentable required clock.
Record order is writer-assigned sequence starting at one per run. Never wrap or reuse IDs.
Gaps are possible after failed writes. Neither clock nor sequence proves physical effect order.

In the table, `i` means a nonzero run-local opaque uint64 identifier, `u` a uint64 count,
`e` a closed enum and `?` optional. Correlate IDs only inside the same instance and run.
Allocate separate IDs for requests, contexts, policy snapshots, attempts, targets and providers.
Use engine-assigned references only. No raw identity, path, credential, free text, parameter,
result or caller-controlled label. The in-memory proof still binds exact parameters and effects.
`op` selects a registered operation from the approved versioned catalog. `reason` selects
invalid, expired, revoked, denied, uncertain, unavailable, capacity, timeout, cancelled,
integrity or internal. Unknown enum values fail validation.

**M** requires synchronized durable intent before commitment. **S** requires synchronized
delivery before reporting audit success. **R** requires delivery and loss accounting, with
synchronous append as the initial implementation. **O** permits omission. Record failures
without recursive logging. A missing terminal leaves uncertainty. A completion describes
execution independently of disclosure or audit delivery.

| Kind | Payload | Correlation and minimization | Sync |
| --- | --- | --- | --- |
| identity.authenticated | request:i, context:i | Issued context only | R |
| identity.rejected | request:i, reason:e | No asserted identity | R |
| identity.invalidated | context:i, reason:e | Retired context only | R |
| authorization.denied | request:i, context:i?, op:e?, reason:e | No hidden target | R |
| authorization.uncertain | request:i, context:i?, op:e?, reason:e | No unverified evidence | R |
| authorization.failure | request:i, op:e?, reason:e | No exception text | R |
| policy.loaded | policy:i, request:i? | Accepted snapshot only | S |
| policy.rejected | request:i?, reason:e | No configuration content | S |
| operation.intent | request:i, attempt:i, context:i, policy:i, op:e, target:i? | Proposed effect, opaque target | M |
| operation.committed | attempt:i | Actual admission only | R |
| operation.completed | attempt:i, outcome:e, reason:e? | Actual outcome, no returned data | S |
| operation.aborted | attempt:i, reason:e | Known absence of commitment only | S |
| operation.read | request:i, context:i, op:e, target:i? | Successful read, no value | O |
| provider.quarantined | provider:i, reason:e, attempt:i? | No provider diagnostic | S |
| runtime.started | state:e | Current run, running only | S |
| runtime.stopped | state:e, reason:e? | Actual stopped or failed state | S |
| audit.degraded | reason:e, lost:u | Current episode, best effort | R |
| audit.recovered | lost:u | After integrity check and synchronized probe | S |
| audit.suppressed | count:u, reason:e, source:i? | Aggregate only, no mandatory replacement | R |
| audit.retention.applied | first:u, last:u, count:u | Removed inclusive segment range and segment count | S |

Completion outcomes are succeeded, failed, cancelled or indeterminate. Only failures,
cancellations and indeterminate outcomes may carry a reason. Never infer abortion from
silence. Segment IDs are nonzero and increase across runs within the instance. Saturating
loss counts at UINT64_MAX mean at least that many. Exhaustion of a unique identifier
blocks further dependent admission.

## Approved corrections

These owner-approved refinements of [B2](../design/013.3.md#013.3-b2) preserve the
original A1–B12 inventory. They apply to the [event types](../../src/audit/event.hpp)
and [wire codec](../../src/audit/codec.cpp).

### C1 Unknown operations

Use the eight [registered operations](../capabilities.md) only. Exact lookup returns an
absent operation on unknown input. Authorization records omit that field and keep the
opaque request and filtered reason. Never retain the original string or its hash.

### C2 Policy delivery

Both policy events require confirmed synchronization. Startup may omit request correlation.
During request processing supply the assigned request ID. Never serialize policy contents.

### C3 Effect phases

A consumed attempt establishes admission. The writer emits committed and completed as
separate records on finish, synchronizing each in order. The synchronized count advances
only after successful native confirmation. Failure after the first confirmation preserves
a committed attempt with unknown outcome. A crash before finish may leave only intent.
No grouped flush is used. Report execution, publication and audit status independently.

### C4 Quarantine

Apply quarantine immediately. Only then may the trusted host submit the required
synchronized notification outside Registry locks. No audit failure can undo or gate the
isolation. The existing provider path has no dependency on this optional writer.

### C5 Values and failures

UTC is 0 through 253402300799999999 microseconds (through year 9999). Monotonic offsets
are 0 through INT64_MAX microseconds. The writer samples clocks in serialized order,
rejects unavailable or regressing readings and never infers an effect from timestamps.
The OS supplies the run ID. A trusted host assigns the instance and non-attempt references.
The journal assigns sequence and attempt counters. Refuse exhausted IDs and saturate loss
counts. Unknown or invalid enum values fail validation. Suppression counts are positive.

The [internal mapping](../../src/audit/journal.hpp) filters unavailable and I/O errors to
unavailable, saturation to capacity, expiry to expired, corruption and interrupted removal to
integrity, incomplete records, unresolved effects and clock errors to uncertain, and codec
failure to internal. Never copy exception messages. Structural failures do not establish
delivery. Health loss closes dependent admission. Saturation alone preserves health.

For direct event submissions, refusal at the call limit, source limit or ordinary storage
capacity counts one loss per required or synchronized event. The host can inspect the
saturating counter without waiting for the writer. Optional reads and refused reservations
before intent incur no delivery loss. A retry is a separate submission.

### C6 Retention

Reconcile on startup, before ordinary admissions, on explicit rotation and on host
`reconcile()` calls while idle. The host must arrange idle reconciliation by the next
expiry. No permanent worker runs. An expired oldest record retires its complete segment.
Capacity may retire history earlier. A pin blocks rotation and new conflicting admissions.
Retain unresolved evidence even at the age limit and report the conflict. Offline data
can remain past its deadline until verified startup. The supplied UTC source must be
trustworthy. A plausible but false clock cannot be distinguished from downtime.

The [Linux writer](../../src/audit/linux.cpp) synchronizes a successor before removing a
sole segment. At four segments it frees space first. It verifies the oldest entry, unlinks
it, synchronizes the directory, then writes and synchronizes a retention receipt. A receipt
is valid only for a contiguous removed range. Recovery compares the latest receipt to the
first remaining ID minus one. A missing receipt after removal suspends admission. Creation
without removal may leave a valid empty successor. Neither path permits a fifth file.

## Durable attempt

Memory acceptance, completed write, confirmed native synchronization and independent
retention provide distinct guarantees. A stream flush is insufficient. Neither local sync
nor a future system sink guarantees survival of hardware failure or independent custody.

| Phase | Obligation | Failure interpretation |
| --- | --- | --- |
| Prepare | Reserve bounded space and pin intent for the exact run, attempt, context, operation, target, parameters and effects. Write and confirm native sync outside admission locks. | Missing capacity or confirmation bars commitment. |
| Commit | Jointly validate admission and continuing proof validity, including health changes. Consume once without I/O. | Reject replay or substitution. Record abandonment if possible. |
| Complete | Correlate actual commitment and outcome separately from publication. Release reservations on every terminal path when safe. | Final write failure changes health without changing business success. |
| Recover | Preserve valid evidence and unresolved attempts. | Unmatched intent proves neither execution nor abandonment. Never replay mutations. |

Both Runtime mutations require this sequence. A crash can separate any two stages.
No atomic transaction with the outside world is assumed. While evidence remains required,
rotation cannot remove it. On conflict refuse new dependent admissions and safely resolve
or abandon pending attempts within limits. Never silently grow storage or discard proof.

## Storage and recovery

Default to four segments including active, 4 MiB each (16 MiB data), maximum age 30 days.
Apply the tightest configured limit. History can be shorter. Bound temporary data, metadata,
startup scan and rotation work separately. Offline deletion and reliable wall time cannot
be assumed. See [C6](#c6-retention) for the reconciliation rules.

Restrict consultation and append with native permissions. Verify owner and directory,
open relative to verified handles, prevent symlink or reparse substitution across checks
and enforce a single writer. No client paths. Account for interruption, short writes,
creation, replacement, deletion and metadata persistence through rotation. Evaluate
[FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)
and [fsync](https://man7.org/linux/man-pages/man2/fsync.2.html) including applicable directory
sync separately. Validate torn tails separately from interior corruption, preserve valid
history and report recovery actions. Refuse unverifiable recovery. Same-user or privileged
deletion remains possible. No cryptographic tamper evidence is claimed.

## Health and loss

Expose initialization, healthy delivery, degradation, verified recovery, failure and
closing/closed to the trusted host. Reject startup without mandatory audit. Revoke dependent
readiness on loss. The current degraded client budget is zero.
Reject dependent admissions whenever guarantees fail. Verify
delivery before restoring health. Bound fallback diagnostics independently and prevent
recursion. Fallback supplies no durable proof.

Limit rates globally and by source as justified. Bound tracking tables, saturate counters
without wrapping and report suppression and loss. Aggregate repetitive required events only
under explicit policy. A summary can never replace mandatory intent. Prefer simple writes
without a permanent worker. Isolate blocked I/O with bounded asynchronous processing if
needed to preserve responsiveness and independent safety stop. Drain live resources safely.
Independent retention, anchoring, SIEM, Event Log, ETW, journald, syslog and Linux Audit
remain optional future integrations.

## Implementation boundary

Task 013.3 implements the optional internal journal under the [24 decisions](../design/013.3.md).
Full qualification remains open. Windows persistent audit is disabled and its qualification
is deferred pending evidence for NTFS provisioning and interrupted generation reuse.
The default build has no Audit dependency. For a separate build directory, use an x64
developer shell with the pinned vcpkg registry available, CMake, Ninja and a C++23 compiler.
From the checkout root, this **illustrative** POSIX shell sequence selects the manifest
feature before toolchain initialization. On Windows supply the toolchain path in PowerShell.

```sh
cmake --preset debug -B build/audit-debug -DUNIVERSAL_AUDIT=ON \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build/audit-debug
ctest --test-dir build/audit-debug --output-on-failure
```

Expect [audit_infrastructure](../../tests/audit/journal.cpp), the constrained
[audit_stack](../../tests/audit/stack.cpp) check on Windows and Linux, and
[audit_admission](../../tests/audit/admission.cpp) with Security enabled. Linux storage
tests require a build directory on ext4 with procfs. Missing dependencies fail configuration.
See [local results](../evidence/README.md#audit-event-verification). No public operation
is added. Enabling the target never enables a daemon, an identity issuer or Runtime controls.

The trusted host exclusively lends one store to one [journal](../../src/audit/journal.cpp).
Keep both alive through all calls and proofs. A single serialized writer owns one 128 KiB
pool including allocator metadata, one 4096-byte output and the recovery scan. The scan
uses another 4096 bytes. No caller waiting for the writer owns a codec workspace. The
256 KiB codec budget includes the 64 KiB stack allowance. Separate fixed tables cover
admission and recovery. Up to four segment descriptors, one 4096-byte mount buffer and
one directory iterator are storage costs. OS caches and unrelated caller stacks are external.

At most 64 calls may wait for or use the writer. Track 64 distinct sources per journal.
Up to 64 attempts and four per context may pin the active segment. Reserve three complete
4096-byte records in its contiguous tail, then charge actual intent bytes and keep two
slots through terminal delivery. Never combine fragmented tails. Protect 64 KiB for
health inside the active segment. A proof expires at 30 monotonic seconds from reservation,
including synchronization time. Expiry and abandonment queue a bounded abort in that slot.
A later writer or explicit reconciliation flushes it. A consumed attempt retains its pin
until finish. Abandoning a consumed attempt degrades health and leaves durable uncertainty.

The [coordinator](../../src/audit/coordinator.cpp) borrows a live lease through a secured
Registry visit. Compare the same association, registry, exact bounded binding, attempt
and health generation. Hold Registry → Security → Audit admission → Runtime in that order.
There is no writer wait, allocation, policy callback or storage access at commitment.
A stop or invalidation after admission preserves the actual outcome. The original inert tests remain. [Control tests](../evidence/README.md#foreground-checks)
also exercise actual Runtime changes with simulated authority. The Linux foreground host built with `UNIVERSAL_AUDIT=ON`
records policy load, startup and terminal state, schedules reconciliation by oldest expiry
and connects quarantine after isolation. The optional [version exchange](../architecture/ipc.md#experimental-listener)
does not enter protected admission or produce client operation records. Required lifecycle
records, storage checks and failure handling still apply.

The [sequencing revision](../decisions/0011-first-release-and-implementation-strategy.md)
permits experimental startup without a journal on both targets. No synthetic receipt replaces
required proof. The following storage requirements apply when Linux audit is selected.

On Linux pass a trusted directory descriptor for a dedicated 0700 directory on local ext4.
Require the effective owner, 0600 regular files, single links, stable identity, canonical
consecutive numeric filenames and exclusive advisory writer locks. Validate at most
1024 mount lines under 4096 bytes each and four directory entries plus dot entries and
one excess result. Scan at most 16 MiB. Verify instance, run-local order, phases, bounded
outstanding attempts and receipts. Reject corruption, ambiguous or incomplete tails and
unresolved attempts without truncating or replaying anything. Preserve the directory for
trusted review. Only a drained degraded journal can attempt restoration. Recheck storage
and synchronize a recovered marker before reopening. Close withdraws admission without
waiting for the writer. Drain callers and reconcile pending aborts before orderly close.

Windows storage stays disabled. The conditional four-file experiment requires complete
initial provisioning, a synchronized preparation marker before reuse, a cleared slot,
a synchronized logical generation and an independently verified completion marker.
Ambiguous states must suspend writes. A successful directory flush has not established
the durability of initial NTFS directory entries. No Windows storage target advertises
readiness. Same-user tampering and hardware failures remain outside the guarantee.
