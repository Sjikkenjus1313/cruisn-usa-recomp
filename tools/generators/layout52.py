# SPDX-License-Identifier: GPL-2.0-or-later
"""Derive audio bank, sequence, and synth verifier layout headers from the verified ROM."""
import re
import struct

SN64_OFFSET = 0x5C40D0
MAIN_SEG_SIZE = 0x3C860
PRELOAD_LIMIT = 159
MAX_TRACKS = 9


def require(cond, msg="layout52 verification failed"):
    if not cond:
        raise ValueError(msg)


def u16be(buf, off):
    require(0 <= off and off + 2 <= len(buf), "u16be bounds")
    return struct.unpack_from(">H", buf, off)[0]


def u32be(buf, off):
    require(0 <= off and off + 4 <= len(buf), "u32be bounds")
    return struct.unpack_from(">I", buf, off)[0]


def parse_bindings(header_bytes):
    by_name = {}
    by_val = {}
    for line in header_bytes.splitlines():
        m = re.match(rb"#define\s+(\w+)\s+0x([0-9A-Fa-f]{8})([uUlL]*)\b", line.strip())
        if m:
            name = m.group(1).decode()
            val = int(m.group(2), 16)
            by_name[name] = val
            by_val.setdefault(val, name)
    require(len(by_name) >= 190, "short bindings49.h")
    return by_name, by_val


def parse_funcs_h(funcs_bytes):
    addr_to_name = {}
    for m in re.finditer(rb"void\s+((?:func|static_3)_([0-9A-Fa-f]{8}))\s*\(", funcs_bytes):
        addr = int(m.group(2), 16)
        addr_to_name[addr] = m.group(1).decode()
    require(len(addr_to_name) >= 500, "incomplete funcs.h")
    return addr_to_name


