#!/usr/bin/env python3
"""Replay Cache@2 source fingerprints for the positive globs in the AROS key."""
import argparse
import base64
import fnmatch
import hashlib
import subprocess

import yaml


def cache_key(text):
    def visit(node):
        if isinstance(node, dict):
            if node.get("task") == "Cache@2":
                key = node["inputs"]["key"]
                if key.startswith("aros-toolchain |"):
                    yield key
            for value in node.values():
                yield from visit(value)
        elif isinstance(node, list):
            for value in node:
                yield from visit(value)
    key, = visit(yaml.safe_load(text))
    return [segment.strip() for segment in key.split("|")]


def matched_paths(segment, files):
    rules = segment.split(",")
    return sorted(path for path in files
                  if any(fnmatch.fnmatchcase(path, rule) for rule in rules))


def fingerprint(segments, snapshots, edit=None):
    resolved = []
    for segment in segments:
        if segment.startswith('"') or "/" not in segment:
            resolved.append(segment)
            continue
        paths = matched_paths(segment, snapshots)
        assert paths, segment
        block = bytearray()
        for path in paths:
            digest, length = snapshots[path]
            if edit and path == edit[0]:
                digest, length = edit[1:]
            block.extend(f"\nSHA256({path})=[{length}]{digest}".encode())
        resolved.append(base64.b64encode(hashlib.sha256(block).digest()).decode())
    return tuple(resolved)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo")
    parser.add_argument("base")
    parser.add_argument("change")
    args = parser.parse_args()
    command = ["git", "-C", args.repo]
    pipeline = "scripts/azure/azure-pipelines.yml"
    old, new = (cache_key(subprocess.check_output(command + ["show", f"{ref}:{pipeline}"]))
                for ref in (args.base, args.change))
    assert new[:-1] == old
    tree = subprocess.check_output(
        command + ["ls-tree", "-rz", "--full-tree", args.base]
    ).split(b"\0")
    files = {}
    for entry in filter(None, tree):
        meta, path = entry.decode().split("\t", 1)
        _, kind, oid = meta.split()
        if kind == "blob":
            files[path] = oid
    cases = {
        "compiler/include/aros/types/spinlock_s.h": (False, True),
        "compiler/include/exec/semaphores.h": (False, True),
        "compiler/pthread/pthread.h": (False, True),
        "arch/x86_64-all/include/aros/cpu.h": (False, True),
        "config/config.h.in": (False, True),
        "configure.in": (False, True),
        "tools/crosstools/gnu/gcc-10.5.0-aros.diff": (True, True),
        "tools/collect-aros/collect-aros.c": (True, True),
        "README.md": (False, False),
    }
    for path in cases:
        assert path in files, path
    inputs = set(cases)
    for segment in new:
        if "/" in segment and not segment.startswith('"'):
            inputs.update(matched_paths(segment, files))
    snapshots = {}
    mutations = {}
    with subprocess.Popen(command + ["cat-file", "--batch"],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        for path in sorted(inputs):
            proc.stdin.write(files[path].encode() + b"\n")
            proc.stdin.flush()
            oid, kind, size = proc.stdout.readline().split()
            assert oid.decode() == files[path] and kind == b"blob"
            data = proc.stdout.read(int(size))
            assert proc.stdout.read(1) == b"\n"
            snapshots[path] = hashlib.sha256(data).hexdigest(), len(data)
            if path in cases:
                changed = data + b"\n/* cache key test content mutation */\n"
                mutations[path] = path, hashlib.sha256(changed).hexdigest(), len(changed)
        proc.stdin.close()
        assert proc.wait() == 0
    anchor = fingerprint(old, snapshots), fingerprint(new, snapshots)
    print(f"Base: {args.base}\nCandidate: {args.change}")
    print(f"New SDK segment: {len(matched_paths(new[-1], snapshots))} tracked files")
    for path, expected in cases.items():
        result = tuple(fingerprint(segments, snapshots, mutations[path]) != baseline
                       for segments, baseline in zip((old, new), anchor))
        assert result == expected, (path, result, expected)
        print(f"{path}: old={result[0]} new={result[1]}")
    print("PASS: old/new fingerprint mutation matrix")


if __name__ == "__main__":
    main()
