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
credentials separately. These are native design constraints, with [isolated IPC evidence](../evidence/README.md#ipc-checks).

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

## Portable policy contract

[Task 013.1](../design/013.1.md) implements a portable subset for trusted in-process
composition. Build `Universal::Security` with `UNIVERSAL_SECURITY=ON` (default).
OFF omits the library and its tests. The library links Registry. The internal
[System adapter](../../src/system_policy.hpp) requires SystemRegistry only in compositions
that use it. SystemNative is independent. The CLI has no Security dependency.

### Values and admission

The public [security header](../../include/universal/security.hpp) exposes structural
values, borrowed removal keys and move-only context and lease handles. It exposes no
issuer. `Principal::windows` takes the exact revision 1 SID bytes, including an eight-byte
header and zero through fifteen four-byte subauthorities. Count determines length, so
canonical zero-filled internal tail storage cannot equate two different lengths.
`Principal::linux_uid` checks a 64-bit unsigned input before conversion, accepting
0 through 4,294,967,294. Malformed input returns `invalid_argument`. Equality compares
kind, all 16 domain bytes and native value. Only a trusted issuer can associate a domain
with an authority. Preserve it within that scope, use distinct identifiers for independent
authorities and refuse ambiguous scope. Zero has no special privilege. The fixture uses
one local domain and a distinct comparison domain. Persistence and acquisition are open.

[Evidence](../../src/security_internal.hpp) owns a Principal and separate provenance,
identity, domain and restriction facts. Only the [test fixture](../../tests/security/check.hpp)
defines the issuer for simulated evidence. The reviewed simulation requires established
identity, domain and restrictions, with restrictions preserved. Only peer transport is
inapplicable because the host is in-process. Unknowns and incompatible restrictions
refuse owner and caller admission with `permission_denied`. An admitted different
principal receives no rights. [Experimental process evidence](../architecture/platforms.md#experimental-process-profiles)
can bootstrap the owner only. Native peer issuance and refresh remain open. C++ access control guards against mistakes within a trusted process.
Hostile in-process code already has host privileges.

### Host procedure and lifetime

1. In a trusted fixture assemble `system_plan` from the exact reviewed factory with
   `FactoryEffects::construction_only`. Keep captures alive until release. Assembly may
   allocate and throw. Treat failure as failed startup. Call `Boundary::compose` with
   eligible owner evidence, the consumed plan and optional borrowed removals. Keep all
   views stable through return. Do not retain aliases to transferred providers.
2. On success retain the state and transfer exclusive Registry ownership into Runtime
   before starting. The installed Authority holds shared state without a back reference.
   Restrict direct access to state and diagnostics to trusted code.
3. Call `Boundary::admit` for fresh eligible evidence. Keep the unique Context stationary
   while other threads use it. Call `Context::acquire` and hold its
   Lease from before borrowing `caller()` until after list, describe or invoke returns,
   including queueing, activation and provider work. Never retain or serialize the address.
   See [controlled host](../../tests/security/check.hpp) and [concurrent use](../../tests/security/identity.cpp).
4. Invalidate definitively on change, then use a fresh Context. Destruction also invalidates.
   A retained handle or lease pins the slot and shared state. The final release destroys
   the association before reuse. No legal borrow can outlive that release. A stale pointer
   cannot distinguish a successor. Stop and join Registry users before Runtime destruction.
   A surviving lease retains only state, never the Registry.

One state mutex serializes slot creation, validity, ownership, lease counts and the initial
association check. Slot emplacement and handle transfer need no heap allocation. No external
callback, I/O, Registry lock acquisition or drain occurs under this mutex. Evaluation linearizes at
the validity check and finishes against immutable policy outside the lock. Invalidation
can return while a previously ordered evaluation or effect is running. It closes future
acquisitions and evaluations. Lock failure during acquisition or admission gives
`internal_error`. An integrity failure locking for noexcept invalidation or release is fatal.
See [coordinated admission](#coordinated-admission) for effect and publication ordering.

### Composition and removal keys

The trusted assembly plan is internal. It pairs each actual factory and binding set with
a reviewed provider template and effect assertion before transfer. Review the callable
itself to establish construction without collection. Neither its type nor its name
establishes behavior. [Validation](../../src/security_policy.cpp) checks actual provider,
instance, requirement, activation mode, typed bindings and dispatch functions. Compare
exact contract tags, versions, input/output types and unique unordered requirements against
reviewed definitions. The System adapter pins the six IDs, signatures, version 0.1.0,
read kind and leaf/aggregate sets independently of [canonical definitions](../../src/system_registry.cpp).
Copy bounded contracts and detach binding storage for Registry. DD005 validates the same
composition including duplicates, member leaves and same-instance coverage before return.
No factory runs during review. No partial instance escapes on failure.

The owner is fixed once per policy. Grants bind permission IDs to reviewed reads at the
exact target. Other Access categories use explicit rights. For configuration supply
`std::nullopt` for the baseline or a nonempty span of `Removal` records. An empty selected
span, invalid key, duplicate, unavailable entitlement or malformed composition fails with
`invalid_argument`. Addition has no representation. Never convert a selection failure
to absence. Restart for changes. Each removal matches the full tuple below exactly.

| Access | Selector and capability field | Decision |
| --- | --- | --- |
| discover | Empty and empty | Authorize list, still filter each row |
| resolve_scope | Empty or provider only, read ID | Require explicit completeness for that precise scope before lookup |
| inspect | Exact, read ID | Authorize key knowledge, including explicitly reviewed absence. Descriptor checks also require an actual binding |
| invoke | Exact, permission ID | Require read and all declared permissions and members within this context |
| activate | Exact, empty | Require approved lazy factory plus invocation rights on the requested descriptor and members |
| disclose_codes | Exact, read ID | Require invocation and applicable disclosure rights. DD005 still strips raw details |
| startup | Exact, empty | Only explicitly reviewed eager factory, null caller, no descriptor or capability. Absent from System baseline |

Every client call needs an associated valid lease. Discover and resolution omit descriptors.
Inspect supports both forms. Activation, invocation and disclosure require matching descriptors
and visible keys. Reject inconsistent fields or unknown Access. Visibility includes all
direct members. Compute completeness after reductions against every actual binding regardless
of state, including disabled siblings. An explicit scope entitlement can cover zero matches.
Check each reviewed exact aggregate key and all its direct members even where that
aggregate is absent. Removing exact knowledge of a member closes the covering aggregate
scopes even without an exact aggregate entitlement. This affects the capability-only
scope and that provider's scope. An independently complete provider retains its own
visibility. Absence alone grants nothing. Removing invocation can leave discovery intact.
Removing activation affects future lazy acquisition. Active use still checks invocation. Both planned
Runtime IDs are excluded from executable policy. Only `Reason::permitted` maps to allow.
Ordinary refusals give deny. Evaluation faults give uncertain. Both refuse access.

### Resource accounting

Fixed simultaneous ceilings per instance have no tunable or unlimited setting.

| Resource | Maximum |
| --- | ---: |
| Retained slots, including invalidated entries | 64 |
| Secured calls across all phases, per context | 256 total, 16 per context |
| Invocations including waiters | 256 total, 64 per instance, lower DD005 limits apply |
| Stack events with two intrusive links | 256 total, one per waiting call |
| Direct invocation grants, other access entries, selected reductions | 256 each |
| Reviewed contracts, bindings | 256 each |
| Effects, permissions, direct member references per contract | 16 each |
| Sum of those three list lengths across contracts | 4,096 |
| Policy text | 1,048,576 bytes |
| Identifier, segment, segments per ID | 255 bytes, 63 bytes, 16 |
| Instance | One segment |
| SID, UID, domain | 68 bytes, 32 bits, 16 bytes |

Use the [shared DD005 parser](../../src/identifier.hpp). Each provider consumes at least
one binding. Each slot checks lease count before increment at floor(INT32_MAX / 65),
leaving shared ownership headroom on both targets. The host must also bound concurrent
work and its own references. Under the slot mutex an empty slot is reserved and published
in one nonthrowing operation. Exhaustion and allocation failure give `resource_exhausted`.

Charge every stored descriptor ID, effect, permission and member ID plus each occurrence
of provider, instance and capability in a grant or access entry, including disabled rights.
Reductions are borrowed and fold into enable bits. Completeness and binding flags add no
text. Bound input cardinalities and use checked subtraction before policy copies.
The host owns prior assembly allocations and captures. The Registry owns a separate
DD005 copy of the validated metadata and its indexes. During construction these coexist
with the plan and policy. Vector capacity, terminators, object storage, allocator overhead,
fixed slots and construction scratch are separate from logical text. See [measurements](../evidence/policy.md#measurements).
Evaluation uses bounded scans with no worker, polling, I/O, history or cache.

## Commitment order

[Dispatch](../../src/registry.cpp) calls a host Authority with an AccessRequest.
Only allow permits. Deny and uncertain refuse. Existing checks after waits and activation
use separate [Runtime checks](../../src/runtime.cpp) for legacy hosts. Reviewed
compositions add the ordering below for controlled reads.

| Stage | Required observable ordering |
| --- | --- |
| Resolve and reserve | Bound work before dispatch, refuse early, prove visibility, reserve bounded capacity and check invocation rights. |
| Wait | Revalidate after wake. Distinguish request cancellation, context invalidation, quarantine and global stop. |
| Activate if lazy | Authorize and commit the factory separately. A committed activation may survive later invocation refusal. |
| Prepare each protected effect | Refresh rights including invocation after activation. Obtain any [mandatory intent](audit.md) outside admission locks. |
| Commit | In one logical order check the same valid context, applicable policy, Runtime admission and required live proof. Prior invalidation or stop wins against new business effects. |
| Execute | Release admission locks first. Commitment permits work without guaranteeing success. Later invalidation allows only contractual cooperative cancellation. Drain non-interruptible work. |
| Publish | Filter outcome and separately order disclosure against invalidation. Suppress if ineligible. Already admitted bytes cannot be recalled. Never retry mutations implicitly. |

Keep the commitment short. No evaluator reentry,
provider, user callback, arbitrary sink or blocking external I/O under admission locks.
Use bounded policy evaluation without decision caching. Contain exceptions and allocation
failure, distinguish filtered internal faults from ordinary refusal, close dependent
admissions and apply [integrity rules](../architecture/runtime.md). See the
[approval gates](verification.md) for unresolved mechanisms.

## Coordinated admission

The [reviewed composition](../../src/security_policy.cpp) installs a private adapter
that owns the [admission state](../../src/admission.hpp). Construction checks adapter
type, evaluator and domain identity before returning the validated Registry. Only public
DD005 assembly selects the legacy path. The [typed interface](../../include/universal/registry.hpp)
owns each visit through return. [Dispatch](../../src/registry.cpp) separates activation
from invocation, registers one-shot waits and gates every consumer result. Trusted
diagnostics stay host-only. See [controlled races and cost](../evidence/enforcement.md).

### Lock and lifetime proof

Use Registry (R), context state (S), Runtime (T) in that order, releasing in reverse.
The [control and proof coordinator](../../src/audit/coordinator.cpp) adds the Audit admission lock
between S and T. A live visit pins the association while storage runs unlocked. The
[ordering tests](../../tests/audit/admission.cpp) exercise both stop and invalidation orders.
Each owner association receives only the Runtime permissions explicitly selected by the
trusted composition. Both default to denied and count against the direct grant cap.
Process bootstrap evidence cannot be admitted as a caller. The proof never grants policy rights. The normal read path stays independent of Audit.
Runtime owns lifecycle, driver, token dispatch, diagnostics and the original absolute
deadline under T. Startup, rollback and reverse cleanup invoke hooks outside T. Stop
closes admission under T before dispatching callbacks outside T. Cleanup waits for dispatch
and Registry stop clears started under R and waits with R released for all visits. Neither
driver handoff nor quiescent destruction adds a reverse edge. Registry diagnostics take
R alone. Factory, provider, projection and close run unlocked. Legacy reservations and
instance generation waits retain R then T and the unlocked stop callback.

For reviewed reads the immutable policy checks the exact row, selector, action and all
members outside commitment locks. A live lease pins the same entry through final return.
The noncopyable visit adds independent request counts before resolution and holds any
reservation and exclusive use until transfer or disposal. With R and S held, ownership and
validity cannot change. A successful check under T orders the effect against stop while
S still excludes invalidation. Only nonthrowing stage bookkeeping follows before unlock.
Neither later closure can revoke that effect. Internal eager startup uses the exact reviewed
null-caller grant and R then T without a client. Cleanup needs no new grant. Future
mandatory evidence would need live validation here after unlocked I/O. There is no proof,
client mutation, logging control or shutdown permission in this slice.

| Transition | Protection and ownership |
| --- | --- |
| Admit, reserve and acquire | Check lifecycle under T last. R protects visits, reservations and exclusivity. S protects association and request count. |
| Register | Under R then S, recheck validity, busy and T before linking one stack event into both lists. |
| Invalidate or destroy owner | S alone permanently clears validity and signals that entry's list before unlocking. No drain or R. |
| Release provider | R alone suffices to signal that instance's list while clearing busy. |
| Dispatch stop | Scoped callback only signals its event. Construct and destroy outside locks, including inline late delivery and synchronization on destruction. |
| Remove and rearm | After callback destruction, unlink under R then S before the event dies. Retry with a fresh event and recheck all predicates. |
| Release and reclaim | The visit destructor returns counters once under R then S. The lease outlives the visit. Last lease and owner release reclaim under S. Join users before destroying Runtime. |

Registration serializes with both lists' signalers. Earlier release leaves the slot free
or a new owner responsible for release. Earlier invalidation refuses registration. Earlier
stop closes T, and stop between registration and callback construction reaches the callback
even if registration runs it inline. Check T again before sleeping and on retry. Sequentially consistent store followed by notify
and wait(false) cannot miss an earlier true value. No reset occurs while a notifier can
refer to the event. Wake grants nothing. Scheduling and provider completion have no time
bound. No fairness, forced interruption or polling is assumed. The proof relies on the
existing bounded, nonblocking Runtime stop callback contract. The wait record spans the
whole callback lifetime, including concurrent signal completion. Standard library
implementation details can cause other threads to wake internally.

Admission scans at most 64 association pointers, comparing addresses without dereferencing
foreign callers. The reviewed adapter owns the same state and derives owner eligibility
from immutable evidence at slot creation. Multiple calls on a stationary lease each use
one visit, without another shared reference. Invalidated work keeps its quotas. One event
holds two next pointers. Linking both is one nonthrowing section with no partial exit. Registration takes constant work, unlink and notification traverse
at most 16 context or 64 instance records. At the last successful insertion at least one
request owns the busy provider, leaving at most 255 linked records, including earlier
signals awaiting removal. No overflow or counter rearming is needed. List copies at most
256 visible descriptions, each checked against at most 16 members. Policy scans at most
256 contracts and 512 rights per search. Vector capacities, thread stacks, provider
payloads and future transport buffers have separate costs.

### Publication and errors

Entry first requires a started, running Registry (invalid_state), then an associated,
valid owner lease (permission_denied), then free request capacity (resource_exhausted).
After admission, malformed keys or wrong type/version give invalid_argument. Scope
visibility precedes lookup, exact visibility precedes invocation quota, and reservation
precedes invocation authority. Only allow grants access. Allocation exhaustion gives
resource_exhausted. Recoverable synchronization setup failure gives internal_error.
Loss of ownership integrity during release or post-effect bookkeeping terminates.

| Prepared result | Running and valid | Stop accepted and valid | Invalidated before final gate |
| --- | --- | --- | --- |
| Invocation success, partial report, provider or projection error | Filtered outcome | Same outcome while draining | permission_denied |
| This request's failed factory | Permitted portable cause or unavailable | Same filtered outcome | permission_denied |
| List, description, absence, ambiguity, unavailable, shared failure, denial or other precommit result | Only entitled information | cancelled | permission_denied |
| Successful factory without invocation | No payload of its own | cancelled | permission_denied |

Final admission checks validity first under S, then T for precommit results. Earlier
publication wins even if invalidation precedes the final nonthrowing move. A filtered
refusal needs no sensitive admission. The immutable decision covers only the prepared
result in this visit. A provider success followed by projection failure remains a
success internally with failed projection. Unexpected exceptions still quarantine.
Undisclosable causes become unavailable and native details stay internal. No refusal
implies rollback or permits automatic retry. IPC must independently admit transmission.
