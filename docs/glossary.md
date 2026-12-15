# Terms and versions

- **Atlas** lists [possibilities](vision/capability-atlas.md). The [catalog](capabilities.md)
  records decisions and evidence. A **registry** holds one host's actual composition.
- **Capability** names a typed operation. A **binding** associates that contract with one
  provider instance. **Availability** describes an observation. A **grant** permits an effect.
  The trusted host supplies identity and authority in process.
- **Driver** owns one synchronous lifecycle operation. **Admission** determines whether
  work may proceed. **Quiescence** means no work remains that could access released state.
- **Result** carries success or one expected failure. A successful **partial report** retains
  failed sections. An absent optional field can occur in a complete report.
- **ADR** preserves an architecture decision. **DD** identifies a detailed design and **DOC**
  a documentation design. The suffix identifies a decision independent of path or revision.
- **0.0.1** identifies the linked engine. **0.1.0** is the exact version of each of the six
  system contracts. **v0.1.0** names the [planned release](releases/v0.1.0.md).
  Integration into main records a source revision. Support requires separate qualification.

## Long-term architecture

- **Universal composable architecture** is the [long-term direction](vision/universal-architecture.md)
  for open-ended modeling, execution, interaction and integration.
- **Metamodel** describes model elements such as types, relations and contracts. **Reflexivity**
  allows the system to describe elements of its own model without conferring authority.
- **Composed capability** is a reusable operation built from compatible capabilities, with
  explicitly defined effects and guarantees.
- **Generative UI** means contextual interface generation, including deterministic generation
  from contracts and optional AI-assisted generation. It is not a requirement for AI or a
  dependency of the minimal Core.

## Local security

A **principal** identifies a subject within an authority domain. A **context** binds
verified evidence to host-owned caller state. A **grant** assigns scoped permission.
**Commitment** admits an effect. **Publication admission** separately permits disclosure.
See [DD006 enforcement](security/authorization.md).
