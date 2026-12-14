# SPDX-License-Identifier: MIT
"""Match common C/C++ line templates against a local SHA-256 inventory."""
import argparse
import hashlib
import re
from pathlib import Path


def candidates():
    names = ("i j k n x y z a b c p q r s t u v w id idx count calls hits "
             "last first next prev pos offset size start end value result "
             "ret flags addr data ptr status done enabled initialized printed "
             "once warned frame counter limit total index len mask state "
             "debug trace verbose log valid ok found active ready set").split()
    for name in names:
        for fmt in ("(void){};", "(void) {};", "return {};", "{}++;",
                    "++{};", "{}--;", "--{};", "if (!{}) return;",
                    "if ({}) {{", "if (!{}) {{", "free({});"):
            yield fmt.format(name)
        for val in ("0", "1", "-1", "0u", "0U", "false", "true", "NULL", "nullptr"):
            yield f"{name} = {val};"
        for typ in ("int", "unsigned", "unsigned int", "unsigned long",
                    "long", "long long", "unsigned long long", "bool",
                    "size_t", "float", "double", "uint8_t", "uint16_t",
                    "uint32_t", "uint64_t", "int32_t", "int64_t"):
            for prefix in ("", "static ", "static volatile ", "volatile "):
                decl = prefix + typ + " " + name
                yield decl + ";"
                for val in ("0", "1", "-1", "0u", "0U", "false", "true", "0.0f"):
                    yield f"{decl} = {val};"
                    yield f"{decl}={val};"
    for stream in ("stdout", "stderr", "NULL"):
        for prefix in ("", "std::"):
            yield f"{prefix}fflush({stream});"
    for expr in ("break", "continue", "return", "return 0", "return 1",
                 "return -1", "return true", "return false", "return NULL",
                 "return nullptr", "abort()", "exit(0)", "exit(1)"):
        yield expr + ";"


def match(keys):
    pending = set(keys)
    if any(not re.fullmatch("[0-9a-f]{64}", key) for key in pending):
        raise ValueError("Expected lowercase SHA-256 digests")
    for line in candidates():
        if not pending:
            break
        digest = hashlib.sha256(line.encode("ascii")).hexdigest()
        if digest in pending:
            pending.remove(digest)
            yield digest, line


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inventory", type=Path)
    args = parser.parse_args()
    for key, line in match(args.inventory.read_text(encoding="ascii").splitlines()):
        print(key, line, sep="\t")
