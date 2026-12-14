# Local IPC and protocol specification

**Accepted architecture** · [Isolated hello](#isolated-hello) implemented · experimental foreground integration available

[ADR 0006](../decisions/0006-local-ipc-and-protocol.md) records the decision. The
[security architecture](../security/architecture.md#identity-and-transport) defines trust and
authorization requirements, and the [core contracts](core-contracts.md#data-and-types) define
business types independently of the wire format.

## Transport and trust

- Use minimal common interfaces over Windows Named Pipes on Windows and Unix Domain Sockets on
  compatible Unix-like systems. Accept strictly local IPC connections. TCP listeners are outside
  this profile. Prefer native APIs and adopt established libraries when justified.
- Contextualize endpoint identities by OS user and engine instance. Detect collisions explicitly.
  Protect endpoints with platform-appropriate ACLs or permissions. Reject remote access and
  unauthorized connections.
- Authenticate clients through trustworthy OS identity tied to the native connection. Verify
  endpoint ownership and server identity under the platform trust model. Apply per-operation
  authorization before dispatch. Rely initially on appropriate native transport protections and
  introduce encryption when the threat model justifies it.

**Target IPC layers.** A client verifies the local server endpoint. The server verifies the caller,
checks the frame size before processing the payload, and authorizes the operation before dispatch.
The diagram groups responsibilities and leaves native verification mechanisms open.

```mermaid
flowchart LR
    accTitle: Target local IPC layers and trust boundaries
    accDescr: The client checks endpoint ownership. The engine verifies the OS caller, validates message framing and JSON-RPC, and authorizes the operation before dispatch.
    client["Local client verifies server endpoint"]
    subgraph engine ["Engine trust boundary"]
        transport["Native local transport and caller identity"]
        framing["Bounded size-prefix framing"]
        rpc["UTF-8 JSON and JSON-RPC profile"]
        decision["Per-operation authorization"]
        transport --> framing
        framing --> rpc
        rpc --> decision
    end
    operation["Authorized capability or runtime operation"]
    client -->|Local connection| transport
    decision -->|Explicit grant| operation
```

## Framing, representation, and compatibility

- Use a fixed-length size prefix. Validate the declared size before significant allocation or
  payload processing. Bound message sizes, connections, request counts, and applicable deadlines.
- Start with UTF-8 JSON and add binary formats only when justified. Define numeric representations
  per contract and preserve the precision of `int64` and `uint64` values, including for JavaScript
  clients. The mapping for those values on the wire remains open.
- The initial [JSON-RPC 2.0](https://www.jsonrpc.org/specification) profile supports individual
  request-response calls and excludes notifications and batches. A JSON-RPC notification receives
  no JSON-RPC response. Version the engine application protocol independently of the engine
  release and the JSON-RPC specification version. Verify compatibility minimally at first and add
  richer negotiation when required.
- Use opaque textual request identifiers for supported calls. A response carries the request
  identifier when it can be detected. When an error response is appropriate and the request
  identifier cannot be detected, JSON-RPC 2.0 specifies a `null` identifier. Correlation carries
  no automatic retry or deduplication guarantee.
- Reject malformed or out-of-profile messages before business dispatch. Rejected or malformed
  requests must produce no unauthorized business effects. Necessary
  [security audit events](../security/architecture.md#extension-trust-secrets-and-audit) and
  transport-level handling, such as closing a connection, are permitted. Use structured error
  responses where appropriate under JSON-RPC semantics.

## Sessions and outcomes

Support reusable connections and short-lived CLI sessions with clean closure. Allow one active
request per connection initially. Add multiplexing only when justified.

Specify disconnect behavior per operation. Cancellation and retry guarantees require an explicit
contract. Mutations have no automatic retry. Define idempotency where needed. A lost response
can leave the operation outcome indeterminate. See the [consistency rules](../vision/subsystems.md#architectural-consistency).

When possible, acknowledge an authorized shutdown request before closing its connection. An
acknowledgment records acceptance of shutdown. Completion belongs to the
[runtime lifecycle](runtime.md#execution-and-shutdown-guarantees).

## Verification and open details

Plan unit and interprocess tests for compatibility, framing and resource limits, fragmented
messages, malformed input, clean disconnects, and shutdown acknowledgment. Exercise denied
connections, denied operations, and excluded message features. Verify that rejection produces no
unauthorized business effects and that notification rejection produces no JSON-RPC response.
Add fuzzing progressively at parser and protocol boundaries.

The [detailed design backlog](overview.md#open-design-questions) retains production endpoint names and discovery,
peer verification, ownership and impersonation defenses, prefix width and byte order, numeric limits,
RPC methods and schemas, the compatibility handshake, JSON library and integer representations,
exact wire error mapping, connection closure behavior, request correlation details, shutdown
acknowledgment, and concurrency mechanisms.

## DD006 exposure gate

Apply [native evidence limits](../security/authorization.md) and [qualification tests](../security/verification.md).
Acquire actual peer and server evidence in the transport track. Order response admission
against invalidation including shutdown acknowledgment. Preserve uncertainty after lost
responses. Refresh, transfer, exposure, framing limits and public reply contracts remain open.

A [portable publication](../security/authorization.md#publication-and-errors) admits a
synchronous C++ return only. Revalidate separately at actual transport publication, including
for partial data, metadata and errors. A refusal cannot establish whether an effect ran.

## Isolated hello

M2.1 exposes [Universal::IPC](../../include/universal/ipc.hpp) only when UNIVERSAL_IPC is ON.
The library has no Core, Security, Audit or daemon dependency. The
[experimental listener](#experimental-listener) and CLI use it for compatibility only.
Use a trusted host and an ordinary local account. Choose a fresh instance of 1–32 lowercase
ASCII letters or digits. Call `serve` once and start `hello` from another process after the
ready callback. Each call accepts a steady deadline and optional stop token.

**Runnable check** from the repository root with C++23, Ninja, Python 3, CMake and the
manifest baseline of vcpkg. Use an x64 MSVC developer shell or Linux x64 with trusted procfs,
initial user namespace and SO_PEERPIDFD support (Linux 6.5+ with matching headers).
Set VCPKG_ROOT to the bootstrapped checkout. In PowerShell replace `$VCPKG_ROOT` with
`$env:VCPKG_ROOT`.

```sh
cmake --preset debug -DUNIVERSAL_IPC=ON -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build --preset debug --target ipc_probe ipc_protocol
ctest --preset debug -R "^ipc_" --no-tests=error -V
```

Expect two passes and the native success message. An elevated Windows test job checks only
startup refusal and the in-memory protocol. On refusal check the [process profile](platforms.md#experimental-process-profiles),
kernel and endpoint ownership. Never relax permissions or retry automatically. On Linux a
crash can leave a stale directory. Verify ownership and absence of live users before manual
cleanup. Existing names always block server creation.

The client verifies the endpoint before sending. The server admits one connection and one
frame. Both sides check native evidence before parsing. On Windows the server reads the
four-byte header before inspecting the last writer. Each frame starts with an unsigned
big-endian byte count from 1 through 65536. The following **snippets** show the UTF-8 payloads
in order.

```json
{"jsonrpc":"2.0","id":"1","method":"engine.hello","params":{"version":1}}
```

```json
{"jsonrpc":"2.0","id":"1","result":{"version":1}}
```

IDs use the instance character and length limits independently. Require exactly these fields,
a matching ID and the exact raw integer token `1`. The pinned yyjson 0.12.0 reader handles strict UTF-8
JSON without a new dependency. Check full consumption, decoded lengths, required names,
types and object sizes, including duplicates. The fixed reply interpolates only the validated
ID. Close silently on invalid input, unsupported calls, batches, notifications or failed
checks. There is no wire diagnostic or retry. Client closure follows receipt. Extra frames
are never dispatched. Reusable sessions remain future work.

For one-shot calls, one absolute budget of at most five seconds covers accept, request, response and waiting
for client closure. Waits sample cancellation within 20 ms absent scheduling delays.
Use nonblocking socket I/O or overlapped pipe I/O. Cancel pending Windows operations and
drain completion before freeing buffers. OS calls, cancellation drainage and trusted
callbacks have no hard real-time bound. A timeout cannot retract bytes already sent.
See [trust limits](../security/threat-model.md#isolated-ipc) and [checks](../evidence/README.md#ipc-checks).

## Experimental listener

M2.2 adds [explicit instance selection](../guides/start.md#experimental-foreground)
to the experimental host. Both platforms use the IPC instance syntax without storage.
Linux builds selecting audit bind the same 32 lowercase hexadecimal ID used for the required
ext4 journal. With persistent audit disabled, both platforms support
`universal daemon run --experimental`. Official startup via `universal daemon run` is refused.
No provider or Runtime method, client
grant, official health signal or readiness assertion crosses this channel.

After Runtime startup and required journal recording, the driver runs
`serve_until_stopped` on a dedicated thread. It holds one socket or pipe across clients.
The listening diagnostic follows native endpoint creation. Each client invocation calls
`hello` once. The server processes one connection at a time, verifies new peer evidence
and applies the [one-frame contract](#isolated-hello) with a fresh five-second deadline
after accept. The idle listener waits until cancellation. Busy clients may fail or time out.
A rejected, disconnected or timed-out peer loses its connection without affecting the next
one. There is no session reuse or replay.

Native stop cancels pending accept and active I/O. Listener failure wakes the stop receiver
and fails the host. The driver joins the listener before final Runtime and journal cleanup.
The [audit requirements](../security/audit.md#implementation-boundary) remain in force.
See [scoped checks](../evidence/README.md#daemon-hello-checks).
