# ADR 0011 First release and implementation strategy

**Accepted release scope and strategy** · Implementation planned · Round 11.3

Set Universal Engine v0.1.0 as the first functional milestone, targeting Windows x64 and Linux x64.
Qualify the current-user foreground engine, initial System Provider and controls, authenticated
local IPC and CLI, and portable binary distribution on both targets.

Approve detailed contracts before implementation. Integrate small vertical slices in the logical
order set out in the roadmap, adjusting the order to reviewed requirements and actual dependencies.
Require CI and explicit owner authorization before merging. Publish official releases only after
qualification and explicit owner approval.

This scope exercises the core, platform, security, and communication boundaries without requiring
future subsystems. The [v0.1.0 release specification](../releases/v0.1.0.md) defines scope and
readiness. The [roadmap](../../ROADMAP.md) defines implementation phases and the
[contribution guide](../../CONTRIBUTING.md#development-strategy) defines review and integration.
### Approved sequencing revision

Refactor the existing repository progressively. Integrate Runtime and Registry in small usable
slices before simplifying either on evidence. Under [DD006 H17](../design/DD006.md#dd006-h17),
supersede the requirement to finish persistent audit qualification before experimental hosting
and the former Linux requirement to supply storage for every experimental run. A build selecting
Linux audit still requires it. This keeps integration testable while storage qualification is
incomplete. [G5](../design/DD006.md#dd006-g5) and required pre-effect proof remain binding for
official operation. No release capabilities were added.

This refines [ADR 0002](0002-initial-functional-scope.md) and [ADR 0004](0004-runtime-and-supervision.md).
