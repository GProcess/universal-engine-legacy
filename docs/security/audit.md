# Persistent security audit

[DD006 E](../design/DD006.md#dd006-e1) requires a portable typed event contract with
interchangeable retention. The official daemon must keep bounded local JSON Lines per
instance even when console logging is off. No Core storage dependency or transmission
without separate policy and consent. Implementation and [qualification](verification.md) remain open.

## Event obligations

Record significant correlated actions across checks. Mandatory intent gates a protected
effect. Required events follow explicit delivery and loss policy. Optional successful reads
need no durable write. The following candidate names illustrate responsibilities.
Exact identifiers, fields and schema remain open.

| Event | Class and meaning |
| --- | --- |
| identity.authenticated | Required: identity established |
| identity.rejected | Required: authentication/admission failed |
| identity.invalidated | Required: context invalidated |
| authorization.denied | Required: policy refusal |
| authorization.uncertain | Required: mandatory property not established |
| authorization.failure | Required: internal authority failure |
| policy.loaded | Required: validated policy accepted |
| policy.rejected | Required: policy validation failed |
| operation.intent | Mandatory pre-effect when contract requires: proposed attempt |
| operation.committed | Required for audited operation: final admission succeeded |
| operation.completed | Required for audited operation: actual outcome known |
| operation.aborted | Required where possible: recorded attempt not committed |
| operation.read | Optional: ordinary successful read |
| provider.quarantined | Required: provider isolated after failure |
| runtime.started | Required: Runtime running |
| runtime.stopped | Required where possible: real terminal state |
| audit.degraded | Required where possible: guarantee lost |
| audit.recovered | Required: verified delivery recovery |
| audit.suppressed | Required where possible: aggregate/suppressed event accounting |
| audit.retention.applied | Required: configured retention removed expired records |

Version the stored format independently of C++ types. Bound each typed field and record.
Use UTC for chronology, monotonic time for durations, a fresh run identifier and sequence
for recording order, and engine-assigned correlation across attempts. Neither wall time,
client IDs nor sequence proves physical effect order. Include only relevant minimized
instance, principal, operation, target and filtered reason. Validate and escape identifiers
including line breaks. Reject arbitrary metadata and forged events. Exclude secrets,
credentials, keys and raw biometrics. Omit full requests and results by default.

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
be assumed. Clock changes and pinned expiry require explicit resolution before implementation.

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
readiness on loss. Only explicitly budgeted ordinary reads and discovery may continue
under degradation. Close dependent admissions when budgets or guarantees fail. Verify
delivery before restoring health. Bound fallback diagnostics independently and prevent
recursion. Fallback supplies no durable proof.

Limit rates globally and by source as justified. Bound tracking tables, saturate counters
without wrapping and report suppression and loss. Aggregate repetitive required events only
under explicit policy. A summary can never replace mandatory intent. Prefer simple writes
without a permanent worker. Isolate blocked I/O with bounded asynchronous processing if
needed to preserve responsiveness and independent safety stop. Drain live resources safely.
Independent retention, anchoring, SIEM, Event Log, ETW, journald, syslog and Linux Audit
remain optional future integrations.
