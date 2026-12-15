# Universal Capability Atlas

**Prospective domain map** · Illustrative opportunities

The Atlas records potential domains, integration approaches, and constraints. A concrete proposal
with a contract and reviewable status belongs in the [Capability Catalog](../capabilities.md).
The Runtime Registry describes capabilities offered by a running engine instance, subject to
availability and authorization. Follow the [core contracts](../architecture/core-contracts.md#capabilities-and-resources)
for registry semantics.

## Initial domain map

Every row is exploratory. The entries describe possible work and carry no release or support
commitment. The [System Provider entries](../capabilities.md#planned-foundation-capabilities)
track implementation and verification separately. All game, language and virtualization
proposals below would remain optional and independent of the minimal Core.

| Domain family | Illustrative opportunity or approach | Constraints to investigate |
| --- | --- | --- |
| Operating systems and hardware | Native adapters for inventory, health, and allowed system operations | OS semantics, hardware access, privileges |
| Firmware, drivers, and devices | Vendor or native management interfaces | Signing, device compatibility, administrator consent |
| Storage, filesystems, backup, and synchronization | Filesystem adapters or integrations with existing backup tools | Data loss risk, locking, consistency, retention |
| Data management, databases, and knowledge systems | Connectors for import, query, metadata, or indexing | Schema mapping, freshness, privacy, portability |
| Networking and telecommunications | Visibility through native or provider APIs | Network permissions, topology, protocol differences |
| [Programming languages and development tools](subsystems.md#programming-and-execution) | General-purpose compiled language, compiler toolchain, assembler, debugger, visual node programming and existing build tools | Reproducible builds, source mapping, target compatibility |
| Language VM | Run language bytecode with explicit access to engine capabilities | Program isolation, permissions, memory and execution budgets |
| Infrastructure, cloud, and orchestration | Connect to deployment or service APIs | Credentials, quotas, offline boundaries, effects |
| System virtualization and containers | Manage guest operating systems and container workloads through host adapters | Hardware support, isolation boundaries, resource budgets |
| Hardware emulation | Model processors, memory and devices for development and testing | Timing fidelity, device coverage, firmware licensing |
| Security, identity, privacy, and integrity | Integrate authorized identity or artifact verification services | Trust roots, consent, data minimization |
| Artificial intelligence | Optional model and planning adapters | Deterministic validation, permissions, data exposure |
| Automation and workflows | Inspectable plans and resumable operations | Idempotency, cancellation, compensation limits |
| Media, creative tools, audio, video, and graphics | Integrate metadata readers or existing production tools | Codec licensing, large payloads, acceleration support |
| [Gaming and game development](subsystems.md#gaming-and-game-development) | Full game engine with graphics, animation, physics, audio, input, multiplayer, scene editing and asset pipelines | Frame budgets, accessibility, network latency, platform rules and licenses |
| Game integrity and advanced anti-cheat | Privacy-preserving protection through server-side validation and scoped game content checks | False positives, player consent, data retention and appeals |
| Productivity and collaboration | Integrate approved document or collaboration services | Access scope, data policies, provider limits |
| IoT, robotics, embedded, and physical systems | Device discovery or controlled integration through native gateways | Timing, safety constraints, stop mechanisms |
| Science, mathematics, engineering, and simulation | Adapters for specialist computation or simulation tools | Units, numeric fidelity, reproducibility, licensing |
| Business, finance, education, healthcare, industrial, and administrative integrations | Domain connectors for authorized data exchange or workflow assistance | Applicable rules, sensitive data, auditability, safety |

## Cross-domain architecture

The [universal architecture vision](universal-architecture.md) defines a direction for
extensible knowledge models, capability composition, universal interaction and optional
intelligence. Potential interfaces include generated forms, dashboards, specialized editors,
multimodal interaction and visual programming. Potential knowledge integrations include
object-based PKM, semantic graphs, provenance, temporal information and formal reasoning.
New domains remain open; the Atlas is not a finite capability inventory.

## Extending the Atlas

Add new or user-defined domains where useful. Record the opportunity, possible integration
approach, known constraints, and design status. Link evidence and the relevant
[design track](subsystems.md#dedicated-design-tracks) as they become available. Add a catalog
entry when a concrete contract or support decision needs tracking. Maintain the Atlas as
documentation during this phase.

## Native security candidates

The universal computing vision includes optional self-protection, anti-tamper, anti-cheat,
endpoint protection, exploit mitigation, cryptography and secure recovery. Potential layers
include user-mode and kernel-mode components, privileged helpers, hypervisors and hardware
trust. Each requires its own threat model, authorization, platform review and recovery path.
These prospective domains remain independent of Core and confer no present protection.

[Secure Interaction](../security/architecture.md#secure-interaction) includes future
application-created protected desktops independent of UAC. The design review confirmed
KeePass, while Norton remains unverified. Never imitate or enter the system secure
desktop. Same-user compromise remains possible.

| Platform | Inventory for component and profile review |
| --- | --- |
| Windows | DEP, ASLR, CFG, process mitigations, restricted tokens, AppContainer, integrity levels, ACLs, App Control for Business/WDAC, Secure Boot, HVCI, TPM, Windows Hello, VBS, DPAPI, Credential Manager, Event Log and ETW |
| Linux | no_new_privs, seccomp, capabilities, namespaces, SELinux, AppArmor, Landlock, Secure Boot, IMA/EVM, TPM2, FIDO2, native secret services and keyrings, Linux Audit and journald |

These are prospects only. Verify each guarantee independently. Never weaken host
protections or install drivers without approval.
