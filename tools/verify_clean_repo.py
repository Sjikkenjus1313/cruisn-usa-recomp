#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify that the source tree contains no ROM images, generated game C units, saves, or binaries."""
from pathlib import Path as P
import sys

ROOT = P(__file__).resolve().parent.parent
FORBIDDEN_EXTS = {".z64", ".n64", ".v64", ".rom", ".exe", ".dll", ".o", ".obj", ".so", ".a", ".eep", ".mpk", ".sav"}
FORBIDDEN_DIRS = {"recomp_out", "stage99v", ".stage99z6"}
SKIP_DIRS = {"build", ".git", "__pycache__", "N64Recomp"}


def main() -> int:
    violations = []
    file_count = 0
    for p in sorted(ROOT.rglob("*")):
        rel = p.relative_to(ROOT)
        if any(part in SKIP_DIRS for part in rel.parts):
            continue
        if p.is_dir():
            if p.name in FORBIDDEN_DIRS:
                violations.append(f"forbidden dir: {rel}")
            continue
        file_count += 1
        if p.suffix.lower() in FORBIDDEN_EXTS:
            violations.append(f"forbidden ext ({p.suffix}): {rel}")
        if p.name.startswith(("funcs_", "cleancard", "cleansound", "cleaneep", "missing_stubs")) and p.suffix == ".c":
            violations.append(f"generated game C unit: {rel}")
        if p.name in {"lookup.cpp", "funcs.h", "bindings49.h", "audio_layout52.h", "synth_layout52.h", "stage99z6a1_leaves.hpp"}:
            violations.append(f"generated ROM header/source: {rel}")
    if violations:
        print("CLEAN REPO AUDIT FAILED:")
        for v in violations:
            print("  -", v)
        return 1
    print(f"CLEAN REPO AUDIT PASS: {file_count} tracked source/tool/notice files, 0 forbidden items")
    return 0


if __name__ == "__main__":
    sys.exit(main())
