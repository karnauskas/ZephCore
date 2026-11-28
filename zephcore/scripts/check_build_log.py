#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Fail on new build warnings in a captured `west build` log.

Kconfig: every "warning: ..." line, except symbols listed in ALLOWED_KCONFIG with
the reason they cannot be fixed in this tree. Compiler: warnings in ZephCore's own
sources (zephcore/, not the vendored zephcore/lib/). Zephyr, modules and the
bootloader are not ZephCore's to fix and are ignored.

usage: check_build_log.py <log> [<log> ...]
"""
import re
import sys

# Injected by sysbuild into an application image chained with MCUboot that has
# no image manager (zephyr/share/sysbuild); not assigned by any ZephCore fragment.
ALLOWED_KCONFIG = {"MCUBOOT_UPDATE_FOOTER_SIZE"}

KCONFIG = re.compile(r"^warning: (?:The choice symbol |Deprecated symbol )?([A-Z0-9_]+)")
DIAGNOSTIC = re.compile(r"^(\S+?):(\d+):(?:\d+:)? (warning|error|note): (.*)$")
CONTEXT = re.compile(r"^(?:In file included from|\s+from) |: In (?:member )?function|: In instantiation|: At global scope")
OWN = re.compile(r"/zephcore/(?!lib/)")


def own(path):
    # ZephCore sources, not vendored code or the build tree's generated files.
    return bool(OWN.search(path)) and "/build" not in path


def problems(lines):
    seen = set()
    context = []  # lines naming where the next diagnostic comes from
    pending = None  # (text, owned) of the warning whose notes are being read

    def flush():
        if pending and pending[1] and ("compiler", pending[0]) not in seen:
            seen.add(("compiler", pending[0]))
            return [("compiler", pending[0])]
        return []

    for line in lines:
        line = line.rstrip("\n")
        k = KCONFIG.match(line)
        if k:
            if k.group(1) not in ALLOWED_KCONFIG and ("kconfig", k.group(1)) not in seen:
                seen.add(("kconfig", k.group(1)))
                yield ("kconfig", k.group(1))
            continue
        d = DIAGNOSTIC.match(line)
        if d and d.group(3) == "note" and pending:
            if own(d.group(1)):
                pending = (pending[0], True)
            continue
        if d and d.group(3) == "warning":
            yield from flush()
            owned = own(d.group(1)) or any(own(c) for c in context)
            pending = (f"{d.group(1)}:{d.group(2)}: {d.group(4)[:160]}", owned)
            context = []
            continue
        if CONTEXT.search(line):
            if pending:
                yield from flush()
                pending = None
            context.append(line)
        elif not line.startswith(" ") and "|" not in line[:8]:
            yield from flush()
            pending = None
            context = []
    yield from flush()


def main(paths):
    found = []
    for path in paths:
        with open(path, errors="replace") as f:
            found += [(path, kind, what) for kind, what in problems(f)]
    for path, kind, what in found:
        print(f"{path}: {kind} warning: {what}")
    if found:
        print(f"{len(found)} build warning(s); fix them or justify an allowlist entry.")
        return 1
    return 0


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
