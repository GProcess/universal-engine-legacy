# Universal composable architecture

**Accepted long-term direction** · Conceptual model · Detailed design and implementation open

The goal is architectural universality: accommodate arbitrary future computing domains,
representations, integrations and interactions without redesigning the common foundations.
Universal Engine is a general-purpose capability integration, execution and interaction
ecosystem, not a requirement to reimplement every application or to route every operation
through one process. See [ADR 0012](../decisions/0012-universal-composable-architecture.md)
and the [Capability Atlas](capability-atlas.md).

## Logical architecture

```mermaid
flowchart TD
    accTitle: Universal composable architecture
    accDescr: Humans and machines use independent clients. The engine validates and authorizes capabilities before invoking providers. Knowledge and AI are optional providers, and specialized systems remain independently usable.
    actors["Humans, machines, agents"] --> clients["Independent clients and universal interaction"]
    clients --> contracts["Versioned public contracts and transport"]
    contracts --> engine["Registry, runtime and composition"]
    model["Semantic model and capability descriptions"] --> engine
    engine --> policy["Deterministic policy and effect admission"]
    policy --> native["Native capabilities"]
    policy --> adapters["External adapters and isolated extensions"]
    adapters --> knowledge["Knowledge and persistence providers"]
    adapters --> ai["Optional intelligence providers"]
    adapters --> external["Software, services, devices and infrastructure"]
```

The diagram is logical, not a process or dependency mandate. Clients access common contracts;
the engine resolves, validates and authorizes requests before provider effects. Model
descriptions support discovery and presentation but never confer permission. Providers may
operate independently. Knowledge and AI are optional; the minimal engine operates without
either. Distribution and transport are selected by deployment and contract requirements.

| Responsibility | Direction |
| --- | --- |
| Model | Typed values, identities, resource relationships, schemas and semantic descriptions |
| Registry | Discover and resolve visible capability bindings and resources |
| Runtime | Execute, coordinate, contain failures and manage lifecycle |
| Composition | Combine compatible operations into reusable capabilities |
| Transport | Communicate locally or remotely without fixing a single topology |
| Policy | Enforce authority, permissions, isolation and resource budgets |
| Knowledge | Organize, query, persist, exchange and reason over information through providers |
| Interaction | Render, inspect, edit and invoke through independently deployable clients |
| Intelligence | Optional analysis, generation, planning, perception and reasoning |

These are responsibilities, not mandatory libraries or services. The [core contracts](../architecture/core-contracts.md),
[runtime](../architecture/runtime.md), [registry](../architecture/registry.md) and
[security architecture](../security/architecture.md) govern existing and planned concrete boundaries.

## Semantic and reflexive model

Use the smallest model justified by the current contract. Native typed C++ contracts remain
the initial source of truth; dynamic schemas, representations and semantic mappings can be
introduced at boundaries when needed. Do not require a universal graph database or dynamic
representation in the hot path. The following vocabulary is conceptual, not a committed API
or a claim of mathematical minimality.

| Concept | Role |
| --- | --- |
| Identity and resource | Stable reference to a concrete or abstract entity, independent of its address |
| Value and type | Data, representation, units, schema and constraints |
| Entity and relation | Objects and typed connections, including contextual and n-ary relations |
| Statement and context | Claims, sources, perspectives, uncertainty and scope |
| State and event | Observations, changes, valid time and recording time where relevant |
| Capability and contract | Discoverable operation, inputs, outputs, effects and guarantees |
| Rule and policy | Validation, permitted behavior and constraints; distinct from authority |
| Process | Composition, ordering, conditions and recovery |
| Agent | Human, program, service or AI actor with scoped identity |
| View | Presentation or query over shared data, not a separate source of truth |

Enable descriptions of types, relations, rules, capabilities and views as data where useful.
Introspection and metamodel evolution require versioning, migration, compatibility and
authorization; never permit untrusted descriptions to rewrite the trusted enforcement
boundary. Model temporal, spatial, multimodal, contradictory and uncertain information where
domain needs justify it. Preserve provenance, source identity, data ownership and native
semantics. Prefer stable identifiers, explicit mappings and portable export over duplicated
canonical records. Formal ontologies, graph query languages, inference and vector indexes
are possible optional provider capabilities, not foundational dependencies.

## Capability composition and execution

A composed operation should be exposable as another capability once its contract can
describe inputs, outputs, effects, authority and lifecycle. Support imperative, declarative,
functional, reactive, event-driven and visual workflows where useful, without requiring one
programming paradigm for every provider.

```mermaid
flowchart LR
    accTitle: Example reusable composed capability
    accDescr: An illustrative document workflow reads, analyzes, proposes and writes. Authorization is checked for each effect and modifications require applicable approval.
    read["Read document"] --> analyze["Analyze or classify"]
    analyze --> propose["Propose organization"]
    propose --> approve["Validate and authorize"]
    approve --> write["Apply permitted changes"]
    write --> result["Report outcome and provenance"]
```

