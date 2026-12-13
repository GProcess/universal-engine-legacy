# Security architecture specification

**Accepted design requirements** · Implementation planned

[ADR 0005](../decisions/0005-security-architecture.md) records the security decisions. The
[threat model](threat-model.md) describes the assets, trust assumptions, and limits these
controls address. High security assurance is a design objective. Claims about protection,
product equivalence, certification, or compliance require verification in the applicable scope.

## Identity and transport

Obtain local caller identity from trusted operating system mechanisms associated with the local
transport. Start with OS user identity. It cannot distinguish every application running under
that user. Add stronger application identity when a use case needs it. The
[local IPC specification](../architecture/ipc.md#transport-and-trust) defines the accepted transport
families, local endpoint protections, and server verification requirements. Resolve the native
identity and ownership verification details before exposing the interface. Design mutual
cryptographic remote authentication with distributed networking.

## Authorization and discovery

[DD005](../architecture/registry.md) implements in-process enforcement with a trusted host
authority. Its controlled policies exercise scope visibility, metadata filtering, activation,
per-operation checks and diagnostic disclosure. Production identity and grants remain planned.

- Start with direct grants and an explicit, limited owner policy for the current OS user. Deny
  other access by default. Introduce role-based and attribute-based controls when justified.
- Authorize every operation before provider or runtime execution. Fail closed if identity,
  permissions, or their applicability are uncertain. Apply restrictions by resource and context
  when the contract needs them. Require the permissions for every effect of an aggregated
  operation, and evaluate any permitted partial result under its contract.
- Restrict and audit permission administration. Filter discovery when capability metadata or
  availability would disclose restricted information. Add stronger authorization or confirmation
  for sensitive operations when justified.
- Bound connections, requests, inputs, and workloads. The first release uses strictly local IPC.
  Review the trust model and controls before enabling a future network listener by default.

**Target capability invocation.** The engine establishes identity and authorizes the requested
effects before executing an operation. A denied or uncertain request ends at the engine. A
permitted request reaches a provider or a runtime control operation, and the engine filters the
result for the caller. The sequence describes the decision order, with mechanisms still open.

```mermaid
sequenceDiagram
    accTitle: Target capability invocation and authorization
    accDescr: Identity and grants precede required intent and joint admission. Only committed operations execute. Disclosure requires separate admission.
    participant C as Local client
    participant E as Engine trust boundary
    participant O as Provider or runtime operation
    C->>E: Request a capability operation
    Note over E: Establish OS identity and authorize the requested effects
    alt Denied or uncertain identity or permission
        opt Response eligible
            E-->>C: Filtered denial
        end
    else Explicit authorization
        Note over E: Require applicable durable intent and joint admission
        E->>O: Execute only after commitment
        O-->>E: Outcome
        opt Disclosure admitted for valid context
            E-->>C: Filtered outcome
        end
    end
```

## Privilege separation

Reject privileged v0.1.0 startup. Place any privileged helper in a separate, minimal,
optional component that exposes only explicit operations. Require explicit installation and
appropriate administrator consent for privileged components. Require independent uninstallation
from the engine where feasible. Follow platform signing rules and use restricted interfaces,
strict input validation, and specialized testing. Preserve native OS protections.

A privileged helper must authenticate applicable callers and enforce its own restricted
authorization policy before performing an operation. Apply both checks to daemon requests.
Daemon origin alone confers no authority. The exact helper policy and verification mechanisms
remain open.

Consider user-mode system extensions when justified. Specialized kernel components remain an
optional future direction only where safer alternatives are insufficient. Apply the same explicit
installation, consent, signing, interface, and testing requirements to privileged extensions.

**Target privilege separation.** Ordinary work stays in the unprivileged domain. A request for
elevated access crosses a separate boundary, where the optional helper verifies the caller and
applies its own policy before accessing the protected resource.

```mermaid
flowchart LR
    accTitle: Target privilege separation
    accDescr: The unprivileged engine authorizes its operations. A separate helper authenticates callers and applies its own policy even for daemon requests.
    caller["Authenticated local client"]
    subgraph normal ["Unprivileged domain"]
        daemon["Engine authorization boundary"]
        ordinary["Ordinary provider or runtime operation"]
        daemon -->|Authorized| ordinary
    end
    subgraph privileged ["Separate optional privileged domain"]
        helper["Minimal helper authenticates and authorizes"]
        resource["Protected OS resource"]
        denied["Deny at helper boundary"]
        helper -->|Allowed by helper policy| resource
        helper -->|Denied or uncertain| denied
    end
    caller --> daemon
    daemon -->|Request allowed by engine| helper
```

## Extension trust, secrets, and audit

Require explicit least-privilege grants for every extension. A permission declaration describes
requested access. An authorization decision applies actual grants to an operation. Enforced
isolation requires enforceable restrictions appropriate to the execution boundary. Admit native
extensions in process only when explicitly trusted. Document their actual access because their
code can use the privileges of the host process. See the [extension specification](../architecture/extensions.md#execution-and-isolation)
for boundary requirements. The grant and enforcement mechanisms remain open.

Use established secret storage mechanisms. Keep secrets out of ordinary logs and redact them
from audit records. Keep security audit events independent of ordinary logging thresholds,
including `off`. Apply the [persistent audit contract](audit.md). Retain the opt-in
telemetry policy from [ADR 0001](../decisions/0001-foundations.md).

## Integrity and assurance

- Evolve the threat model as the attack surface changes. Apply defense in depth through safe C++,
  explicit ownership, bounded operations, and strict input validation. Enable relevant compiler and
  linker protections where supported and verified. Add sanitizers and dynamic analysis progressively.
  Fuzz parsers, protocols, and critical trust boundaries as those interfaces are introduced.
- Plan signed official distributions and verifiable manifests while allowing independent custom
  builds. Verify components according to trust policy and release risk. Add provenance, software
  bills of materials (SBOMs), and reproducible builds where feasible. Design authenticated updates,
  version policies, and secure recovery using established cryptographic implementations.
- Prevent or detect unauthorized modifications within the stated threat model. Reject or isolate
  components after integrity failures and terminate when engine integrity is compromised. Consider
  hardware-backed trust and attestation only when deployment needs justify them.
- Collect only what targeted security checks require. Avoid unnecessary permanent surveillance.
  Respect OS protections and authorized security tools. Preserve transparency, privacy, consent,
  and authorized owner control.
- Introduce Standard, Hardened, and High Assurance profiles progressively. Higher profiles must
  strengthen the baseline. Fundamental security controls apply in every profile. Define profile
  boundaries with evidence and measure the performance and resource cost of security controls.
- Require regular security reviews and tests, with independent audits before critical deployments.
  Use the relevant guidance from [NIST SSDF](https://csrc.nist.gov/projects/ssdf),
  [SLSA](https://slsa.dev/spec/), [OWASP](https://owasp.org/), [MITRE CWE](https://cwe.mitre.org/),
  and each supported platform as references.

**Target defense in depth.** Build-time verification and distribution trust complement runtime
identity, authorization, isolation, and integrity response. Targeted auditing and assurance work
provide evidence about those layers. The diagram groups controls across the software lifecycle.

```mermaid
flowchart LR
    accTitle: Target defense in depth
    accDescr: Build verification, distribution trust, runtime enforcement, integrity response, and assurance are complementary layers.
    layers["Layered security controls"]
    build["Safe C++ and verified build protections"]
    supply["Artifact verification and authenticated updates"]
    access["Identity, authorization, and privilege separation"]
    contain["Isolation and integrity failure response"]
    review["Targeted audit, testing, and independent review"]
    profiles["Progressively stronger profiles"]
    layers --> build
    layers --> supply
    layers --> access
    layers --> contain
    layers --> review
    profiles -->|Strengthen| layers
```

Exact enforcement, integrity, distribution, and deployment mechanisms remain in
[open design questions](../architecture/overview.md#open-design-questions).

## Official daemon

[DD006](../design/DD006.md) refines the foundation. The generic trusted host remains
available. Production identity, immutable policy and independent audit are mandatory
for the planned daemon. Never substitute a legacy callback when a guarantee is missing.
Follow [identity and enforcement](authorization.md), [durability](audit.md),
[Runtime ordering](../architecture/runtime.md#secure-host) and [approval gates](verification.md).
The [portable policy](authorization.md#portable-policy-contract) covers a simulated host
through [coordinated publication](authorization.md#coordinated-admission) of reviewed reads.
Its lifetime protection ends with the synchronous borrow.
The sequence above elides refusal after an initial allow. Failure to establish durable
intent or final admission suppresses execution. Denials also require eligible disclosure.

## Secure Interaction

Group F defines future optional work independent of Core and the main UI. Qualify
authentication, authority, presence, verification, protected output and input, specific
consent and elevation separately. Require all applicable guarantees. Neither a signed
challenge nor native elevation establishes informed business consent.

The owner highlighted application-created [Windows desktops](https://learn.microsoft.com/en-us/windows/win32/winstation/desktops)
independent of [UAC](https://learn.microsoft.com/en-us/windows/security/identity-protection/user-account-control/how-user-account-control-works).
The design review confirmed the [KeePass 2.x example](https://keepass.info/help/base/security.html).
Norton remains unverified. Prototype desktop creation, ACLs, switching, thread attachment
and restoration later. Never access or imitate restricted Winlogon/UAC UI. Verify actual
OS policy for native elevation. A future helper independently authorizes the exact request.

Use established native verification without collecting raw biometrics. Evaluate Windows
Hello, UserConsentVerifier, FIDO2/WebAuthn presence versus verification, PAM, polkit,
Wayland compositor properties, Apple LocalAuthentication, Keychain and Secure Enclave,
and Android BiometricPrompt and Keystore per property. No portability equivalence follows.

Use a verified channel to a component in the proper session, separate where needed.
Present the exact target, significant parameters and effects accessibly and distinguish
engine UI. Bind consent to these, principal, context, instance/run, operation and contract,
policy conditions, validity and applicable challenge. Recheck rights and evidence after
interaction. Consume once by default at commitment. Reject changed, expired or reused proof.
Bound duration, concurrency and repetition even for agents. Respect refusal, cancel safely
on loss of eligibility and restore the environment after failure, crash or session change.
Audit request, approval, refusal, expiry, consumption and anomalies without secrets.
Deny if safeguards are absent. No automatic remote or ordinary prompt substitution.
Explicit unattended grants suffice for v0.1.0.
