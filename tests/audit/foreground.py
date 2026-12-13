"""Exercise an eligible experimental Linux host on private local ext4."""
import json
import os
from pathlib import Path
import select
import signal
import subprocess
import sys
import tempfile
import time

exe = Path(sys.argv[1]).resolve()
measure = "--measure" in sys.argv
base = [str(exe), "daemon", "run"]
if not __debug__:
    raise RuntimeError("Run with Python assertions enabled")
assert subprocess.run(base, timeout=5).returncode == 1
with tempfile.TemporaryDirectory(dir=".") as root:
    fd = os.open(root, os.O_DIRECTORY)
    args = [*base, "--experimental", str(fd), "a" * 32]
    os.chmod(root, 0o755)
    assert subprocess.run(args, pass_fds=(fd,), timeout=5).returncode == 1
    os.chmod(root, 0o700)
    for event in (signal.SIGINT, signal.SIGTERM):
        start = time.monotonic()
        with subprocess.Popen(args, pass_fds=(fd,), stderr=subprocess.PIPE) as child:
            try:
                assert select.select([child.stderr], [], [], 10)[0], "startup timeout"
                line = child.stderr.readline()
                elapsed = time.monotonic() - start
                assert b"Experimental foreground running" in line, line
                assert subprocess.run(args, pass_fds=(fd,), timeout=5).returncode == 1
                if measure:
                    proc = Path(f"/proc/{child.pid}")
                    def ticks():
                        return sum(map(int, (proc / "stat").read_text().split()[13:15]))
                    before = ticks()
                    time.sleep(3)
                    print(event, elapsed, ticks() - before, os.sysconf("SC_CLK_TCK"),
                          (proc / "statm").read_text().split()[1], os.sysconf("SC_PAGE_SIZE"),
                          exe.stat().st_size)
                child.send_signal(event)
                assert child.wait(timeout=8) == 0
            finally:
                if child.poll() is None:
                    child.kill()
    os.close(fd)
    records = [json.loads(line) for path in Path(root).iterdir()
               for line in path.read_text().splitlines()]
    assert [r["kind"] for r in records] == [
        "policy.loaded", "runtime.started", "runtime.stopped"
    ] * 2
    assert records[0]["run"] != records[3]["run"]
    assert all(records[i]["payload"]["state"] == "stopped" for i in (2, 5))