This example is illustrative, not an implemented workflow. A composition may invoke local
or remote capabilities, transform values, branch, iterate, wait for events and use checkpoints
when supported. Validate compatibility, preconditions, permissions and budgets at every
relevant boundary. Do not assume transactional rollback across independent providers;
distinguish confirmed effects from indeterminate outcomes, and specify compensation, retry,
cancellation and recovery guarantees per operation. Plans and AI outputs are untrusted inputs.
See [orchestration directions](subsystems.md#orchestration-resources-and-data).

## Universal interaction

Universal Engine includes an interface ecosystem as a project responsibility, not as a GUI
dependency of the daemon. Support headless, API-first use and independent clients. Keep the
interaction model separate from rendering and business contracts.

| Interaction approach | Intended role |
| --- | --- |
| Static and specialized interfaces | Stable workflows, expert tools, domain-specific and real-time interaction |
| Declarative UI | Describe structure, semantics, bindings and constraints independently of renderer |
| Deterministic generated UI | Derive forms, inspectors and suitable views from capability and data descriptions without AI |
| Composable and customizable UI | Reuse components, layouts, dashboards, workspaces and user-defined views |
| Extension-provided UI | Integrate specialized editors, tools and renderers at explicit trust boundaries |
| AI-assisted Generative UI | Propose contextual interfaces and workflows within validated schemas and permissions |
| Multimodal and adaptive UI | Support GUI, CLI, TUI, web, mobile, chat, voice, assistive interfaces and specialized media or spatial clients where appropriate |

Describe input types, validation, units, outputs, errors, availability, effects, risk and
permission requirements. Add optional presentation hints separately from business contracts.
A boolean may suggest a toggle, an enumeration a selector, a time series a chart, and
geographic data a map; semantics and accessibility determine the actual rendering.
Provide a deterministic fallback such as a typed inspector or CLI. Do not require AI,
a particular GUI framework or a single renderer. Preserve accessibility, localization,
keyboard navigation, safe confirmations, explicit targets and feedback for long operations.

Generated views and extension UI must not bypass policy. Route actions through the same
authorized capability boundary as other clients. Validate descriptors, sanitize untrusted
content, isolate executable extensions, restrict secrets and data exposure, and prevent
misleading effect previews. Do not silently execute generated code or plans. Distinguish
rendering failure from operation failure. Exact schemas, component vocabulary, state binding,
event delivery, remote rendering and client technology remain open.

## Knowledge and intelligence integration

Knowledge providers may support personal organization, documentation, object graphs,
ontologies, search, data catalogs and specialized databases. Intelligence providers may
support local or remote models, symbolic computation, reasoning, multimodal perception,
planning and generation. Neither category needs to be a single system. Use authorized
discovery, explicit provenance, selective context, bounded execution and deterministic
validation. Model outputs are not truth or authority. Keep AI assistance and autonomy
optional, revocable and subject to scoped grants.

| Example integration | Potential role | Boundary |
| --- | --- | --- |
| [Anytype](https://anytype.io/) | Object-oriented personal knowledge and organization | Adapter through supported APIs; preserve provider-specific constraints and data portability |
| [llama.cpp](https://github.com/ggml-org/llama.cpp) | Local model inference | Adapter through supported interfaces; model and hardware capabilities vary |
| Other knowledge, reasoning or execution engines | Specialized semantics, computation, persistence or durable orchestration | Independent contracts, compatibility and capability discovery |

These are illustrative candidates, not selected dependencies, implemented adapters, verified
compatibility or endorsements. A personal deployment could combine a knowledge application,
Universal Engine clients and runtime, and an optional inference runtime. Other deployments
may use only the engine, different providers, or no AI. The engine must not become dependent
on any particular PKM, model, database, renderer or orchestration product.

## Universality, constraints and evolution

| Dimension | Architectural goal |
| --- | --- |
| Information and semantics | Represent and connect digitally expressible data and domain meaning |
| Computation and function | Integrate accessible operations and execute supported computable behavior |
| Interaction | Expose operations and data through suitable interfaces, including specialized clients |
| Infrastructure | Adapt to diverse platforms, local and remote deployments, software and physical devices |
| Evolution | Add or replace models, providers, runtimes and clients through compatible contracts |
| Governance | Preserve security, privacy, auditability, ownership, portability, recovery and resource bounds |

Universality is open-ended extensibility, not unlimited expressiveness, access, accuracy,
performance or physical power. Computability, resources, permissions, hardware, protocols,
licensing, safety and domain-specific requirements constrain actual behavior. A generic
interface need not match every specialized tool. Replacement is conditional on contract
compatibility, migration and preservation of guarantees. Avoid forcing lowest-common-denominator
semantics or centralizing all data. Use direct or specialized paths where appropriate.

Keep the portable Core small and pay only for enabled components. Apply local-first and
offline-capable defaults, bounded work, least privilege, failure containment, explicit
consistency and observability. Federate independent systems progressively, without imposing
a central coordinator or universal database. Consider secure secret storage, backup,
restore, migrations, retention, integrity and revocation where applicable. These properties
are requirements and trade-offs, not automatic guarantees of a generic abstraction.

## Incremental delivery and open questions

The [roadmap](../../ROADMAP.md) and [v0.1.0 scope](../releases/v0.1.0.md) remain authoritative.
This vision adds no immediate implementation task, release requirement, public API, dependency
or support claim. Retain the existing security gates and start each subsystem with a useful
vertical slice. The [capability catalog](../capabilities.md) records concrete status.

Before implementation, review and approve the relevant choices: semantic identity and schema
evolution; mapping and provenance; composition and failure semantics; UI descriptors,
rendering and accessibility; provider contracts and data exchange; inference and agent
boundaries; federation and consistency; benchmarks and qualification. Prefer existing
software when its guarantees meet the need. Add new subsystems only when concrete use cases
justify their cost. See [subsystem design tracks](subsystems.md#dedicated-design-tracks).
