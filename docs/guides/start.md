# Build and run 0.0.1

Start from a trusted source checkout in a writable directory. Use an ordinary user account.
You need CMake 3.25+, Ninja, C++23 with `std::expected`, standard threading and platform
development headers. No package restore, Python, network, editor or elevated shell is required
for the default build. Tests execute repository code. Native tests read local system information,
including hostname. Use OFF if those reads are inappropriate.

- **Windows x64** · Open a developer PowerShell with the x64 MSVC environment and Windows
  SDK configured. Check `Get-Command cl,cmake,ninja` and `$env:VSCMD_ARG_TGT_ARCH`.
- **Linux x64** · Use a shell with GCC, matching libstdc++ and development tools.
  Check `g++ --version`, `cmake --version`, `ninja --version` and `uname -m`.
  Use a Linux-native source and build directory in WSL. Use `export CXX=g++`
  before first configure if multiple compilers are installed.

## Run the presets

From the repository root use a separate build directory per compiler and configuration.
The commands below explicitly set the default native mode because CMake caches it.

```sh
cmake --preset debug -DUNIVERSAL_SYSTEM_NATIVE=AUTO
cmake --build --preset debug
ctest --preset debug --output-on-failure
cmake --preset release -DUNIVERSAL_SYSTEM_NATIVE=AUTO
cmake --build --preset release
ctest --preset release --output-on-failure
```

With Security enabled by default, expect 29 passes on eligible x64 targets, plus
`foreground_plain` when Python is available. The local CLI test performs a real read.
AUTO checks the compiler target and pointer width. Unsupported systems or architectures
omit the native library and host tests. The CLI test checks exit 1 instead. ON requires Windows or Linux x64 and fails configure
otherwise. The check excludes ARM64EC. Other spellings fail. See
[selection logic](../../CMakeLists.txt) and [validation scope](../architecture/platforms.md).
Omission alone establishes no other platform support.

For the portable subset use this separate Debug build. Expect 25 passes, no native library,
no native stub and no native registration. Runtime and controlled registry examples still work.

```sh
cmake --preset debug -B build/doc001-off -DUNIVERSAL_SYSTEM_NATIVE=OFF
cmake --build build/doc001-off
ctest --test-dir build/doc001-off --output-on-failure
```

## Try the CLI

In PowerShell run the following. Inspect `$LASTEXITCODE` immediately after a command.

```powershell
.\build\debug\universal.exe --help
.\build\debug\universal.exe --version
.\build\debug\universal.exe local system info
.\build\debug\universal.exe --invalid
```

In a Linux shell use the commands below. Inspect `$?` immediately after a command.

```sh
./build/debug/universal --help
./build/debug/universal --version
./build/debug/universal local system info
./build/debug/universal --invalid
```

Help and no arguments print usage. Version prints `Universal Engine 0.0.1`. Both exit 0.

`universal local system info` samples the [five sections](../architecture/system-provider.md#operations-and-fields)
once in sequence with your current permissions. Run it only where you can disclose the hostname.
It uses no daemon, network, elevation or background service. Virtualized results can reflect the
guest. Memory is in bytes with the platform availability method. Uptime includes suspend.
Text outside printable ASCII and backslashes appear as `\xHH` per UTF-8 byte.

| Exit | Meaning |
| --- | --- |
| 0 | `Status: complete`. Optional fields can say `not reported`, including the Windows version, CPU model on either platform and sometimes physical cores. |
| 1 | Operation failed. Check stderr. An omitted native component reports `unsupported`. Help and version still work. |
| 2 | Invalid arguments print `Invalid arguments. Use --help.` on stderr. |
| 3 | `Status: partial`. Keep successful sections. A failed section says `unavailable`. |

See [tested configurations](../evidence/README.md#m0-local-checks).

Continue with a [trusted host](host.md) or [troubleshoot and clean up](troubleshooting.md).
See [verification](../evidence/local.md) for exercised toolchains.

## Experimental foreground

Use an ordinary account on [eligible x64 hosts](../architecture/platforms.md#experimental-process-profiles).
With Security and the native System Provider enabled, the default build needs no storage,
IPC or package restore. Run `./build/debug/universal daemon run --experimental` on Linux or
`.\build\debug\universal.exe daemon run --experimental` on Windows. Expect a running
diagnostic and `Durable audit unavailable.` on stderr. Stop with Ctrl+C and expect exit 0.
Neither official operation nor protected client effects are available.

For hello, check the [native IPC prerequisites](../architecture/ipc.md#isolated-hello)
and set VCPKG_ROOT. In Bash on Linux run

```sh
cmake --preset release -B build/foreground -DUNIVERSAL_AUDIT=OFF -DUNIVERSAL_IPC=ON -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build/foreground --target universal
instance=demo
./build/foreground/universal daemon run --experimental --instance "$instance"
```

In an x64 MSVC developer PowerShell on Windows run

```powershell
cmake --preset release -B build/foreground -DUNIVERSAL_AUDIT=OFF -DUNIVERSAL_IPC=ON "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build/foreground --target universal
.\build\foreground\universal.exe daemon run --experimental --instance demo
```

Wait for `Experimental hello listening.` before connecting. Omit `--instance ID` to skip
listening. Windows durable storage remains unavailable even with the audit library enabled.

### Optional Linux journal

For the [storage experiment](../security/audit.md#implementation-boundary), use a fresh
`build/foreground` directory and set `-DUNIVERSAL_AUDIT=ON`
in the Linux configure command above. This build requires a trusted descriptor and stable
ID on every run. Create a dedicated private directory on local ext4 and generate the ID
once. Save the printed value separately for restart.

```sh
mkdir -m 700 "$HOME/ue-audit"
instance=$(tr -d '-' </proc/sys/kernel/random/uuid)
printf '%s\n' "$instance"
./build/foreground/universal daemon run --experimental 3 --instance "$instance" 3<"$HOME/ue-audit"
```

Expect `Local ext4 audit active.` on successful startup. For foreground only remove the
`--instance` flag while retaining the ID. Keep unrelated files out of the directory.
Preserve failed or incomplete journals for trusted review. Never retry without required storage.

### Check the local protocol

In a second terminal under the same ordinary account, use the same build and instance.
On Linux set `instance` to `demo` or the printed journal ID.

```sh
./build/foreground/universal client hello --instance "$instance"
```

On Windows use the selected name (1–32 lowercase ASCII letters or digits).

```powershell
.\build\foreground\universal.exe client hello --instance demo
```

Expect only `1` on stdout and exit 0. Repeat after each call returns. Each invocation opens
a fresh connection. This checks compatibility only. There is no discovery, automatic retry,
official readiness or control command. Missing selection exits 2. Invalid or unavailable
instances, unsupported builds and verification failures exit 1. Check both profiles and the
[endpoint rules](../architecture/ipc.md#experimental-listener). A second listener on the same
instance must fail. Run `ctest --test-dir build/foreground -R "^ipc_daemon$" --no-tests=error`
on an eligible host for the [end-to-end check](../evidence/README.md#daemon-hello-checks).

Use Ctrl+C to stop, Ctrl+Break on Windows or SIGTERM on Linux. Expect a stopped message and
exit 0 after cleanup. Forced termination can leave incomplete evidence. Exit 1 indicates refusal
or failure. Check the process profile, build options, directory permissions, writer conflicts
and audit health. Never elevate to retry. Plain `universal daemon run` refuses official operation.