def scan_rom_func(raw, main_base, va, addr_to_name, max_insns=512):
    require(main_base <= va < main_base + MAIN_SEG_SIZE and (va & 3) == 0, "func va bounds")
    calls = []
    refs = set()
    lui = {}

    def record_ref(w):
        op = w >> 26
        rs = (w >> 21) & 31
        rt = (w >> 16) & 31
        imm = w & 0xFFFF
        simm = imm - 0x10000 if (imm & 0x8000) else imm
        if op == 15:
            lui[rt] = imm << 16
        elif op in (9, 32, 33, 35, 36, 37, 40, 41, 43) and rs in lui:
            addr = (lui[rs] + simm) & 0xFFFFFFFF
            if 0x80100000 <= addr < 0x80200000:
                refs.add(addr)

    for i in range(max_insns):
        pc = va + i * 4
        w = u32be(raw, 4096 + (pc - main_base))
        op = w >> 26
        if op in (2, 3):
            target = (pc & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            if target in addr_to_name and target != va:
                calls.append(target)
            if op == 3:
                lui.clear()
        else:
            record_ref(w)
        if w == 0x03E00008:
            delay = u32be(raw, 4096 + (pc + 4 - main_base))
            record_ref(delay)
            return calls, refs
    raise ValueError(f"missing jr $ra in {va:#010x}")


def emit_audio_layout(raw, bindings_bytes):
    require(len(raw) >= SN64_OFFSET + 64, "ROM too small for SN64")
    require(raw[SN64_OFFSET:SN64_OFFSET + 4] == b"SN64", "missing SN64 magic")
    require(u32be(raw, SN64_OFFSET + 4) == 2, "unexpected SN64 version")
    bank_body_len = u32be(raw, SN64_OFFSET + 24)
    bank_sub_off = SN64_OFFSET + 32
    bank_body_off = SN64_OFFSET + 56
    require(bank_body_len > 0 and bank_body_off + bank_body_len <= len(raw), "SN64 payload bounds")

    seq_hdr_off = raw.find(b"SSEQ", SN64_OFFSET)
    require(seq_hdr_off > bank_body_off, "missing SSEQ magic")
    require(u32be(raw, seq_hdr_off + 4) == 2, "unexpected SSEQ version")
    seq_count = u16be(raw, seq_hdr_off + 14)
    require(seq_count == 173, "unexpected SSEQ count")
    seq_rows_off = seq_hdr_off + 32
    seq_rows_len = seq_count * 16
    seq_data_off = seq_rows_off + seq_rows_len
    require(seq_data_off <= len(raw), "SSEQ table bounds")

    by_name, _ = parse_bindings(bindings_bytes)
    table_va = by_name["E9_BIND_99F56CB4E0C75F5C1FFF"]
    start_va = by_name["E9_BIND_5467BC5F35ACD3CE6D54"]
    limit_va = by_name["E9_BIND_2583F388EFE97806FBFD"]
    require(start_va - table_va == seq_rows_len, "table/start span mismatch")

    preload_rows = 0
    preload_bytes = 0
    used = 0
    for i in range(PRELOAD_LIMIT):
        d = seq_rows_off + i * 16
        tracks = u16be(raw, d)
        mode = raw[d + 2]
        length = u32be(raw, d + 4)
        offset = u32be(raw, d + 8)
        ptr = u32be(raw, d + 12)
        require(ptr == 0, "ROM descriptor pointer nonzero")
        if tracks > MAX_TRACKS:
            continue
        require(mode == 0 and tracks > 0 and length > 0, "invalid preload descriptor")
        payload_off = seq_data_off + offset
        require(payload_off + length <= len(raw), "preload payload ROM bounds")
        q = 0
        for _ in range(tracks):
            require(q + 20 <= length, "track header bounds")
            tcount = u16be(raw, payload_off + q + 14)
            tdata = u32be(raw, payload_off + q + 16)
            nxt = q + 20 + 4 * tcount + tdata
            require(tcount < 32768 and nxt <= length, "track body bounds")
            q = nxt
        ptr_va = start_va + used
        dst_va = (ptr_va + 12 * tracks + 7) & ~7
        add = ((12 * tracks + 7) & ~7) + length
        require(dst_va + length <= limit_va, "preload heap bounds")
        preload_bytes += add
        used = dst_va + length - start_va
        preload_rows += 1

    require(preload_rows == PRELOAD_LIMIT and preload_bytes > 0 and used == preload_bytes, "preload plan mismatch")
    require(start_va + ((preload_bytes + 15) & ~15) <= limit_va, "aligned preload bounds")

    lines = [
        "// Generated locally from the verified user ROM; do not distribute.",
        "#pragma once",
        f"#define LOCAL_SEQUENCE_ROWS {seq_rows_off}u",
        f"#define LOCAL_SEQUENCE_DATA {seq_data_off}u",
        f"#define AUDIO52_BANK_HDR_OFF {SN64_OFFSET}u",
        "#define AUDIO52_BANK_HDR_LEN 32u",
        f"#define AUDIO52_BANK_SUB_OFF {bank_sub_off}u",
        "#define AUDIO52_BANK_SUB_LEN 24u",
        f"#define AUDIO52_BANK_BODY_OFF {bank_body_off}u",
        f"#define AUDIO52_BANK_BODY_LEN {bank_body_len}u",
        f"#define AUDIO52_SEQ_HDR_OFF {seq_hdr_off}u",
        "#define AUDIO52_SEQ_HDR_LEN 32u",
        f"#define AUDIO52_SEQ_ROWS_OFF {seq_rows_off}u",
        f"#define AUDIO52_SEQ_ROWS_LEN {seq_rows_len}u",
        f"#define AUDIO52_SEQ_DATA_OFF {seq_data_off}u",
        f"#define AUDIO52_SEQ_COUNT {seq_count}u",
        f"#define AUDIO52_PRELOAD_LIMIT {PRELOAD_LIMIT}u",
        f"#define AUDIO52_PRELOAD_ROWS {preload_rows}u",
        f"#define AUDIO52_PRELOAD_BYTES {preload_bytes}u",
        "",
    ]
    return "\n".join(lines).encode()


def emit_synth_layout(raw, funcs_bytes, bindings_bytes, rows):
    main_base = u32be(raw, 8)
    require(main_base == 0x80100000, "unexpected ROM entry point")
    addr_to_name = parse_funcs_h(funcs_bytes)
    by_name, _ = parse_bindings(bindings_bytes)

    require(len(rows) > 375, "short bindings47 table")
    init_va = int(rows[375][0], 16)
    require(init_va in addr_to_name and rows[375][1].decode() == addr_to_name[init_va], "synth entry mismatch")

    init_calls, init_refs = scan_rom_func(raw, main_base, init_va, addr_to_name)
    require(len(init_calls) >= 10, "synth entry call count")
    rate_va = init_calls[3]
    core_va = init_calls[7]
    player_va = init_calls[8]
    final_va = init_calls[9]

    rate_calls, rate_refs = scan_rom_func(raw, main_base, rate_va, addr_to_name)
    require(len(rate_refs) == 1, "clock reference mismatch")
    clock_va = next(iter(rate_refs))

    core_calls, _ = scan_rom_func(raw, main_base, core_va, addr_to_name)
    core_unique = list(dict.fromkeys(core_calls))
    require(len(core_unique) >= 5, "core call count")
    alloc_va = core_unique[0]
    clear_va = core_unique[1]
    list_va = core_unique[2]
    mgr_va = core_calls[-1]

    mgr_calls, mgr_refs = scan_rom_func(raw, main_base, mgr_va, addr_to_name)
    require(len(mgr_calls) == 1, "manager tail call mismatch")
    deep_va = mgr_calls[0]
    mgr_global_candidates = [a for a in sorted(mgr_refs) if (a & 0xFFFF) != 0]
    require(len(mgr_global_candidates) == 1, "manager global ref mismatch")
    mgr_global_va = mgr_global_candidates[0]

    deep_calls, _ = scan_rom_func(raw, main_base, deep_va, addr_to_name)
    deep_statics = list(dict.fromkeys(a for a in deep_calls if addr_to_name[a].startswith("static_3_")))
    require(len(deep_statics) == 13, "deep static_3 call count")
    (
        rec3_va,
        rec6_va,
        rec7_va,
        alt_va,
        af00_va,
        a854_va,
        b050_va,
        a7cc_va,
        bba0_va,
        a8fc_va,
        bfb4_va,
        cb00_va,
        cc10_va,
    ) = deep_statics

    player_calls, player_refs = scan_rom_func(raw, main_base, player_va, addr_to_name)
    require(len(player_calls) == 1 and mgr_global_va in player_refs, "player link call mismatch")
    link_va = player_calls[0]

    link_calls, _ = scan_rom_func(raw, main_base, link_va, addr_to_name)
    require(len(link_calls) == 2 and link_calls[0] == link_calls[1], "irq call mismatch")
    irq_va = link_calls[0]

    _, final_refs = scan_rom_func(raw, main_base, final_va, addr_to_name)
    final_sorted = sorted(final_refs)
    require(len(final_sorted) == 2, "finalizer state refs mismatch")
    final_flag_va, started_va = final_sorted

    ready_va = by_name["E9_BIND_C7B5533EE69D26A0E4BE"]
    lock_va = by_name["E9_BIND_3D90441A5BB804CAD532"]
    heap_base_va = by_name["E9_BIND_F6DD61B5B1FE136642AA"]
    heap_cursor_va = by_name["E9_BIND_470497197B0E16772248"]
    mgr_struct_va = by_name["E9_BIND_339F90D556263441A6C9"]
    player_struct_va = by_name["E9_BIND_FAA65E59E6C0CDAFC275"]

    require(ready_va in init_refs, "ready flag not referenced in synth entry")
    require(final_flag_va == ready_va + 0x10, "final flag offset mismatch")
    require(lock_va - started_va == 20, "started/lock span mismatch")
    require(heap_cursor_va == heap_base_va + 4, "heap cursor offset mismatch")
    require(player_struct_va in player_refs, "player struct not referenced in player init")

    ctl_va = started_va + 12
    heap_size_va = heap_base_va + 8
    mgr20_va = mgr_struct_va + 0x20
    mgr4c_va = mgr_struct_va + 0x4C
    player_handler_va = player_struct_va + 8
    player_mgr20_va = player_struct_va + 0x10

    def phys(va):
        require(0x80000000 <= va < 0x80400000 and (va & 3) == 0, "phys va bounds")
        return va & 0x1FFFFFFF

    fn_macros = [
        ("SYNTH52_FN_INIT", init_va),
        ("SYNTH52_FN_RATE", rate_va),
        ("SYNTH52_FN_CORE", core_va),
        ("SYNTH52_FN_ALLOC", alloc_va),
        ("SYNTH52_FN_CLEAR", clear_va),
        ("SYNTH52_FN_LIST", list_va),
        ("SYNTH52_FN_MGR", mgr_va),
        ("SYNTH52_FN_DEEP", deep_va),
        ("SYNTH52_FN_REC3", rec3_va),
        ("SYNTH52_FN_REC6", rec6_va),
        ("SYNTH52_FN_REC7", rec7_va),
        ("SYNTH52_FN_ALT", alt_va),
        ("SYNTH52_FN_AF00", af00_va),
        ("SYNTH52_FN_A854", a854_va),
        ("SYNTH52_FN_B050", b050_va),
        ("SYNTH52_FN_A7CC", a7cc_va),
        ("SYNTH52_FN_BBA0", bba0_va),
        ("SYNTH52_FN_A8FC", a8fc_va),
        ("SYNTH52_FN_BFB4", bfb4_va),
        ("SYNTH52_FN_CB00", cb00_va),
        ("SYNTH52_FN_CC10", cc10_va),
        ("SYNTH52_FN_PLAYER", player_va),
        ("SYNTH52_FN_LINK", link_va),
        ("SYNTH52_FN_IRQ", irq_va),
        ("SYNTH52_FN_FINAL", final_va),
    ]
    require(len({va for _, va in fn_macros}) == 25, "duplicate synth function address")

    off_macros = [
        ("SYNTH52_OFF_READY", phys(ready_va)),
        ("SYNTH52_OFF_FINAL", phys(final_flag_va)),
        ("SYNTH52_OFF_STARTED", phys(started_va)),
        ("SYNTH52_OFF_CTL", phys(ctl_va)),
        ("SYNTH52_OFF_MGR_GLOBAL", phys(mgr_global_va)),
        ("SYNTH52_OFF_CLOCK", phys(clock_va)),
        ("SYNTH52_OFF_HEAP_BASE", phys(heap_base_va)),
        ("SYNTH52_OFF_HEAP_CURSOR", phys(heap_cursor_va)),
        ("SYNTH52_OFF_HEAP_SIZE", phys(heap_size_va)),
        ("SYNTH52_OFF_MGR_HEAD", phys(mgr_struct_va)),
        ("SYNTH52_OFF_MGR_RATE", phys(mgr20_va)),
        ("SYNTH52_OFF_MGR_SLOT", phys(mgr4c_va)),
        ("SYNTH52_OFF_PLAYER_NEXT", phys(player_struct_va)),
        ("SYNTH52_OFF_PLAYER_HANDLER", phys(player_handler_va)),
        ("SYNTH52_OFF_PLAYER_MGR20", phys(player_mgr20_va)),
    ]

    lines = [
        "// Generated locally from the verified user ROM and prepared headers; do not distribute.",
        "#pragma once",
    ]
    for macro, va in fn_macros:
        lines.append(f'#define {macro} "{addr_to_name[va]}"')
    for macro, off in off_macros:
        lines.append(f"#define {macro} 0x{off:06x}u")
    lines.append("")
    return "\n".join(lines).encode()
