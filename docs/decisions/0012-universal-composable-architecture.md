# ADR 0012 Universal composable architecture

**Accepted long-term architectural direction** · Detailed contracts and implementation open

## Context

Universal Engine must accommodate an open-ended range of computing domains without implementing
every existing application. The owner has approved the integration of the universal architecture
vision into the documentation. The [foundations](0001-foundations.md), [extension boundaries](0009-public-interfaces-and-extensions.md)
and [subsystem directions](0010-long-term-architectural-directions.md) remain applicable.

## Decisions

| ID | Direction |
| --- | --- |
| UCA-01 | Unify accessible functionality through independently versioned capabilities, native providers, external adapters and optional extensions. No domain is excluded by design. |
| UCA-02 | Evolve a semantic, extensible, introspectable model of resources, types, values, relations, contracts and contexts. Allow descriptions of the model itself, without granting authority to modify trusted invariants. |
| UCA-03 | Make compatible capabilities composable into reusable capabilities. Preserve authorization, effects, failure semantics and resource limits through composition. |
| UCA-04 | Include universal interaction in the project ecosystem through independent clients, declarative descriptions, deterministic generated interfaces, custom extensions and optional AI-assisted generation. Keep the daemon headless-first. |
| UCA-05 | Support interchangeable knowledge and intelligence providers. Treat Anytype and llama.cpp as illustrative integrations, not mandatory dependencies or universal stores or reasoners. |
| UCA-06 | Preserve a minimal portable core, local-first operation, modular and federable deployment, explicit trust boundaries and incremental delivery. |

The [universal architecture vision](../vision/universal-architecture.md) explains the model,
interaction, composition, integration, coverage and open design questions. The directions
are not approval to implement unresolved contracts or add dependencies.

## Rationale and alternatives

A fixed all-in-one application would duplicate mature software and impose a finite domain list.
A single mandatory knowledge database or model runtime would constrain portability and
replacement. An untyped universal payload would weaken validation and obscure domain semantics.
A GUI embedded in the daemon would compromise headless and minimal deployments.
Prefer common contracts with specialized implementations and independent clients. Use a shared
semantic vocabulary only where it improves interoperability; preserve native representations
and domain-specific guarantees.

## Consequences

Universal Engine is the integration and execution layer, including an independently deployable
interface ecosystem. Knowledge and AI remain optional providers. Security, provenance, resource
budgets and contract compatibility constrain all effects. Full generality is a design goal,
not a demonstrated capability or a guarantee of all computations, actions or interfaces.
The [first release](0011-first-release-and-implementation-strategy.md) and its security sequence
remain unchanged. Choose detailed designs through focused review when concrete needs arise.
