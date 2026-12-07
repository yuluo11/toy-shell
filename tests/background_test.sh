#!/bin/sh

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
ROOT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd) || exit 1
TOYSH=$ROOT_DIR/build/toysh

if [ ! -x "$TOYSH" ]; then
    printf '%s\n' 'build/toysh not found; run cmake -S . -B build && cmake --build build first.' >&2
    exit 1
fi

if command -v python3 >/dev/null 2>&1; then
    python3 - "$TOYSH" "$ROOT_DIR" <<'PY'
import ctypes
import os
import platform
import select
import struct
import subprocess
import sys
import time

toysh = sys.argv[1]
root_dir = sys.argv[2]


def list_children(parent_pid):
    if platform.system() != "Darwin":
        raise RuntimeError("libproc child inspection is only implemented on macOS")

    libproc = ctypes.CDLL("/usr/lib/libproc.dylib")
    libproc.proc_listpids.argtypes = [
        ctypes.c_uint32,
        ctypes.c_uint32,
        ctypes.c_void_p,
        ctypes.c_int,
    ]
    libproc.proc_listpids.restype = ctypes.c_int
    libproc.proc_pidinfo.argtypes = [
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_uint64,
        ctypes.c_void_p,
        ctypes.c_int,
    ]
    libproc.proc_pidinfo.restype = ctypes.c_int

    buffer = (ctypes.c_uint32 * 4096)()
    byte_count = libproc.proc_listpids(1, 0, buffer, ctypes.sizeof(buffer))
    if byte_count < 0:
        raise OSError("proc_listpids failed")

    children = []
    for pid in buffer[: byte_count // ctypes.sizeof(ctypes.c_uint32)]:
        if pid == 0:
            continue
        info = ctypes.create_string_buffer(512)
        info_size = libproc.proc_pidinfo(int(pid), 3, 0, info, len(info))
        if info_size >= 20:
            ppid = struct.unpack_from("=I", info.raw, 16)[0]
            if ppid == parent_pid:
                children.append(int(pid))
    return children


def read_until(proc, needle, timeout):
    fd = proc.stdout.fileno()
    data = b""
    deadline = time.monotonic() + timeout
    while needle not in data:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError("timed out waiting for shell output")
        ready, _, _ = select.select([fd], [], [], remaining)
        if not ready:
            raise TimeoutError("timed out waiting for shell output")
        chunk = os.read(fd, 4096)
        if not chunk:
            break
        data += chunk
    return data


proc = None
try:
    proc = subprocess.Popen(
        [toysh],
        cwd=root_dir,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )

    start = time.monotonic()
    proc.stdin.write(b"sleep 1 &\n")
    proc.stdin.flush()
    proc.stdin.write(b"echo alive\n")
    proc.stdin.flush()
    output = read_until(proc, b"alive", 3.0)
    elapsed = time.monotonic() - start
    if elapsed >= 0.9:
        raise RuntimeError(f"echo alive took {elapsed:.3f}s")
    print(f"PASS: background shell remains usable ({elapsed:.3f}s)")

    children_before = []
    deadline = time.monotonic() + 0.5
    while not children_before and time.monotonic() < deadline:
        children_before = list_children(proc.pid)
        if not children_before:
            time.sleep(0.05)
    if not children_before:
        raise RuntimeError("libproc found no background child")

    time.sleep(1.3)
    children_after = list_children(proc.pid)
    if children_after:
        raise RuntimeError(f"toysh still has child processes: {children_after}")
    print("PASS: background child was reaped with libproc")

    proc.stdin.write(b"exit\n")
    proc.stdin.flush()
    proc.stdin.close()
    return_code = proc.wait(timeout=5)
    proc.stdout.read()
    proc.stderr.read()
    if return_code != 0:
        raise RuntimeError(f"toysh returned {return_code}")
except Exception as exc:
    print(f"FAIL: background test: {exc}")
    if proc is not None and proc.poll() is None:
        proc.kill()
        proc.wait()
    sys.exit(1)
PY
    exit $?
fi

printf '%s\n' 'SKIP: python3 is unavailable; libproc background-child check skipped.'
output=$(printf 'sleep 1 &\necho alive\nexit\n' | "$TOYSH" 2>&1)
status=$?
if [ "$status" -eq 0 ] && printf '%s\n' "$output" | grep -Fq 'alive'; then
    printf '%s\n' 'PASS: background shell remains usable (python3 timing unavailable)'
    exit 0
fi

printf '%s\n' 'FAIL: background shell did not produce echo alive.'
exit 1
