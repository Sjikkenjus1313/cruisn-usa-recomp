#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Build Cruis'n USA Recomp locally from a user-supplied USA Rev 2 ROM (.z64).

Usage:
    python3 build.py --rom /path/to/cruisn.z64
    python3 build.py --rom /path/to/cruisn.z64 --n64recomp /path/to/N64Recomp
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path as P
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = P(__file__).resolve().parent
ROM_SHA256 = "86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6"
ROM_SIZE = 8388608
BINDINGS49_SHA256 = "8cfc3e3192e57cd8f1404face79a4613c9197a2589f26edcc93b7548b9947907"


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: P) -> str:
    return sha256_bytes(path.read_bytes())


def require(cond: bool, msg: str) -> None:
    if not cond:
        raise RuntimeError(msg)


def write_bytes(path: P, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def find_n64recomp(user_path: P | None) -> P:
    if user_path is not None:
        p = user_path.expanduser().resolve()
        require(p.is_file(), f"N64Recomp binary not found: {p}")
        return p
    exe = "N64Recomp.exe" if os.name == "nt" else "N64Recomp"
    candidates = [
        ROOT / "third_party/N64Recomp/build" / exe,
        ROOT / "third_party/N64Recomp/build/Release" / exe,
    ]
    found = shutil.which(exe) or shutil.which("N64Recomp")
    if found:
        candidates.append(P(found))
    for c in candidates:
        if c.is_file():
            return c.resolve()
    raise RuntimeError(
        f"Could not find {exe}. Build N64Recomp first (see README.md) or pass --n64recomp /path/to/{exe}."
    )


def prepare_recomp_h(n64recomp_bin: P, n64recomp_src: P | None, dest: P) -> None:
    pin = json.loads((ROOT / "third_party/n64recomp/n64recomp-source-pin.json").read_text())
    expected_mod = pin["header"]["modified_sha256"]
    expected_up = pin["header"]["upstream_sha256_recovered"]

    candidates = []
    if n64recomp_src is not None:
        candidates.append(n64recomp_src.expanduser().resolve() / "include/recomp.h")
    candidates.extend([
        n64recomp_bin.parent.parent / "include/recomp.h",
        n64recomp_bin.parent.parent.parent / "include/recomp.h",
        ROOT / "third_party/N64Recomp/include/recomp.h",
    ])
    src_h = next((c for c in candidates if c.is_file()), None)
    require(
        src_h is not None,
        "Could not locate N64Recomp include/recomp.h. Pass --n64recomp-src /path/to/N64Recomp.",
    )
    digest = sha256_file(src_h)
    dest.parent.mkdir(parents=True, exist_ok=True)
    if digest == expected_mod:
        shutil.copy2(src_h, dest)
    elif digest == expected_up:
        patcher = ROOT / "third_party/n64recomp/prepare_runtime_header.py"
        if dest.exists():
            dest.unlink()
        subprocess.run([sys.executable, "-B", str(patcher), str(src_h), str(dest)], check=True)
    else:
        raise RuntimeError(f"Unexpected N64Recomp include/recomp.h SHA-256: {digest}")
    require(sha256_file(dest) == expected_mod, "Patched recomp.h SHA-256 mismatch")


def run_frontend(rom_bytes: bytes, n64recomp_bin: P, work_dir: P) -> P:
    """Run pure-Python ELF builder + N64Recomp + overlay workers into work_dir."""
    sys.path.insert(0, str(ROOT / "tools/frontend"))
    from elf_builder import build_mips_elf
    from prepare_callback_config import prepare as prepare_cb_toml, ENTRIES as CB_ENTRIES

    frontend_dir = ROOT / "tools/frontend"
    recomp_toml = (frontend_dir / "recomp.toml").read_bytes()

    if work_dir.exists():
        shutil.rmtree(work_dir)
    base_dir = work_dir / "baseline"
    (base_dir / "recomp_out/functions").mkdir(parents=True, exist_ok=True)
    (base_dir / "recomp.toml").write_bytes(recomp_toml)

    print("[1/4] Packaging ROM segments into big-endian MIPS ELF (pure Python)...", flush=True)
    elf_bytes = build_mips_elf(rom_bytes)
    (base_dir / "cruisn_aligned.elf").write_bytes(elf_bytes)

    print(f"[1/4] Running N64Recomp ({n64recomp_bin.name}) on user ROM...", flush=True)
    res = subprocess.run([str(n64recomp_bin), "recomp.toml"], cwd=base_dir, capture_output=True, text=True, timeout=300)
    if res.returncode != 0:
        raise RuntimeError(f"N64Recomp failed ({res.returncode}):\n{res.stdout}\n{res.stderr}")

    # Run overlay workers (segment0 and segment2) using a transient ROM copy removed immediately
    ov_dir = work_dir / "overlays"
    (ov_dir / "recomp_out/functions").mkdir(parents=True, exist_ok=True)
    tmp_rom = ov_dir / "cruisn.z64"
    tmp_rom.write_bytes(rom_bytes)
    try:
        for worker in ("segment0_worker.py", "segment2_worker.py"):
            wres = subprocess.run(
                [sys.executable, "-B", str(frontend_dir / "overlay" / worker)],
                cwd=ov_dir,
                capture_output=True,
                text=True,
                timeout=300,
            )
            if wres.returncode != 0:
                raise RuntimeError(f"{worker} failed ({wres.returncode}):\n{wres.stdout}\n{wres.stderr}")
    finally:
        tmp_rom.unlink(missing_ok=True)

    # Also run callback pass to verify expected callbacks match
    cb_dir = work_dir / "callbacks"
    (cb_dir / "recomp_out/functions").mkdir(parents=True, exist_ok=True)
    cb_toml, _ = prepare_cb_toml(recomp_toml.decode(), CB_ENTRIES)
    (cb_dir / "recomp.toml").write_text(cb_toml)
    shutil.copy2(base_dir / "cruisn_aligned.elf", cb_dir / "cruisn_aligned.elf")
    cres = subprocess.run([str(n64recomp_bin), "recomp.toml"], cwd=cb_dir, capture_output=True, text=True, timeout=300)
    if cres.returncode != 0:
        raise RuntimeError(f"N64Recomp callback pass failed ({cres.returncode}):\n{cres.stdout}\n{cres.stderr}")

    return work_dir


def generate_all_units(rom_path: P, rom_bytes: bytes, frontend_dir: P, recomp_h_path: P, gen_dir: P) -> None:
    """Run all local ROM-to-C generators and emit build/generated/."""
    print("[2/4] Resolving ROM bindings and generating local C translation units...", flush=True)
    gen_mod_dir = str(ROOT / "tools/generators")
    if gen_mod_dir not in sys.path:
        sys.path.insert(0, gen_mod_dir)

    cfg_dir = ROOT / "tools/config"
    if gen_dir.exists():
        shutil.rmtree(gen_dir)
    gen_dir.mkdir(parents=True, exist_ok=True)

    # Binding derivation chain (runs in a temporary workspace so intermediate files stay tidy)
    import bootstrap
    import resolve as resolve_mod
    import branchbind
    import layout26
    import provider as provider28
    import heap28
    import bounds29
    import resolve30
    import cursor as cursor31
    import audio_fields
    import resolve49

    with tempfile.TemporaryDirectory(dir=gen_dir, prefix=".bind-") as tmp_s:
        t = P(tmp_s)
        stage = t / "stage"
        stage.mkdir()

        # Copy frontend outputs needed by resolve/branchbind
        shutil.copytree(frontend_dir, stage / "frontend")
        sel_bytes = (cfg_dir / "selectors.json").read_bytes()
        sel = json.loads(sel_bytes)
        generated_h, proof, missing = bootstrap.derive(rom_bytes, sel)
        (stage / "local.h").write_bytes(generated_h)
        (stage / "evidence.json").write_bytes(json.dumps(proof).encode())
        receipt0 = dict(
            status="HOLD",
            distribution_clearance=False,
            game_build=False,
            core_functions=988,
            local=len(proof),
            held=missing,
            renderer_files=27,
            notices=6,
            header=sha256_bytes(generated_h),
            rom=ROM_SHA256,
        )
        (stage / "receipt.json").write_bytes(json.dumps(receipt0, indent=2).encode())
        (stage / "HOLD").write_bytes(b"Local preparation workspace.\n")

        # Refine with frontend
        resolve_mod.refine(stage, cfg_dir / "selectors.json", stage / "bindings")
        branchbind.bind(rom_path, cfg_dir / "selectors.json", stage, t / "b1")
        layout26.build(rom_path, cfg_dir, t / "b1", t / "b2")
        provider28.extend(rom_path, cfg_dir, t / "b2", t / "b3")
        heap28.extend(rom_path, cfg_dir, t / "b3", t / "b4")
        bounds29.extend(rom_path, cfg_dir, t / "b4", t / "b5")
        resolve30.extend(rom_path, cfg_dir, t / "b5", t / "b6")
        cursor31.apply(rom_path, cfg_dir, t / "b6")
        audio_fields.apply(rom_path, cfg_dir, t / "b6")

        local_h_bytes = (t / "b6/local.h").read_bytes()
        local_receipt_bytes = (t / "b6/receipt.json").read_bytes()

        bindings49_h, b49_receipt = resolve49.update(
            rom_bytes,
            local_h_bytes,
            local_receipt_bytes,
            (cfg_dir / "constraints.json").read_bytes(),
            sel_bytes,
        )
        require(sha256_bytes(bindings49_h) == BINDINGS49_SHA256, "bindings49.h digest mismatch")

    # Write bindings49.h, callback_config.h, and audio8_hooks.h shim at gen_dir root
    write_bytes(gen_dir / "bindings49.h", bindings49_h)
    names = re.findall(rb"#define (\w+) 0x[0-9a-fA-F]{8}", bindings49_h)
    cb_cfg = b'#pragma once\n#include "bindings49.h"\n'
    for key, idx in (("ENTRY", 19), ("LOW", 184), ("HIGH", 186), ("POOL", 192)):
        cb_cfg += b"#define CALLBACK_" + key.encode() + b" " + names[idx] + b"\n"
    write_bytes(gen_dir / "callback_config.h", cb_cfg)
    shutil.copy2(ROOT / "src/host/audio8_hooks.h", gen_dir / "audio8_hooks.h")

    fn_out = gen_dir / "recomp_out/functions"
    fn_out.mkdir(parents=True, exist_ok=True)
    shutil.copy2(recomp_h_path, fn_out / "recomp.h")

    base_fn_dir = frontend_dir / "baseline/recomp_out/functions"
    seg0_bytes = (frontend_dir / "overlays/segment0-generated.c").read_bytes()
    seg2_bytes = (frontend_dir / "overlays/segment2-generated.c").read_bytes()

    def base_unit(n: int) -> bytes:
        return (base_fn_dir / f"funcs_{n}.c").read_bytes()

    # Generate lookup.cpp and funcs.h
    import lookup_provider
    import header_provider
    import unit_provider
    import leaves as leaves39
    import runtime_units
    import overlay41
    import unit41
    import generate42
    import menu43
    import provider44
    import sync44
    import guest45
    import units46
    import provider46
    import provider47
    import entry47
    import body47
    import symbols47
    import local48
    import ports
    import arena
    import guard50
    import engine51
    import startup51
    import events51
    import bank51
    import leaves51
    import layout52

    write_bytes(fn_out / "lookup.cpp", lookup_provider.generate(rom_path))

    samples = {
        "frontend/baseline/recomp_out/functions/funcs.h": (base_fn_dir / "funcs.h").read_bytes(),
        "frontend/overlays/segment0-generated.c": seg0_bytes,
        "frontend/overlays/segment2-generated.c": seg2_bytes,
    }
    funcs_h = header_provider.generate(rom_bytes, samples)
    write_bytes(fn_out / "funcs.h", funcs_h)

    # Units 0..20
    for i in menu43.pins:
        write_bytes(fn_out / f"funcs_{i}.c", menu43.generate(rom_bytes, i, base_unit(i), local_h_bytes))
    for i in provider44.pins:
        out_name = "cleancard.c" if i == 4 else "funcs_3.c"
        write_bytes(fn_out / out_name, provider44.generate(rom_bytes, i, base_unit(i), local_h_bytes))
    for i in generate42.pins:
        write_bytes(fn_out / f"funcs_{i}.c", generate42.generate(rom_bytes, i, base_unit(i), local_h_bytes))
    write_bytes(fn_out / "funcs_6.c", sync44.generate(rom_bytes, 6, base_unit(6), local_h_bytes))
    for unit_name in runtime_units.PINS:
        write_bytes(fn_out / unit_name, runtime_units.generate(rom_bytes, unit_name, (base_fn_dir / unit_name).read_bytes(), "windows"))
    for i, out_name in ((10, "funcs_10.c"), (11, "cleansound.c")):
        write_bytes(fn_out / out_name, guest45.source(rom_bytes, i, base_unit(i)))
    write_bytes(fn_out / "funcs_12.c", unit41.generate(rom_bytes, base_unit(12), base_unit(7), local_h_bytes))
    write_bytes(fn_out / "funcs_13.c", unit_provider.generate(base_unit(13)))
    for unit_name in leaves39.PINS:
        write_bytes(fn_out / unit_name, leaves39.generate(rom_bytes, unit_name, (base_fn_dir / unit_name).read_bytes()))
    for i, out_name in ((17, "cleaneep.c"), (18, "funcs_18.c")):
        text, tab = units46.generate(rom_bytes, i, base_unit(i))
        write_bytes(fn_out / out_name, text)
        write_bytes(fn_out / f"dispatch{i}.inc", tab)
    write_bytes(fn_out / "funcs_20.c", overlay41.generate(rom_bytes, seg2_bytes))

    # Unit 19 + VM tables + missing_stubs.c (E9play47..52)
    layout47_bytes = (cfg_dir / "layout47.json").read_bytes()
    ex47_bytes = (cfg_dir / "exceptions.json").read_bytes()
    budgets47 = json.loads((cfg_dir / "budgets.json").read_bytes())
    profile48_bytes = (cfg_dir / "profile48.json").read_bytes()

    emitted47 = provider47.emit(rom_bytes, layout47_bytes, funcs_h)
    for k, v in emitted47.items():
        write_bytes(fn_out / k, v)
    write_bytes(fn_out / "funcs_19.c", entry47.unit(rom_bytes, base_unit(19), budgets47))

    # Compose missing_stubs.c + its 29 local .inc files + E9play52 layouts
    stub_files = {
        k: v
        for k, v in emitted47.items()
        if k == "selectors47.inc" or k in {f"vm20_{i}.inc" for i in (17, 21, 33, 36)}
    }
    cb, items = symbols47.generate(rom_bytes, funcs_h, layout47_bytes, ex47_bytes)
    stub_files["bindings47.inc"] = (
        b"#define CALLBACKS47 " + cb + b"\n"
        + b"\n".join(b"#define MAPPED_%d " % i + v for i, v in enumerate(items))
        + b"\n"
    )
    stub_files["segment47.inc"] = body47.generate(rom_bytes, seg0_bytes, funcs_h)[0]
    offsets = {sha256_bytes(rom_bytes[i:i + 128]): i for i in range(0x5EA10, 0x5EA10 + 0x40000, 4)}
    for n, length in ((43, 18), (44, 43)):
        pc = offsets[json.loads(ex47_bytes)[n - 42]] - 0x5EA10 + 0x80025C80
        stub_files[f"leaf{n}.inc"] = body47.leaf(rom_bytes, pc, length)
    stub_files.update(local48.generate(rom_bytes, funcs_h, stub_files["bindings47.inc"], profile48_bytes))

    vals = {int(n): int(v, 16) for n, v in re.findall(rb"#define GUEST_U_(\d+) 0x(\w{8})", stub_files["values48.inc"])}
    rows = re.findall(rb"\{0x([a-fA-F0-9]{8})u,&(\w+)\}", stub_files["bindings47.inc"])
    info = {
        i: re.search(rb"\w+_([a-fA-F0-9]{8})", stub_files[f"entry{i}.inc"])[1].decode().upper()
        for i in (6, 8, 10, 11, 13)
    }
    ptr = int(info[8], 16)
    start = 4096 + ptr - int.from_bytes(rom_bytes[8:12], "big")
    hi, lo = struct.unpack_from(">II", rom_bytes, start)
    require(hi >> 16 == 0x3C0E and lo >> 16 == 0x8DCE and vals[32] == (hi & 65535) << 16, "entry8 instruction check")
    info.update(disp=struct.unpack_from(">h", rom_bytes, start + 6)[0], resume="func_%08X" % (ptr + 8))

    prepared_addrs = {int(v, 16) for v in re.findall(rb"#define \w+ 0x([a-fA-F0-9]{8})", bindings49_h)}
    limit = vals[0] + (4 << 20)
    base = limit - 261 * 1024
    control = vals[47] - 16
    require({control, control + 4, base, limit} <= prepared_addrs, "prepared heap bounds check")

    replacements = ports.adapters(info, vals[51])
    replacements.update(arena.heap(info, control, base, limit))
    replacements["memory.hpp"] = guard50.memory(rom_bytes, vals, prepared_addrs, base)
    replacements.update(engine51.dispatch(vals, rows))
    replacements.update(events51.audio(vals, rows, rom_bytes, bindings49_h, 3))
    replacements["bootstrap.hpp"] = startup51.bootstrap(rows)
    replacements["bank.hpp"] = bank51.bank(vals, rows, rom_bytes, bindings49_h)

    for name, text in replacements.items():
        marker = b'#include "' + name.encode() + b'"'
        targets = [k for k, v in stub_files.items() if marker in v]
        require(len(targets) == 1, f"missing include marker for {name}")
        target = targets[0]
        stub_files[target] = stub_files[target].replace(marker, ("\n" + text + "\n").encode())

    # Write missing_stubs.c and its local .inc files into a dedicated stubs/ subdir
    # so its dispatch17.inc does not collide with cleaneep.c's dispatch17.inc.
    stubs_fn_out = gen_dir / "stubs/recomp_out/functions"
    stubs_fn_out.mkdir(parents=True, exist_ok=True)
    shutil.copy2(recomp_h_path, stubs_fn_out / "recomp.h")
    shutil.copy2(fn_out / "funcs.h", stubs_fn_out / "funcs.h")
    shutil.copy2(ROOT / "src/host/audio8_hooks.h", gen_dir / "stubs/audio8_hooks.h")
    for k, v in stub_files.items():
        write_bytes(stubs_fn_out / k, v)

    write_bytes(gen_dir / "stage99z6a1_leaves.hpp", leaves51.emit(rom_bytes, stub_files["lookup0.inc"], vals))
    write_bytes(gen_dir / "audio_layout52.h", layout52.emit_audio_layout(rom_bytes, bindings49_h))
    write_bytes(gen_dir / "synth_layout52.h", layout52.emit_synth_layout(rom_bytes, funcs_h, bindings49_h, rows))
    print(f"[2/4] Generated {len(list(fn_out.glob('*.c'))) + 2} C/C++ translation units in {gen_dir}", flush=True)


def detect_sdl2_flags(is_win: bool) -> tuple[list[str], list[str]]:
    if is_win:
        msys_root = P(os.environ.get("MSYS2_UCRT64", "C:/msys64/ucrt64"))
        inc = msys_root / "include/SDL2"
        lib = msys_root / "lib"
        return [f"-I{inc}"], [f"-L{lib}", "-lSDL2"]
    pkg = shutil.which("pkg-config")
    if pkg:
        c = subprocess.run([pkg, "--cflags", "sdl2"], capture_output=True, text=True)
        l = subprocess.run([pkg, "--libs", "sdl2"], capture_output=True, text=True)
        if c.returncode == 0 and l.returncode == 0:
            return c.stdout.split(), l.stdout.split() + ["-ldl"]
    return ["-I/usr/include/SDL2", "-D_REENTRANT"], ["-lSDL2", "-ldl"]


def compile_and_link(gen_dir: P, out_dir: P, jobs: int, main_only: bool = False) -> P:
    is_win = os.name == "nt"
    env = os.environ.copy()
    if is_win:
        msys_bin = P(os.environ.get("MSYS2_UCRT64", "C:/msys64/ucrt64")) / "bin"
        gcc = str(msys_bin / "gcc.exe")
        gxx = str(msys_bin / "g++.exe")
        env["PATH"] = str(msys_bin) + os.pathsep + env.get("PATH", "")
    else:
        gcc = shutil.which("gcc") or "gcc"
        gxx = shutil.which("g++") or "g++"

    sdl_cflags, sdl_libs = detect_sdl2_flags(is_win)
    obj_dir = out_dir / "obj"
    obj_dir.mkdir(parents=True, exist_ok=True)

    fn_dir = gen_dir / "recomp_out/functions"
    hle_src = ROOT / "third_party/mupen64plus-rsp-hle/src"

    cpp_common = [
        "-std=c++17", "-O2", "-fpermissive", "-w", "-pthread",
        "-DSDL_MAIN_HANDLED", "-DCUSA100_DISABLE_FRAME_CAPTURE",
        *sdl_cflags,
        *(
            ["-D_WIN32_WINNT=0x0A00", "-DWINVER=0x0A00", "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN", "-D_REENTRANT", "-Wa,-mbig-obj"]
            if is_win else []
        ),
        "-I" + str(ROOT / "src/host"),
        "-I" + str(gen_dir),
        "-I" + str(ROOT / "src/hooks"),
        "-I" + str(ROOT / "src/include"),
        "-I" + str(fn_dir),
        "-x", "c++",
    ]
    c_common = [
        "-std=gnu99", "-O2", "-fwrapv", "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections",
        *(["-D_WIN32_WINNT=0x0A00", "-DWINVER=0x0A00"] if is_win else []),
        "-I" + str(hle_src),
    ]

    cpp_units = [
        ("main", ROOT / "src/main.cpp", []),
        ("stage100_tls", ROOT / "src/stage100_tls.cpp", []),
        ("lookup", fn_dir / "lookup.cpp", []),
        ("missing_stubs", gen_dir / "stubs/recomp_out/functions/missing_stubs.c", ["-I" + str(gen_dir / "stubs/recomp_out/functions")]),
    ]
    for i in range(21):
        name = {4: "cleancard", 11: "cleansound", 17: "cleaneep"}.get(i, f"funcs_{i}")
        cpp_units.append((name, fn_dir / f"{name}.c", []))

    c_units = [
        ("renderer_stage92_reference", ROOT / "src/renderer/stage92_reference.c"),
        ("renderer_alist", hle_src / "alist.c"),
        ("renderer_alist_audio", hle_src / "alist_audio.c"),
        ("renderer_audio", hle_src / "audio.c"),
        ("renderer_memory", hle_src / "memory.c"),
    ]

    tasks = []
    for stem, src, extra_inc in cpp_units:
        require(src.is_file(), f"Missing unit source: {src}")
        tasks.append((stem, [gxx, *extra_inc, *cpp_common, "-c", str(src), "-o", str(obj_dir / f"{stem}.o")]))
    for stem, src in c_units:
        require(src.is_file(), f"Missing C renderer source: {src}")
        tasks.append((stem, [gcc, *c_common, "-c", str(src), "-o", str(obj_dir / f"{stem}.o")]))

    print(f"[3/4] Compiling {len(tasks)} translation units ({jobs} parallel jobs)...", flush=True)

    def run_one(item):
        stem, cmd = item
        obj_p = obj_dir / f"{stem}.o"
        if main_only and stem != "main" and obj_p.is_file():
            return obj_p
        proc = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=300)
        if proc.returncode != 0:
            raise RuntimeError(f"Compilation failed for {stem}:\n{proc.stderr[:2000]}")
        return obj_p

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = list(pool.map(run_one, tasks))

    if is_win:
        rc_path = ROOT / "src/host/cruisn.rc"
        windres = msys_bin / "windres.exe"
        if rc_path.is_file() and windres.is_file():
            res_obj = obj_dir / "cruisn_icon.res.o"
            rproc = subprocess.run(
                [str(windres), "-I", str(ROOT / "src/host"), str(rc_path), "-O", "coff", "-o", str(res_obj)],
                env=env, capture_output=True, text=True, timeout=60,
            )
            if rproc.returncode != 0:
                raise RuntimeError(f"windres failed:\n{rproc.stderr[:1000]}")
            objects.append(res_obj)

    exe_name = "CruisnUSA.exe" if is_win else "CruisnUSA"
    exe_path = out_dir / exe_name
    link_cmd = [
        gxx, "-pthread",
        *(["-mwindows"] if is_win else []),
        "-o", str(exe_path),
        *[str(o) for o in objects],
        *(["-Wl,--gc-sections"] if is_win else []),
        *sdl_libs,
        *(["-lopengl32"] if is_win else ["-lGL"]),
    ]
    print(f"[4/4] Linking {exe_path} ({len(objects)} objects)...", flush=True)
    lproc = subprocess.run(link_cmd, env=env, capture_output=True, text=True, timeout=300)
    if lproc.returncode != 0:
        raise RuntimeError(f"Linking failed:\n{lproc.stderr[:2000]}")

    print(f"SUCCESS: Built {exe_path} (SHA-256: {sha256_file(exe_path)})", flush=True)
    return exe_path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=P, help="Path to user-supplied Cruis'n USA (USA) (Rev 2) .z64 ROM")
    parser.add_argument("--n64recomp", type=P, default=None, help="Path to N64Recomp executable")
    parser.add_argument("--n64recomp-src", type=P, default=None, help="Path to N64Recomp source directory (for include/recomp.h)")
    parser.add_argument("--out", type=P, default=ROOT / "build", help="Build output directory (default: ./build)")
    parser.add_argument("--jobs", type=int, default=max(1, min(4, os.cpu_count() or 2)), help="Parallel compile jobs")
    parser.add_argument("--prepare-only", action="store_true", help="Only run ROM preparation/generation into <out>/generated")
    parser.add_argument("--compile-only", action="store_true", help="Skip ROM generation and compile existing <out>/generated")
    parser.add_argument("--main-only", action="store_true", help="Recompile only src/main.cpp and relink (fast host QoL iteration)")
    args = parser.parse_args()

    out_dir = args.out.expanduser().resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    gen_dir = out_dir / "generated"

    if not args.compile_only:
        require(args.rom is not None, "--rom is required unless --compile-only is set")
        rom_path = args.rom.expanduser().resolve()
        require(rom_path.is_file(), f"ROM not found: {rom_path}")
        rom_bytes = rom_path.read_bytes()
        require(len(rom_bytes) == ROM_SIZE, f"Unexpected ROM size: {len(rom_bytes)} (expected {ROM_SIZE})")
        require(
            sha256_bytes(rom_bytes) == ROM_SHA256,
            f"Unsupported ROM SHA-256. Expected Cruis'n USA (USA) (Rev 2) {ROM_SHA256}.",
        )
        n64recomp_bin = find_n64recomp(args.n64recomp)
        recomp_h_dest = out_dir / "recomp.h"
        prepare_recomp_h(n64recomp_bin, args.n64recomp_src, recomp_h_dest)
        frontend_dir = run_frontend(rom_bytes, n64recomp_bin, out_dir / "frontend")
        generate_all_units(rom_path, rom_bytes, frontend_dir, recomp_h_dest, gen_dir)

    if not args.prepare_only:
        compile_and_link(gen_dir, out_dir, args.jobs, main_only=args.main_only)

    return 0


if __name__ == "__main__":
    sys.exit(main())
