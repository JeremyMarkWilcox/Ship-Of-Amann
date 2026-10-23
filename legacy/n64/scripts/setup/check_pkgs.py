#!/usr/bin/env python3
# check_pkgs.py <requirements.txt>: are the pinned Python packages installed in this interpreter's environment?
# Missing packages fail (exit 1). A different version of splat64, spimdisasm or rabbitizer is a warning: the
# build may still work, but splat's asm and the function list can come out differently from the ones the
# project was matched with.
import importlib.metadata as md, re, sys

want = {}
for line in open(sys.argv[1], encoding="utf-8"):
    m = re.match(r"\s*([A-Za-z0-9_.-]+)\s*==\s*(\S+)", line)
    if m:
        want[m.group(1)] = m.group(2)
missing, differ = [], []
for name, ver in want.items():
    try:
        have = md.version(name)
    except md.PackageNotFoundError:
        missing.append(name); continue
    if have != ver:
        differ.append(f"{name} {have} (pinned {ver})")
if missing:
    print("   missing Python packages:", ", ".join(missing))
    sys.exit(1)
for d in differ:
    print("   WARNING: version differs:", d)
print("   ok:", ", ".join(f"{n} {want[n]}" for n in ("splat64", "spimdisasm", "rabbitizer") if n in want))
