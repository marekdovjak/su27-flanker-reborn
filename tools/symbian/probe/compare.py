#!/usr/bin/env python3
"""Compares the M0 probe's reports from the phones with the PC's reference, line by line.

    python tools/symbian/probe/compare.py build/probe/host/msvc-x64.txt build/probe/phone/*/reborn-probe-*.txt

Each report is a list of "name=value" lines. The names fall into groups: what must match the reference for a faithful
simulation (integers, floating-point bits of +-*/ and sqrt, statics, packed records, C++20), the C library's
functions (sin, cos, atan2, exp, pow, fmod: the core will use its own), what differs by design (the compiler, the
pointer size, long double, the sign of plain char: the core uses int8_t / uint8_t), the faulting divisions (their
behaviour is the finding) and the timer (phone only).
Prints a table per group; exits 1 when a value that must match differs or is missing.
"""

import sys
from pathlib import Path

LIBRARY = {"float.sin", "float.cos", "float.atan2", "float.exp", "float.pow", "float.fmod"}
BY_DESIGN = {"probe.tag", "compiler", "char_is_signed", "compiler.msc_full_ver", "cplusplus", "probe.c_library", "sizeof.pointer",
             "sizeof.long_double", "probe.report_overflowed", "probe.end"}
GROUPS = [
    ("must match", lambda name: group_of(name) == "must match"),
    ("C library (the core will use its own)", lambda name: group_of(name) == "library"),
    ("faulting divisions", lambda name: group_of(name) == "fault"),
    ("timer (phone only)", lambda name: group_of(name) == "timer"),
    ("different by design", lambda name: group_of(name) == "design"),
]


def group_of(name):
    if name in LIBRARY:
        return "library"
    if name in BY_DESIGN:
        return "design"
    if name.startswith("fault."):
        return "fault"
    if name.startswith("timer."):
        return "timer"
    return "must match"


def read_report(path):
    values = {}
    for line in Path(path).read_text(encoding="latin-1").splitlines():
        if "=" in line:
            name, value = line.split("=", 1)
            values[name] = value
    return values


def label_of(path):
    path = Path(path)
    return f"{path.parent.name}/{path.stem.replace('reborn-probe-', '')}" if path.parent.name else path.stem


def main(arguments):
    if len(arguments) < 2:
        print(__doc__)
        return 2

    reference = read_report(arguments[0])
    reports = [(label_of(path), read_report(path)) for path in arguments[1:]]

    # A report that did not run to its end, or ran out of room, proves nothing: refuse it before any comparison.
    complete = True
    for label, values in [("reference", reference)] + reports:
        if values.get("probe.end") != "ok" or values.get("probe.report_overflowed") != "no":
            print(f"{label}: incomplete report (probe.end={values.get('probe.end')}, "
                  f"probe.report_overflowed={values.get('probe.report_overflowed')})")
            complete = False
    if not complete:
        return 1
    names = list(reference)
    for _, values in reports:
        names += [name for name in values if name not in names]

    failed = False
    for title, wanted in GROUPS:
        rows = []
        for name in names:
            if not wanted(name):
                continue
            expected = reference.get(name, "-")
            cells = []
            row_differs = False
            for _, values in reports:
                value = values.get(name)
                if value is None:
                    cells.append("MISSING")
                    row_differs = True
                elif value == expected:
                    cells.append("=")
                else:
                    cells.append(value)
                    row_differs = True
            if title != "must match" or row_differs:
                rows.append((name, expected, cells))
            if title == "must match" and row_differs:
                failed = True

        print(f"\n## {title}\n")
        if not rows:
            print("all equal to the reference\n")
            continue
        print("| name | reference | " + " | ".join(label for label, _ in reports) + " |")
        print("|---|---|" + "---|" * len(reports))
        for name, expected, cells in rows:
            print(f"| {name} | {expected} | " + " | ".join(cells) + " |")

    print("\nresult:", "DIFFERENCES in values that must match" if failed else "every value that must match matches")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
