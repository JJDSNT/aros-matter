#!/usr/bin/env python3
"""Verify that the selected GCC runtime archives work with an AROS hosted SDK."""
import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cxx", type=Path, help="Explicit x86_64-aros-g++ executable")
    parser.add_argument("guest", type=Path, help="Writable hosted guest containing Developer")
    parser.add_argument("work", type=Path, help="Output directory for probes and evidence")
    args = parser.parse_args()
    cxx = args.cxx.absolute()
    guest = args.guest.resolve(strict=True)
    sdk = (guest / "Developer").resolve(strict=True)
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    root = Path(__file__).resolve().parent
    manifest = work / "qualified-pair.json"
    manifest.unlink(missing_ok=True)

    def driver(option):
        return subprocess.check_output([cxx, f"--sysroot={sdk}", option], text=True).strip()

    if driver("-dumpmachine") != "x86_64-aros":
        raise ValueError("This check requires the x86_64-aros GCC toolchain")
    files = {
        "compiler": cxx,
        "libgcc": Path(driver("-print-file-name=libgcc.a")),
        "libstdc++": Path(driver("-print-file-name=libstdc++.a")),
        "libpthread": sdk / "lib/libpthread.a",
        "pthread.h": sdk / "include/pthread.h",
        "spinlock_s.h": sdk / "include/aros/types/spinlock_s.h",
        "bootstrap": guest / "boot/linux/AROSBootstrap",
    }
    fingerprints = {}
    for label, path in files.items():
        with path.open("rb") as src:
            fingerprints[label] = {
                "path": str(path.resolve()),
                "sha256": hashlib.file_digest(src, "sha256").hexdigest(),
            }

    probes = (
        ("condition", "constructor", r"^constructor bounds passed$"),
        ("condition", "threads", r"^destruction passed$"),
        ("unwind-chain", "", r"^cross-function unwind, rethrow and RAII passed$"),
    )
    for name in ("condition", "unwind-chain"):
        subprocess.run([cxx, f"--sysroot={sdk}", "-O2", "-std=gnu++17", "-Wall",
                        "-Wextra", "-Werror", "-Wa,-mrelax-relocations=no",
                        root / f"{name}.cpp", "-lpthread", "-o", work / name], check=True)
    for name, mode, marker in probes:
        tag = mode or name
        command = [sys.executable, root / "boot.py", guest, work / name, work / f"{tag}.boot.log"]
        if mode:
            command.append(mode)
        result = subprocess.run(command, capture_output=True, text=True)
        (work / f"{tag}.txt").write_text(result.stdout + result.stderr)
        print(result.stdout, end="", flush=True)
        if result.returncode or not re.search(marker, result.stdout, re.MULTILINE):
            raise ValueError(f"Pair failed the {tag} control. Logs are in {work}.")
    manifest.write_text(json.dumps(fingerprints, indent=2) + "\n")
    print(f"Qualified pair recorded in {manifest}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
