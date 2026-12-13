# Local identity and authorization

[DD006 A–D](../design/DD006.md) defines the planned official host. The current
[Registry](../architecture/registry.md) trusts its embedding host.

## Evidence chain

| Boundary | Required evidence or action | Reject as authority |
| --- | --- | --- |
| Native authority → principal | Validate canonical SID or UID in verified scope. Equality requires the same authority domain and native identity. | Display name, bare UID, PID, request fields |
| Transport → connection | Establish source, scope, restrictions and freshness per connection. Limit inheritance and document transfer limits. | Assumed per-message sender, implicit delegation |
| Connection → host context | Trusted construction associates verified evidence with [Caller](../../include/universal/registry.hpp). | Raw address, fabricated Caller, test injection |
| Context → invocation | Hold a stable reference and evaluate one coherent context under immutable policy. | Cached decision, evidence mixed across renewals |

For each property record established value, unknown or justified inapplicability.
A missing mandatory fact refuses admission. Reject identified restrictions the daemon
cannot preserve. Neither adapter promises exhaustive sandbox detection. Minimize retention,
make name lookup optional and keep raw credentials out of results and audit.

Windows review must consider TokenUser, integrity, restricted SIDs, AppContainer, elevation,
impersonation level and, only where needed, session, groups and privileges.
For [pipe impersonation](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient)
account for the last message read and available level. Limit impersonation to inspection.
Failure bars dispatch under daemon rights. Failed [restoration](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-reverttoself)
requires fatal termination before further business work.

On Linux treat [SO_PEERCRED](https://man7.org/linux/man-pages/man7/unix.7.html) as
connection-time evidence. Verify namespace scope and refuse ambiguity. Neither PID reuse
nor mutable procfs observations provide stable identity. Justify additional labels or
credentials separately. These are native design constraints, pending real IPC tests.

Refresh as transport guarantees and risk require, without permanent process polling.
Significant change definitively invalidates the association. Establish a fresh context
without transferring approvals. No immediate detection of invisible changes is promised.
Wake affected waiters by notification, release capacity and preserve other clients and
deadlines. Never wait for drainage while invalidating. Keep the host-owned object alive
through all references, remove the association before storage reuse and prevent stale
references from naming successors. Only trusted test hosts may inject simulated identities.

## Policy and owner matrix

Use [DD005](../design/DD005.md) textual syntax and exact comparison. Validate Descriptor
and Requirements (kind, effects, permissions and members) in trusted composition, including
factory-specific effects. Declarations cannot confine hostile code. System IDs coincide
with effects and permissions here. A capability describes an operation, an effect describes
what it does, and a grant assigns a permission within a scope.

Bind direct grants to the verified owner principal, applicable context, permission,
provider and instance, reviewed version and contract, plus relevant resource restrictions.
Combine only compatible grants in one context. Require every right and let mandatory
restrictions prevail. Reassess material changes. New requirements need explicit grants.
No wildcard, normalization, prefix inheritance or automatic group expansion.

Only the admitted current OS owner receives this baseline. System contract version
0.1.0 uses optional lazy `system.native/default`. Runtime permissions bind the named
operation and running instance directly. Access categories distinguish checks without
creating seven new permission IDs.

| Permission / access category | Initial owner | Other / unknown |
| --- | --- | --- |
| system.os.read | Allow scoped | Deny |
| system.cpu.read | Allow scoped | Deny |
| system.memory.read | Allow scoped | Deny |
| system.uptime.read | Allow scoped | Deny |
| system.hostname.read | Allow scoped | Deny |
| system.info.read | Allow only with all five member rights | Deny |
| discover approved capabilities | Allow scoped | Deny |
| inspect approved bindings | Allow scoped | Deny |
| resolve_scope for approved fully visible scopes | Allow only if completeness established independently of present bindings | Deny |
| activate approved lazy System Provider | Allow with distinct check | Deny |
| disclose_codes for approved portable errors | Allow scoped | Deny |
| runtime.logging.level.set | Allow distinct Runtime permission | Deny |
| runtime.shutdown | Allow distinct Runtime permission | Deny |
| IPC permission administration | Deny | Deny |
| Unfiltered internal diagnostics | Deny | Deny |
| Privileged operations | Deny | Deny |
| Unknown/future capabilities | Deny | Deny |

For **invoke**, require the selected read and every applicable member.
[read_info](../../src/system_provider.cpp) remains one invocation. Only actual collection
failures after authorization may yield partial data. For **inspect**, filter exact bindings
and nested references. **discover** authorizes only approved metadata. For **resolve_scope**,
prove full visibility from policy independently of the current matches before abbreviated
resolution. Incomplete scope must never reveal hidden existence via `not_found` or
`ambiguous`, even when empty. Check visibility before revealing saturation.
**activate** separately covers reviewed factory effects. **disclose_codes** permits
only approved portable causes, with nested and outer diagnostics filtered independently.

**startup** belongs exclusively to internal approved eager composition. A null caller
cannot act as a wildcard. Cleanup authority covers only owned acquisitions.
Use the explicit baseline when optional configuration is intentionally absent.
Apply selected configuration only as subtraction. Validate permissions, ownership, integrity,
bounds and complete construction before publication. Unknown entries, inaccessible selected
files or partial failure reject startup. Restart to change policy. Defer role, attribute,
relationship and delegation models.

## Commitment order

[Dispatch](../../src/registry.cpp) calls a host Authority with an AccessRequest.
Only allow permits. Deny and uncertain refuse. Existing checks after waits and activation
remain separate from [Runtime commitment](../../src/runtime.cpp). The official composition
must add joint ordering without weakening existing failure precedence.

| Stage | Required observable ordering |
| --- | --- |
| Resolve and reserve | Bound work before dispatch, refuse early, prove visibility, reserve bounded capacity and check invocation rights. |
| Wait | Revalidate after wake. Distinguish request cancellation, context invalidation, quarantine and global stop. |
| Activate if lazy | Authorize and commit the factory separately. A committed activation may survive later invocation refusal. |
| Prepare each protected effect | Refresh rights including invocation after activation. Obtain any [mandatory intent](audit.md) outside admission locks. |
| Commit | In one logical order check the same valid context, applicable policy, Runtime admission and required live proof. Prior invalidation or stop wins against new business effects. |
| Execute | Release admission locks first. Commitment permits work without guaranteeing success. Later invalidation allows only contractual cooperative cancellation. Drain non-interruptible work. |
| Publish | Filter outcome and separately order disclosure against invalidation. Suppress if ineligible. Already admitted bytes cannot be recalled. Never retry mutations implicitly. |

Document lock order before implementation. Keep the commitment short. No evaluator reentry,
provider, user callback, arbitrary sink or blocking external I/O under admission locks.
Use bounded policy evaluation without decision caching. Contain exceptions and allocation
failure, distinguish filtered internal faults from ordinary refusal, close dependent
admissions and apply [integrity rules](../architecture/runtime.md). See the
[approval gates](verification.md) for unresolved mechanisms.
