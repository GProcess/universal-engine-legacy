"""Exercise the actual one-shot server with native and independent wire clients."""
import ctypes
import json
import os
import secrets
import socket
import subprocess
import sys
import time
from contextlib import contextmanager

probe = sys.argv[1]
instance = secrets.token_hex(8)
windows = os.name == "nt"
if windows:
    import csv
    import msvcrt

    user = subprocess.check_output(["whoami", "/user", "/fo", "csv", "/nh"], text=True)
    sid = next(csv.reader(user.splitlines()))[1]
    path = rf"\\.\pipe\ue-{sid}-{instance}"
else:
    path = f"/tmp/ue-{os.getuid()}-{instance}/ipc"


def connect(anonymous=False):
    if windows:
        create = ctypes.WinDLL("kernel32", use_last_error=True).CreateFileW
        create.restype = ctypes.c_void_p
        flags = 0x100000 | (0 if anonymous else 0x10000)
        handle = create(path, 0xC0000000, 0, None, 3, flags, None)
        if handle == ctypes.c_void_p(-1).value:
            raise ctypes.WinError(ctypes.get_last_error())
        fd = msvcrt.open_osfhandle(handle, os.O_RDWR | os.O_BINARY)
        return os.fdopen(fd, "r+b", buffering=0)
    with socket.socket(socket.AF_UNIX) as channel:
        channel.settimeout(4)
        channel.connect(path)
        return channel.makefile("rwb", buffering=0)


@contextmanager
def server(expected=0, mode="serve"):
    with subprocess.Popen([probe, mode, instance], stdout=subprocess.PIPE) as process:
        try:
            assert process.stdout.readline().strip() == b"ready", process.wait()
            yield
            assert process.wait(timeout=6) == expected, (expected, process.returncode)
        finally:
            if process.poll() is None:
                process.kill()
    if not windows:
        assert not os.path.lexists(os.path.dirname(path))


def frame(data):
    return len(data).to_bytes(4, "big") + data


def closed(peer):
    try:
        assert peer.read(1) == b""
    except (BrokenPipeError, ConnectionResetError):
        pass


def read(peer, size):
    data = b""
    while len(data) < size:
        part = peer.read(size - len(data))
        assert part
        data += part
    return data


if len(sys.argv) > 2:
    # Linux peer with no_new_privs, even though its UID matches.
    assert ctypes.CDLL(None).prctl(38, 1, 0, 0, 0) == 0
    path = sys.argv[2]
    with connect() as peer:
        closed(peer)
    sys.exit(0)

assert subprocess.call([probe, "serve", "../bad"]) == 10
if windows and ctypes.windll.shell32.IsUserAnAdmin():
    for role in ("serve", "client"):
        assert subprocess.call([probe, role, instance]) == 11
    print("Elevated Windows host refused. Full exchange requires an ordinary user.")
    sys.exit(0)

# A matching instance name alone cannot establish server trust.
if windows:
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    create_pipe = kernel.CreateNamedPipeW
    create_pipe.restype = ctypes.c_void_p
    # Default security descriptor lacks the required exclusive owner ACL.
    handle = create_pipe(path, 3, 8, 1, 4096, 4096, 0, None)
    assert handle != ctypes.c_void_p(-1).value
    try:
        assert subprocess.call([probe, "client", instance]) in (10, 11)
    finally:
        kernel.CloseHandle(ctypes.c_void_p(handle))
else:
    import tempfile

    with tempfile.TemporaryDirectory() as other:
        os.symlink(other, os.path.dirname(path))
        try:
            assert subprocess.call([probe, "client", instance]) == 11
            assert subprocess.call([probe, "serve", instance]) == 10
            assert os.path.islink(os.path.dirname(path))
        finally:
            os.unlink(os.path.dirname(path))

with server():
    assert subprocess.call([probe, "serve", instance]) == 10
    assert subprocess.check_output([probe, "client", instance]).strip() == b"1"

request = b'{"jsonrpc":"2.0","id":"abc","method":"engine.hello","params":{"version":1}}'
with server(), connect() as peer:
    packet = frame(request.ljust(65536))
    for byte in packet[:12]:
        peer.write(bytes([byte]))
        time.sleep(0.005)
    assert peer.write(packet[12:]) == len(packet) - 12
    size = int.from_bytes(read(peer, 4), "big")
    assert 0 < size < 128
    assert json.loads(read(peer, size)) == {
        "jsonrpc": "2.0", "id": "abc", "result": {"version": 1}
    }

for payload in [
    b"", b"{", b"[]", b"[" + request + b"]", request + b"\0", request + request,
    request.replace(b"abc", b"\xff"), request.replace(b"abc", b"ab\\u0000c"),
    request.replace(b'"id":"abc",', b""),
    request.replace(b'"abc"', b'1'), request.replace(b'2.0', b'1.0'),
    request.replace(b'hello', b'stop'), request.replace(b':1', b':2'),
    request.replace(b':1', b':1.0'), request.replace(b':1', b':1,"version":1'),
    request.replace(b'"id"', b'"id":"abc","\\u0069d"'),
    b"[" * 32000 + b"]" * 32000,
]:
    with server(15), connect() as peer:
        peer.write(frame(payload))
        closed(peer)

with server(15), connect() as peer:
    peer.write((65537).to_bytes(4, "big"))
    closed(peer)
with server(14), connect() as peer:
    peer.write(b"\0")
with server(12, "short"), connect() as peer:
    peer.write(b"\0\0\0\x02{")
    closed(peer)
with server(13, "cancel"):
    pass
with server(11):
    if windows:
        with connect(True) as peer:
            peer.write(frame(request))
            closed(peer)
    else:
        subprocess.run([sys.executable, "-B", __file__, probe, path], check=True)
print("Native hello, bounds, denial, deadline, cancellation and cleanup passed")
