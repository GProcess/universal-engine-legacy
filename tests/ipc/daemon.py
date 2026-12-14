"""Run the experimental foreground host and real CLI in separate processes."""
import ctypes
import json
import os
from pathlib import Path
import secrets
import signal
import socket
import subprocess
import sys
import tempfile

exe = Path(sys.argv[1]).resolve()
windows = os.name == "nt"
audited = not windows and "--audit" in sys.argv
instance = secrets.token_hex(16)
client = [exe, "client", "hello"]
daemon = [exe, "daemon", "run"]
if not __debug__:
    raise RuntimeError("Enable Python assertions")


def call(args, code):
    result = subprocess.run(args, capture_output=True, timeout=7)
    assert result.returncode == code, result
    assert result.stdout.splitlines() == ([b"1"] if code == 0 else []), result
    if code == 0:
        assert not result.stderr, result


def peer():
    if windows:
        import csv
        user = subprocess.check_output(["whoami", "/user", "/fo", "csv", "/nh"], text=True)
        sid = next(csv.reader(user.splitlines()))[1]
        return open(rf"\\.\pipe\ue-{sid}-{instance}", "r+b", buffering=0)
    with socket.socket(socket.AF_UNIX) as channel:
        channel.settimeout(4)
        channel.connect(f"/tmp/ue-{os.getuid()}-{instance}/ipc")
        return channel.makefile("rwb", buffering=0)


elevated = windows and ctypes.windll.shell32.IsUserAnAdmin()
if windows and not elevated and "isolated" not in sys.argv:
    # Contain the console event in a private console shared only with this test's children.
    startup = subprocess.STARTUPINFO()
    startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    sys.exit(subprocess.call([sys.executable, "-B", __file__, *sys.argv[1:], "isolated"],
                             creationflags=subprocess.CREATE_NEW_CONSOLE,
                             startupinfo=startup, timeout=35,
                             stdout=sys.stdout, stderr=sys.stderr))

call(daemon, 1)
if "--plain" in sys.argv:
    args = [*daemon, "--experimental"]
    call([*args, "3", instance], 1)
    if elevated or (not windows and os.getuid() == 0):
        call(args, 1)
    else:
        if windows:
            signal.signal(signal.SIGINT, signal.SIG_IGN)
        with subprocess.Popen(args, stderr=subprocess.PIPE) as host:
            try:
                assert b"Experimental foreground running. Durable audit unavailable." in host.stderr.readline()
                if windows:
                    assert ctypes.windll.kernel32.GenerateConsoleCtrlEvent(0, 0)
                else:
                    host.send_signal(signal.SIGINT)
                assert host.wait(timeout=5) == 0, host.stderr.read()
                assert b"Experimental foreground stopped" in host.stderr.read()
            finally:
                if host.poll() is None:
                    host.kill()
    sys.exit(0)

if audited:
    call([*daemon, "--experimental"], 1)
call(client, 2)
call([*client, "--instance", "../bad"], 1)
hello = [*client, "--instance", instance]
call(hello, 1)
if windows:
    if elevated:
        call([*daemon, "--experimental", "--instance", instance], 1)
        print("Elevated foreground refused")
        sys.exit(0)
    signal.signal(signal.SIGINT, signal.SIG_IGN)

with tempfile.TemporaryDirectory(dir=".") as root:
    args = [*daemon, "--experimental"]
    options = {}
    if audited:
        fd = os.open(root, os.O_DIRECTORY)
        args.append(str(fd))
        options["pass_fds"] = (fd,)
    args.extend(["--instance", instance])
    for stalled in (False, True):
        with subprocess.Popen(args, stderr=subprocess.PIPE, **options) as host:
            pending = None
            try:
                line = host.stderr.readline()
                assert b"Experimental foreground running" in line, line
                assert (b"Durable audit unavailable" if not audited else b"ext4 audit active") in line
                assert host.stderr.readline().strip() == b"Experimental hello listening."
                call([*client, "--instance", secrets.token_hex(16)], 1)
                if not audited:
                    call(args, 1)
                else:
                    with tempfile.TemporaryDirectory(dir=".") as other:
                        other_fd = os.open(other, os.O_DIRECTORY)
                        try:
                            duplicate = [*daemon, "--experimental", str(other_fd),
                                         "--instance", instance]
                            result = subprocess.run(duplicate, pass_fds=(other_fd,),
                                                    capture_output=True, timeout=7)
                            assert result.returncode == 1
                            assert b"listener failed" in result.stderr
                        finally:
                            os.close(other_fd)
                for _ in range(3):
                    call(hello, 0)
                with peer() as channel:
                    body = b'{"jsonrpc":"2.0","id":"1","method":"engine.stop","params":{}}'
                    channel.write(len(body).to_bytes(4, "big") + body)
                    if windows:
                        import msvcrt
                        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
                        handle = ctypes.c_void_p(msvcrt.get_osfhandle(channel.fileno()))
                        count = ctypes.c_ulong()
                        assert not kernel.ReadFile(handle, ctypes.create_string_buffer(1), 1,
                                                   ctypes.byref(count), None)
                        # Broken pipe or disconnected instance, with no reply bytes.
                        assert ctypes.get_last_error() in (109, 233) and count.value == 0
                    else:
                        assert channel.read(1) == b""
                call(hello, 0)
                if stalled:
                    pending = peer()
                    pending.write(b"\0")
                if windows:
                    assert ctypes.windll.kernel32.GenerateConsoleCtrlEvent(0, 0)
                else:
                    host.send_signal(signal.SIGTERM)
                assert host.wait(timeout=4) == 0, host.stderr.read()
                assert b"Experimental foreground stopped" in host.stderr.read()
            finally:
                if pending:
                    pending.close()
                if host.poll() is None:
                    host.kill()
        call(hello, 1)
    if audited:
        os.close(fd)
        records = [json.loads(line) for path in Path(root).iterdir()
                   for line in path.read_text().splitlines()]
        assert [r["kind"] for r in records] == [
            "policy.loaded", "runtime.started", "runtime.stopped"
        ] * 2
print("Sequential CLI hello, refusal, cancellation and restart passed")
