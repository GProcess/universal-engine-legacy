# Initial threat model

The [local CLI](../guides/start.md#try-the-cli) accepts one explicit read-only diagnostic
alongside help and version. The invoking user requests all five sections with current process
permissions. The CLI escapes external text and prints only portable error names on read failure.
Protect console output and redirects, including the hostname. There is no elevation, caller
identity assertion, dispatch, IPC or fallback after denial. Daemon authorization stays separate.

PR #6 integrated the native C++ System
Provider. PR #7 integrated a local lifecycle library for trusted C++ callers.
The official daemon, protected IPC, extension loading, network listeners, and credential storage are planned.
This model guides the design of those subsystems and must
evolve with their trust boundaries.

## Assets and trust boundaries

Protect credentials, personal data, configuration, command execution, engine and extension
integrity, and availability. Treat remote peers, external applications, imported data, and
third-party extensions as potentially untrusted. Document the identity, permissions, and data
that cross each boundary.

The main planned boundaries are the caller and local endpoint, dispatch into providers and runtime
controls, optional privileged helpers, extension isolation, and component and update delivery.
Remote peers add a separate boundary when distributed networking is introduced.

The [native System Provider](../architecture/system-provider.md#trust-boundary) runs with the
trusted caller's existing permissions. It validates and bounds OS-supplied data and can return a
local hostname that requires controlled disclosure. Runtime authorization must precede activation
and every effect of an invocation.

[DD004](../architecture/runtime.md#lifecycle-and-ownership) runs caller-supplied code in process.
Ownership grants no user or runtime permission. The host must trust each component, authorize its
effects and restrict copies of diagnostics, which may contain native details. The factory checks
composition and budget and reserves bookkeeping proportional to the entry count. Hosts must bound
that count and diagnostic text. A blocking callback or hook can prevent progress. Deadlines cannot
force quiescence. Stop concurrent access before destruction and terminate on uncertain integrity.

[DD005](../architecture/registry.md) adds a trusted in-process dispatch boundary. A malicious
request can probe for hidden siblings, race revocation or stop, exhaust slots or extract native
details from partial reports. Require complete scope visibility before abbreviated resolution,
check exact visibility before reporting saturation, filter aggregate references and errors,
and reauthorize after waiting and activation. Bound host inputs and caller concurrency outside
the registry too. Timing and shared load can still be observable. Trusted C++ providers and
policies can bypass process-local checks. Never expose registry diagnostics or a caller object
as user-controlled input. A compromised process requires containment outside this boundary.

## Security requirements

The [security architecture](architecture.md) specifies the planned controls. In particular,
the [invocation sequence](architecture.md#authorization-and-discovery) shows where failed identity
or authorization checks end a request. Validate the applicable controls and abuse cases before a
subsystem exposes a new trust boundary.

## Extension permissions and trust

Evaluate permission declarations, authorization decisions, isolation, and trust assumptions
separately. A native extension admitted in process can use the host process's privileges. Assess
its actual access and review the basis for trusting it. Follow the
[extension requirements](architecture.md#extension-trust-secrets-and-audit) for grants,
containment, and diagnostics.

## Trust limits

Local authentication relies on trustworthy OS-supplied identity and ownership of the local
endpoint. Different applications running as the same OS user can share that identity. The
initial model cannot distinguish all such callers or protect against an attacker who controls
an authorized user's processes. Stronger application identity would need a separate design.

Protections depend on a trustworthy OS and platform. Compromised administrators and kernels can
undermine OS policy and isolation. A compromised hardware trust root can undermine assurances
that depend on it. Document what any integrity or attestation mechanism assumes and what its
verification establishes before making protection claims.

## Verification priorities

| Threat | Planned evidence |
| --- | --- |
| Endpoint impersonation, unauthorized invocation, or replay | Verify endpoint ownership for each native transport. Test denied, uncertain, and inappropriate repeated requests. Check that authorization failures never reach providers or runtime controls. |
| Privilege escalation and malicious extensions | Test independent helper caller authentication and authorization, including requests from the daemon. Verify independent uninstallation where feasible. Test aggregate effects, grants, and isolation where introduced. |
| Path traversal, invalid inputs, and resource exhaustion | Test trust boundary validation, documented data and workload limits, and overload behavior. |
| Credential or capability information disclosure | Review discovery filtering and diagnostic redaction. Verify security audit events remain active at every ordinary logging threshold. |
| Dependency, component, or update compromise | Review provenance and integrity policies and test rejection or isolation on verification failure as those controls are introduced. |

These are verification priorities for planned components. Record the platform, version, tests,
and limitations before claiming a protection has been verified.

## DD006 exposure limits

Treat authenticated clients as untrusted. Trust the OS and hardware, host, in-process code,
Runtime, Registry, production policy and audit. Identity supplies evidence only. Neither
administrator status nor a matching name grants owner authority. A local connection after
remote OS login does not create an engine network listener. Support headless and multiple
owner sessions. Reject privileged startup and detectable restrictions that cannot be
preserved. See [native limits](authorization.md#evidence-chain).

Same-user processes may transfer channels, modify protected configuration or delete audit
data despite permission and structural checks. Neither process separation nor a protected
application desktop guarantees containment. The [KeePass example](architecture.md#secure-interaction)
is independent of UAC, Norton remains unverified and system desktop imitation is forbidden.
Exclude compromised firmware, hardware, kernels and privileged administrators from
confinement claims. Bound abuse without promising availability. Review [risks](../design/DD006.md#risk-crosswalk)
and [storage faults](audit.md) before exposure.

## Local journal boundary

Trust the host for directory selection, clock eligibility and opaque identifier assignment.
Treat stored bytes, namespace entries and recovered correlations as untrusted. The
[bounded recovery procedure](audit.md#implementation-boundary) rejects unsafe metadata,
ambiguous removal and unresolved attempts. Same-user alteration, a plausible false clock
and power failure can defeat local assumptions. Never derive authority from stored data.

## Portable policy boundary

The [local adapter](authorization.md#portable-policy-contract) confines simulated issuance
to trusted fixtures. A forged structural value, foreign Caller, retired lease or incomplete
scope must confer no access. Keep borrowed references within the host and include hidden
siblings in composition review. Immutable reviewed metadata cannot constrain compromised
factory code or detect native identity changes. A client retaining a lease can delay slot
reuse. Bound client work separately and release references promptly. [Joint admission](authorization.md#coordinated-admission)
orders each factory, invocation and portable publication against invalidation. Already
committed work can consume resources and an admitted return can outlive revocation. Keep production
exposure closed pending the [remaining gates](verification.md).

## Experimental foreground boundary

Trust the launcher for the native environment, selected instance and any audit directory.
[Process checks](../architecture/platforms.md#experimental-process-profiles) restrict startup.
Treat console events and signals as unattributed safety requests. Keep the receiver separate
from storage. Explicit instance selection enables only the [local hello](../architecture/ipc.md#experimental-listener).
Every connection starts with fresh native evidence. No configuration or protected control
channel is available. A stalled client can occupy the single slot until timeout. Repeated
local connections can still deny availability.
Without persistent storage there is no durable lifecycle history or proof for protected
effects. Keep client operations requiring evidence disabled (SEC-INV-09). Native safety stop
remains independent (SEC-INV-14). Linux audit builds abort on missing or failed required storage. Never
select an experimental path automatically after refusal.

## Isolated IPC

Only [hello](../architecture/ipc.md#isolated-hello) crosses this boundary, including in the experimental host. Treat all input
as hostile even after admission. The version discloses no provider, account or host data.
No policy lease, engine permission, business dispatch or audit exemption is issued.

- Windows uses a local pipe named ue-SID-instance with a single first instance, remote
  rejection and owner-only DACL. The client checks owner and ACL, server PID, creation
  time, live process handle and primary token. It requests identification only. The server
  acquires the last writer's token after header and payload reads, immediately reverts
  (fatal on failure), checks impersonation level, SID and ordinary token properties.
- Linux uses a filesystem socket in `/tmp/ue-UID-instance/ipc` under sticky root-owned
  /tmp and a verified owner-only 0700 directory. Check socket ownership, SO_PEERCRED UID
  and GID, and the [ordinary profile](../architecture/platforms.md#experimental-process-profiles)
  against procfs with a live SO_PEERPIDFD peer. Missing evidence refuses admission.
- Handles are non-inheritable across exec or Windows process creation by default. Fork,
  deliberate transfer, same-user name substitution, changing restrictions, thread identity
  and process compromise limit attribution. Linux process status samples the leader.
  Connection credentials and last-write evidence cannot prove every byte's original sender.
  A matching account does not authenticate a particular application. Local denial of service
  remains possible. Preserve the official exposure gate and Windows durable audit refusal.
