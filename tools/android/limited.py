"""Runs a program of this PC's with a hard limit of time, and while the emulator lives.

    python -I tools/android/limited.py SECONDS [--while PID] PROGRAM [ARGUMENT...]

Everything the program starts belongs to one of Windows' jobs, which ends with this process however it ends (the limit, Ctrl+C, a
kill): no adb, ctest or emulator stays behind. --while: a process of Windows' (the emulator) whose end ends the program
too. The exit code is the program's; 124 after the limit, 125 when that process ended.
"""

import ctypes
import subprocess
import sys
import time
from ctypes import wintypes

KILL_ON_JOB_CLOSE = 0x2000
EXTENDED_LIMITS = 9
SYNCHRONIZE = 0x100000
WAIT_TIMEOUT = 0x102


class Limits(ctypes.Structure):
    """JOBOBJECT_EXTENDED_LIMIT_INFORMATION."""

    _fields_ = [
        ("process_time", ctypes.c_int64),
        ("job_time", ctypes.c_int64),
        ("flags", wintypes.DWORD),
        ("least", ctypes.c_size_t),
        ("most", ctypes.c_size_t),
        ("processes", wintypes.DWORD),
        ("affinity", ctypes.c_size_t),
        ("priority", wintypes.DWORD),
        ("scheduling", wintypes.DWORD),
        ("input_output", ctypes.c_uint64 * 6),
        ("memory", ctypes.c_size_t * 4),
    ]


kernel = ctypes.WinDLL("kernel32", use_last_error=True)
kernel.CreateJobObjectW.restype = wintypes.HANDLE
kernel.CreateJobObjectW.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
kernel.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
kernel.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
kernel.TerminateJobObject.argtypes = [wintypes.HANDLE, wintypes.UINT]
kernel.GetCurrentProcess.restype = wintypes.HANDLE
kernel.OpenProcess.restype = wintypes.HANDLE
kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]


def main() -> int:
    words = sys.argv[1:]
    seconds = int(words.pop(0))
    watched = None
    if words[0] == "--while":
        watched = kernel.OpenProcess(SYNCHRONIZE, False, int(words[1]))
        words = words[2:]
        if not watched:
            print("limited: the emulator does not run", file=sys.stderr)
            return 125

    job = kernel.CreateJobObjectW(None, None)
    limits = Limits(flags=KILL_ON_JOB_CLOSE)
    if (
        not kernel.SetInformationJobObject(job, EXTENDED_LIMITS, ctypes.byref(limits), ctypes.sizeof(limits))
        or not kernel.AssignProcessToJobObject(job, kernel.GetCurrentProcess())
    ):
        print(f"limited: no job (error {ctypes.get_last_error()})", file=sys.stderr)
        return 126

    def end(code: int, why: str) -> None:
        print(f"limited: {why}: {' '.join(words)[:200]}", file=sys.stderr, flush=True)
        kernel.TerminateJobObject(job, code)

    limit = time.monotonic() + seconds
    program = subprocess.Popen(words)
    while True:
        try:
            return program.wait(0.5)
        except subprocess.TimeoutExpired:
            pass
        if watched and kernel.WaitForSingleObject(watched, 0) != WAIT_TIMEOUT:
            end(125, "the emulator ended, stopped")
        if time.monotonic() > limit:
            end(124, f"over {seconds} s, stopped")


if __name__ == "__main__":
    sys.exit(main())
