# Private candidate: isolated ROM-driven translator from the verified E5C4H worker prefix. Not distribution-cleared.
import glob
import re
import struct

with open("cruisn.z64", "rb") as f:
    rom = f.read()

seg2 = rom[0x03E6F0:0x05EA10]
seg2_base = 0x80025C80
seg2_code_end = 0x1C910  # 0x80042590

seg1 = rom[0x001000:0x03D860]
seg1_base = 0x80100000

# 1. Read the 65-entry jump table at 0x800455F4 in Segment 2 (for jr $t0 at 0x80027A60)
jtbl_off = 0x800455F4 - seg2_base
jtbl_targets = []
for i in range(65):
    t = struct.unpack(">I", seg2[jtbl_off + i*4 : jtbl_off + (i+1)*4])[0]
    jtbl_targets.append(t)
print(f"[Seg2] Jump table at 0x800455F4 has {len(jtbl_targets)} targets (0x{min(jtbl_targets):08X}..0x{max(jtbl_targets):08X})")

# 2. Discover all function entry points in Segment 2 (0x80025C80..0x80042590)
known_starts = set([0x80025C80, 0x8002F600, 0x8002F7DC])

# Collect JAL targets inside Segment 2
for off in range(0, seg2_code_end, 4):
    w = struct.unpack(">I", seg2[off:off+4])[0]
    if (w >> 26) == 3:
        t = 0x80000000 | ((w & 0x03FFFFFF) << 2)
        if seg2_base <= t < seg2_base + seg2_code_end:
            known_starts.add(t)

# Walk instructions tracking max_branch_target to find every function end (jr $ra + delay slot)
func_ranges = []
cur_start = seg2_base
max_br = seg2_base
off = 0
while off < seg2_code_end:
    pc = seg2_base + off
    if pc > cur_start and pc in known_starts and pc >= max_br:
        func_ranges.append((cur_start, pc))
        cur_start = pc
        max_br = pc

    w = struct.unpack(">I", seg2[off:off+4])[0]
    op = (w >> 26) & 0x3F
    rs = (w >> 21) & 0x1F
    rt = (w >> 16) & 0x1F
    fn = w & 0x3F
    uimm = w & 0xFFFF
    simm = uimm - 0x10000 if (uimm & 0x8000) else uimm

    # Track internal branches
    if op in (4, 5, 6, 7, 20, 21, 22, 23) or (op == 1 and rt in (0, 1, 2, 3)) or (op == 0x11 and rs == 8):
        target = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
        if seg2_base <= target < seg2_base + seg2_code_end and target > max_br:
            max_br = target
    elif op == 2: # j
        target = 0x80000000 | ((w & 0x03FFFFFF) << 2)
        if cur_start <= target < cur_start + 0x2000 and target > max_br:
            max_br = target
    elif pc == 0x80027A60: # switch jump table
        for t in jtbl_targets:
            if t > max_br:
                max_br = t

    # Check jr $ra
    if w == 0x03E00008 and (pc + 8) > max_br:
        end_off = off + 8
        # Skip trailing nop padding between functions
        while end_off < seg2_code_end and struct.unpack(">I", seg2[end_off:end_off+4])[0] == 0:
            if (seg2_base + end_off) in known_starts:
                break
            end_off += 4
        func_ranges.append((cur_start, seg2_base + end_off))
        off = end_off
        cur_start = seg2_base + off
        max_br = cur_start
        continue

    off += 4

if cur_start < seg2_base + seg2_code_end:
    func_ranges.append((cur_start, seg2_base + seg2_code_end))

# Also ensure every known_start is a function entry point (if a JAL target was inside a range, split it or add entry label)
all_seg2_entries = set(s for s, e in func_ranges) | known_starts
print(f"[Seg2] Partitioned into {len(func_ranges)} contiguous function blocks ({len(all_seg2_entries)} entry points)")

# Check existing defined functions in recomp_out/functions/funcs_*.c and missing_stubs.c
defined_global_funcs = set()
for fn in sorted(glob.glob("recomp_out/functions/*.c")):
    if fn.endswith("funcs_20.c"):
        continue
    with open(fn, "r") as f:
        txt = f.read()
    for m in re.finditer(r"void\s+((?:func_|static_)[A-Za-z0-9_]+)\s*\(", txt):
        defined_global_funcs.add(m.group(1))

unhandled_ops = []

def translate_range(bin_data, base_vram, start_vram, end_vram, fn_name, is_seg2=True):
    start_off = start_vram - base_vram
    end_off = end_vram - base_vram
    words = [struct.unpack(">I", bin_data[i:i+4])[0] for i in range(start_off, end_off, 4)]
    n = len(words)
    labels = set()

    if is_seg2 and start_vram <= 0x80027A60 < end_vram:
        labels.update(jtbl_targets)

    for idx, w in enumerate(words):
        pc = start_vram + idx * 4
        op = (w >> 26) & 0x3F
        rs = (w >> 21) & 0x1F
        rt = (w >> 16) & 0x1F
        if op in (4,5,6,7,20,21,22,23) or (op == 1 and rt in (0,1,2,3,16,17,18,19)) or (op == 0x11 and rs == 8):
            imm = w & 0xFFFF
            if imm & 0x8000: imm -= 0x10000
            labels.add((pc + 4 + (imm << 2)) & 0xFFFFFFFF)
        elif op == 2:
            t = 0x80000000 | ((w & 0x03FFFFFF) << 2)
            if start_vram <= t < end_vram:
                labels.add(t)

    def gpr_r(r): return "0" if r == 0 else f"ctx->r{r}"
    def gpr_w(r, e): return f"(void)({e});" if r == 0 else f"ctx->r{r} = (int32_t)({e});"
    def gpr_r64(r): return "0ULL" if r == 0 else f"((uint64_t)(int64_t)ctx->r{r})"
    def fpr_f(r): return f"ctx->f{r & ~1}.fl"
    def fpr_d(r): return f"ctx->f{r & ~1}.d"
    def fpr_u32(r): return f"ctx->f_odd[({r} - 1) * 2]" if (r & 1) else f"ctx->f{r}.u32l"

    def call_target_str(t):
        if is_seg2 and (seg2_base <= t < seg2_base + seg2_code_end):
            if t in set(s for s, _ in func_ranges):
                return f"seg2_func_{t:08X}(rdram, ctx);"
            return f"LOOKUP_FUNC(0x{t:08X}u)(rdram, ctx);"
        fname = f"func_{t:08X}"
        return f"{fname}(rdram, ctx);"

    def decode_inst(w, pc):
        if w == 0: return "// nop"
        op = (w >> 26) & 0x3F
        rs = (w >> 21) & 0x1F
        rt = (w >> 16) & 0x1F
        rd = (w >> 11) & 0x1F
        sh = (w >> 6) & 0x1F
        fn = w & 0x3F
        uimm = w & 0xFFFF
        simm = uimm - 0x10000 if (uimm & 0x8000) else uimm

        if op == 0x00:
            if fn == 0x00: return gpr_w(rd, f"S32({gpr_r(rt)} << {sh})")
            if fn == 0x02: return gpr_w(rd, f"S32(U32({gpr_r(rt)}) >> {sh})")
            if fn == 0x03: return gpr_w(rd, f"S32(S32({gpr_r(rt)}) >> {sh})")
            if fn == 0x04: return gpr_w(rd, f"S32({gpr_r(rt)} << ({gpr_r(rs)} & 0x1F))")
            if fn == 0x06: return gpr_w(rd, f"S32(U32({gpr_r(rt)}) >> ({gpr_r(rs)} & 0x1F))")
            if fn == 0x07: return gpr_w(rd, f"S32(S32({gpr_r(rt)}) >> ({gpr_r(rs)} & 0x1F))")
            if fn == 0x0C: return "// syscall"
            if fn == 0x0D: return f"do_break(0x{pc:08X}u);"
            if fn == 0x10: return gpr_w(rd, "hi")
            if fn == 0x11: return f"hi = (uint64_t)(int64_t){gpr_r(rs)};"
            if fn == 0x12: return gpr_w(rd, "lo")
            if fn == 0x13: return f"lo = (uint64_t)(int64_t){gpr_r(rs)};"
            if fn == 0x14: return gpr_w(rd, f"({gpr_r64(rt)} << ({gpr_r(rs)} & 0x3F))")
            if fn == 0x16: return gpr_w(rd, f"({gpr_r64(rt)} >> ({gpr_r(rs)} & 0x3F))")
            if fn == 0x17: return gpr_w(rd, f"((int64_t){gpr_r64(rt)} >> ({gpr_r(rs)} & 0x3F))")
            if fn == 0x18: return f"{{ int64_t p = (int64_t)SIGNED({gpr_r(rs)}) * (int64_t)SIGNED({gpr_r(rt)}); lo = (uint64_t)(int64_t)(int32_t)p; hi = (uint64_t)(int64_t)(int32_t)(p >> 32); }}"
            if fn == 0x19: return f"{{ uint64_t p = (uint64_t)U32({gpr_r(rs)}) * (uint64_t)U32({gpr_r(rt)}); lo = (uint64_t)(int64_t)(int32_t)p; hi = (uint64_t)(int64_t)(int32_t)(p >> 32); }}"
            if fn == 0x1A: return f"if ({gpr_r(rt)} != 0) {{ lo = (uint64_t)(int64_t)(SIGNED({gpr_r(rs)}) / SIGNED({gpr_r(rt)})); hi = (uint64_t)(int64_t)(SIGNED({gpr_r(rs)}) % SIGNED({gpr_r(rt)})); }}"
            if fn == 0x1B: return f"if ({gpr_r(rt)} != 0) {{ lo = (uint64_t)(int64_t)(U32({gpr_r(rs)}) / U32({gpr_r(rt)})); hi = (uint64_t)(int64_t)(U32({gpr_r(rs)}) % U32({gpr_r(rt)})); }}"
            if fn == 0x1C: return f"{{ int64_t p = (int64_t)SIGNED({gpr_r(rs)}) * (int64_t)SIGNED({gpr_r(rt)}); lo = (uint64_t)p; }}"
            if fn == 0x1D: return f"{{ uint64_t p = (uint64_t)U32({gpr_r(rs)}) * (uint64_t)U32({gpr_r(rt)}); lo = p; }}"
            if fn == 0x1E: return f"if ({gpr_r(rt)} != 0) {{ lo = (uint64_t)((int64_t)SIGNED({gpr_r(rs)}) / (int64_t)SIGNED({gpr_r(rt)})); hi = (uint64_t)((int64_t)SIGNED({gpr_r(rs)}) % (int64_t)SIGNED({gpr_r(rt)})); }}"
            if fn == 0x1F: return f"if ({gpr_r(rt)} != 0) {{ lo = (uint64_t)U32({gpr_r(rs)}) / (uint64_t)U32({gpr_r(rt)}); hi = (uint64_t)U32({gpr_r(rs)}) % (uint64_t)U32({gpr_r(rt)}); }}"
            if fn in (0x20, 0x21, 0x2C, 0x2D): return gpr_w(rd, f"ADD32({gpr_r(rs)}, {gpr_r(rt)})")
            if fn in (0x22, 0x23, 0x2E, 0x2F): return gpr_w(rd, f"SUB32({gpr_r(rs)}, {gpr_r(rt)})")
            if fn == 0x24: return gpr_w(rd, f"({gpr_r(rs)} & {gpr_r(rt)})")
            if fn == 0x25: return gpr_w(rd, f"({gpr_r(rs)} | {gpr_r(rt)})")
            if fn == 0x26: return gpr_w(rd, f"({gpr_r(rs)} ^ {gpr_r(rt)})")
            if fn == 0x27: return gpr_w(rd, f"~({gpr_r(rs)} | {gpr_r(rt)})")
            if fn == 0x2A: return gpr_w(rd, f"(SIGNED({gpr_r(rs)}) < SIGNED({gpr_r(rt)}) ? 1 : 0)")
            if fn == 0x2B: return gpr_w(rd, f"(U32({gpr_r(rs)}) < U32({gpr_r(rt)}) ? 1 : 0)")
            if fn == 0x38: return gpr_w(rd, f"({gpr_r64(rt)} << {sh})")
            if fn == 0x3A: return gpr_w(rd, f"({gpr_r64(rt)} >> {sh})")
            if fn == 0x3B: return gpr_w(rd, f"((int64_t){gpr_r64(rt)} >> {sh})")
            if fn == 0x3C: return gpr_w(rd, f"({gpr_r64(rt)} << ({sh} + 32))")
            if fn == 0x3E: return gpr_w(rd, f"({gpr_r64(rt)} >> ({sh} + 32))")
            if fn == 0x3F: return gpr_w(rd, f"((int64_t){gpr_r64(rt)} >> ({sh} + 32))")
        elif op in (0x08, 0x09, 0x18, 0x19): return gpr_w(rt, f"ADD32({gpr_r(rs)}, {simm})")
        elif op == 0x0A: return gpr_w(rt, f"(SIGNED({gpr_r(rs)}) < {simm} ? 1 : 0)")
        elif op == 0x0B: return gpr_w(rt, f"(U32({gpr_r(rs)}) < U32({simm}) ? 1 : 0)")
        elif op == 0x0C: return gpr_w(rt, f"({gpr_r(rs)} & 0x{uimm:04X})")
        elif op == 0x0D: return gpr_w(rt, f"({gpr_r(rs)} | 0x{uimm:04X})")
        elif op == 0x0E: return gpr_w(rt, f"({gpr_r(rs)} ^ 0x{uimm:04X})")
        elif op == 0x0F: return gpr_w(rt, f"S32(0x{uimm:04X} << 16)")
        elif op == 0x20: return gpr_w(rt, f"MEM_B({simm}, {gpr_r(rs)})")
        elif op == 0x21: return gpr_w(rt, f"MEM_H({simm}, {gpr_r(rs)})")
        elif op == 0x22: return gpr_w(rt, f"lwl(rdram, {gpr_r(rt)}, {simm}, {gpr_r(rs)})")
        elif op == 0x23 or op == 0x27: return gpr_w(rt, f"MEM_W({simm}, {gpr_r(rs)})")
        elif op == 0x24: return gpr_w(rt, f"MEM_BU({simm}, {gpr_r(rs)})")
        elif op == 0x25: return gpr_w(rt, f"MEM_HU({simm}, {gpr_r(rs)})")
        elif op == 0x26: return gpr_w(rt, f"lwr(rdram, {gpr_r(rt)}, {simm}, {gpr_r(rs)})")
        elif op == 0x28: return f"MEM_B({simm}, {gpr_r(rs)}) = (int8_t){gpr_r(rt)};"
        elif op == 0x29: return f"MEM_H({simm}, {gpr_r(rs)}) = (int16_t){gpr_r(rt)};"
        elif op == 0x2A: return f"swl(rdram, {simm}, {gpr_r(rs)}, {gpr_r(rt)});"
        elif op == 0x2B: return f"MEM_W({simm}, {gpr_r(rs)}) = (int32_t){gpr_r(rt)};"
        elif op == 0x2E: return f"swr(rdram, {simm}, {gpr_r(rs)}, {gpr_r(rt)});"
        elif op == 0x2F: return "// cache"
        elif op == 0x31: return f"{fpr_u32(rt)} = (uint32_t)MEM_W({simm}, {gpr_r(rs)});"
        elif op == 0x35: return f"ctx->f{rt & ~1}.u64 = LD({gpr_r(rs)}, {simm});"
        elif op == 0x37: return gpr_w(rt, f"MEM_W({simm + 4}, {gpr_r(rs)})")
        elif op == 0x39: return f"MEM_W({simm}, {gpr_r(rs)}) = (int32_t){fpr_u32(rt)};"
        elif op == 0x3D: return f"SD(ctx->f{rt & ~1}.u64, {simm}, {gpr_r(rs)});"
        elif op == 0x3F: return f"MEM_W({simm}, {gpr_r(rs)}) = 0; MEM_W({simm + 4}, {gpr_r(rs)}) = (int32_t){gpr_r(rt)};"
        elif op == 0x11:
            fmt, ft, fs, fd = rs, rt, rd, sh
            if fmt == 0x00: return gpr_w(ft, fpr_u32(fs))
            if fmt == 0x01: return gpr_w(ft, f"ctx->f{fs & ~1}.u64")
            if fmt == 0x02: return gpr_w(ft, "0")
            if fmt == 0x04: return f"{fpr_u32(fs)} = (uint32_t){gpr_r(ft)};"
            if fmt == 0x05: return f"ctx->f{fs & ~1}.u64 = (uint64_t)(int64_t){gpr_r(ft)};"
            if fmt == 0x06: return "// ctc1"
            if fmt == 0x10:
                if fn == 0x00: return f"{fpr_f(fd)} = {fpr_f(fs)} + {fpr_f(ft)};"
                if fn == 0x01: return f"{fpr_f(fd)} = {fpr_f(fs)} - {fpr_f(ft)};"
                if fn == 0x02: return f"{fpr_f(fd)} = {fpr_f(fs)} * {fpr_f(ft)};"
                if fn == 0x03: return f"{fpr_f(fd)} = ({fpr_f(ft)} != 0.0f) ? ({fpr_f(fs)} / {fpr_f(ft)}) : 0.0f;"
                if fn == 0x04: return f"{fpr_f(fd)} = sqrtf(fabsf({fpr_f(fs)}));"
                if fn == 0x05: return f"{fpr_f(fd)} = fabsf({fpr_f(fs)});"
                if fn == 0x06: return f"{fpr_f(fd)} = {fpr_f(fs)};"
                if fn == 0x07: return f"{fpr_f(fd)} = -{fpr_f(fs)};"
                if fn in (0x0C, 0x0D, 0x0E, 0x0F, 0x24): return f"{fpr_u32(fd)} = (uint32_t)(int32_t){fpr_f(fs)};"
                if fn == 0x21: return f"{fpr_d(fd)} = (double){fpr_f(fs)};"
                if 0x30 <= fn <= 0x3F:
                    if (fn & 7) in (2, 3): return f"c1cs = ({fpr_f(fs)} == {fpr_f(ft)});"
                    if (fn & 7) in (4, 5): return f"c1cs = ({fpr_f(fs)} < {fpr_f(ft)});"
                    if (fn & 7) in (6, 7): return f"c1cs = ({fpr_f(fs)} <= {fpr_f(ft)});"
                    return "c1cs = 0;"
            if fmt == 0x11:
                if fn == 0x00: return f"{fpr_d(fd)} = {fpr_d(fs)} + {fpr_d(ft)};"
                if fn == 0x01: return f"{fpr_d(fd)} = {fpr_d(fs)} - {fpr_d(ft)};"
                if fn == 0x02: return f"{fpr_d(fd)} = {fpr_d(fs)} * {fpr_d(ft)};"
                if fn == 0x03: return f"{fpr_d(fd)} = ({fpr_d(ft)} != 0.0) ? ({fpr_d(fs)} / {fpr_d(ft)}) : 0.0;"
                if fn == 0x04: return f"{fpr_d(fd)} = sqrt(fabs({fpr_d(fs)}));"
                if fn == 0x05: return f"{fpr_d(fd)} = fabs({fpr_d(fs)});"
                if fn == 0x06: return f"{fpr_d(fd)} = {fpr_d(fs)};"
                if fn == 0x07: return f"{fpr_d(fd)} = -{fpr_d(fs)};"
                if fn in (0x0C, 0x0D, 0x0E, 0x0F, 0x24): return f"{fpr_u32(fd)} = (uint32_t)(int32_t){fpr_d(fs)};"
                if fn == 0x20: return f"{fpr_f(fd)} = (float){fpr_d(fs)};"
                if 0x30 <= fn <= 0x3F:
                    if (fn & 7) in (2, 3): return f"c1cs = ({fpr_d(fs)} == {fpr_d(ft)});"
                    if (fn & 7) in (4, 5): return f"c1cs = ({fpr_d(fs)} < {fpr_d(ft)});"
                    if (fn & 7) in (6, 7): return f"c1cs = ({fpr_d(fs)} <= {fpr_d(ft)});"
                    return "c1cs = 0;"
            if fmt in (0x14, 0x15):
                if fn == 0x20: return f"{fpr_f(fd)} = (float)(int32_t){fpr_u32(fs)};"
                if fn == 0x21: return f"{fpr_d(fd)} = (double)(int32_t){fpr_u32(fs)};"

        unhandled_ops.append((pc, w))
        return f"// unhandled 0x{w:08X} at 0x{pc:08X}"

    out = [
        f"RECOMP_FUNC void {fn_name}(uint8_t* rdram, recomp_context* ctx) {{",
        "    uint64_t hi = 0, lo = 0;",
        "    int c1cs = 0, cond = 0;"
    ]
    if start_vram == 0x8002F600 and is_seg2:
        out.append('    printf("[Seg2] Entering Race Engine Init seg2_func_8002F600!\\n"); fflush(stdout);')
    elif start_vram == 0x8002F7DC and is_seg2:
        out.append('    { static int _rc = 0; if (_rc++ < 5) { printf("[Seg2] Race Engine Frame Tick seg2_func_8002F7DC (tick=%d)!\\n", _rc); fflush(stdout); } }')

    idx = 0
    while idx < n:
        pc = start_vram + idx * 4
        if pc in labels:
            out.append(f"L_{pc:08X}:;")
        w = words[idx]
        op = (w >> 26) & 0x3F
        rs = (w >> 21) & 0x1F
        rt = (w >> 16) & 0x1F
        rd = (w >> 11) & 0x1F
        fn = w & 0x3F
        uimm = w & 0xFFFF
        simm = uimm - 0x10000 if (uimm & 0x8000) else uimm
        delay_w = words[idx + 1] if (idx + 1 < n) else 0
        delay_pc = pc + 4

        # J (0x02)
        if op == 0x02:
            target = 0x80000000 | ((w & 0x03FFFFFF) << 2)
            out.append(f"    {decode_inst(delay_w, delay_pc)}")
            if start_vram <= target < end_vram:
                out.append(f"    goto L_{target:08X};")
            else:
                out.append(f"    {call_target_str(target)} return;")
            idx += 2
            continue

        # JAL (0x03)
        if op == 0x03:
            target = 0x80000000 | ((w & 0x03FFFFFF) << 2)
            out.append(f"    {decode_inst(delay_w, delay_pc)}")
            out.append(f"    {call_target_str(target)}")
            idx += 2
            continue

        # JR (0x00, fn=0x08)
        if op == 0x00 and fn == 0x08:
            out.append(f"    {decode_inst(delay_w, delay_pc)}")
            if rs == 31:
                out.append("    return;")
            elif pc == 0x80027A60 and is_seg2:
                out.append(f"    switch ((uint32_t){gpr_r(rs)}) {{")
                for jt in sorted(set(jtbl_targets)):
                    out.append(f"        case 0x{jt:08X}u: goto L_{jt:08X};")
                out.append("        default: break;")
                out.append("    }")
            else:
                out.append(f"    LOOKUP_FUNC({gpr_r(rs)})(rdram, ctx); return;")
            idx += 2
            continue

        # JALR (0x00, fn=0x09)
        if op == 0x00 and fn == 0x09:
            out.append(f"    uint32_t target_{idx} = (uint32_t){gpr_r(rs)};")
            out.append(f"    {decode_inst(delay_w, delay_pc)}")
            out.append(f"    LOOKUP_FUNC(target_{idx})(rdram, ctx);")
            idx += 2
            continue

        # Standard branches & REGIMM & BC1
        if op in (4,5,6,7) or (op == 1 and rt in (0,1,16,17)) or (op == 0x11 and rs == 8 and rt in (0,1)):
            target = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
            if op == 4 and rs == 0 and rt == 0:
                out.append(f"    {decode_inst(delay_w, delay_pc)}")
                out.append(f"    goto L_{target:08X};")
            elif op == 1 and rt == 17 and rs == 0: # BAL
                out.append(f"    {decode_inst(delay_w, delay_pc)}")
                if start_vram <= target < end_vram:
                    out.append(f"    goto L_{target:08X};")
                else:
                    out.append(f"    {call_target_str(target)}")
            else:
                if op == 4: c_e = f"({gpr_r(rs)} == {gpr_r(rt)})"
                elif op == 5: c_e = f"({gpr_r(rs)} != {gpr_r(rt)})"
                elif op == 6: c_e = f"(SIGNED({gpr_r(rs)}) <= 0)"
                elif op == 7: c_e = f"(SIGNED({gpr_r(rs)}) > 0)"
                elif op == 1 and rt in (0, 16): c_e = f"(SIGNED({gpr_r(rs)}) < 0)"
                elif op == 1 and rt in (1, 17): c_e = f"(SIGNED({gpr_r(rs)}) >= 0)"
                elif op == 0x11 and rt == 0: c_e = "(!c1cs)"
                else: c_e = "(c1cs)"
                out.append(f"    cond = {c_e};")
                out.append(f"    {decode_inst(delay_w, delay_pc)}")
                out.append(f"    if (cond) goto L_{target:08X};")
            idx += 2
            continue

        # Branch likely: BEQL(20), BNEL(21), BLEZL(22), BGTZL(23), REGIMM likely(2,3,18,19), BC1FL/BC1TL(2,3)
        if op in (20,21,22,23) or (op == 1 and rt in (2,3,18,19)) or (op == 0x11 and rs == 8 and rt in (2,3)):
            target = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
            if op == 20: c_e = f"({gpr_r(rs)} == {gpr_r(rt)})"
            elif op == 21: c_e = f"({gpr_r(rs)} != {gpr_r(rt)})"
            elif op == 22: c_e = f"(SIGNED({gpr_r(rs)}) <= 0)"
            elif op == 23: c_e = f"(SIGNED({gpr_r(rs)}) > 0)"
            elif op == 1 and rt in (2, 18): c_e = f"(SIGNED({gpr_r(rs)}) < 0)"
            elif op == 1 and rt in (3, 19): c_e = f"(SIGNED({gpr_r(rs)}) >= 0)"
            elif op == 0x11 and rt == 2: c_e = "(!c1cs)"
            else: c_e = "(c1cs)"
            out.append(f"    if ({c_e}) {{")
            out.append(f"        {decode_inst(delay_w, delay_pc)}")
            out.append(f"        goto L_{target:08X};")
            out.append("    }")
            idx += 2
            continue

        out.append(f"    {decode_inst(w, pc)}")
        idx += 1

    out.append("}")
    return "\n".join(out)

# Translate the 5 missing Segment 1 helper functions first
missing_seg1_addrs = [0x80101A3C, 0x8011D120, 0x8011EEA0, 0x8011EF10, 0x8011F3E0]
seg1_translated = []
for s_addr in missing_seg1_addrs:
    fname = f"func_{s_addr:08X}"
    if fname in defined_global_funcs:
        continue
    # Find jr $ra in seg1
    s_off = s_addr - seg1_base
    max_b = s_addr
    e_off = s_off + 4
    while e_off < len(seg1):
        pc = seg1_base + e_off - 4
        w = struct.unpack(">I", seg1[e_off-4:e_off])[0]
        op = (w >> 26) & 0x3F
        if op in (4,5,6,7,20,21,22,23) or op == 1:
            imm = w & 0xFFFF
            if imm & 0x8000: imm -= 0x10000
            t = (pc + 4 + (imm << 2)) & 0xFFFFFFFF
            if s_addr <= t < s_addr + 0x1000 and t > max_b:
                max_b = t
        if w == 0x03E00008 and (pc + 8) > max_b:
            e_off += 4
            break
        e_off += 4
    seg1_translated.append(translate_range(seg1, seg1_base, s_addr, seg1_base + e_off, fname, is_seg2=False))
    print(f"[Seg1] Translated missing helper {fname} (0x{s_addr:08X}..0x{seg1_base+e_off:08X})")

# Translate all Segment 2 functions
seg2_translated = []
seg2_decls = []
for s_vram, e_vram in func_ranges:
    fname = f"seg2_func_{s_vram:08X}"
    seg2_decls.append(f"RECOMP_FUNC void {fname}(uint8_t* rdram, recomp_context* ctx);")
    seg2_translated.append(translate_range(seg2, seg2_base, s_vram, e_vram, fname, is_seg2=True))

assert len(unhandled_ops) == 0, f"Unhandled opcodes found: {unhandled_ops[:10]}"
print(f"[Seg2] Successfully translated all {len(seg2_translated)} Segment 2 functions with 0 unhandled opcodes!")


with open("segment2-generated.c", "w") as _out:
    _out.write("\n\n".join(seg1_translated+seg2_translated)+"\n")
with open("segment2-ranges.json", "w") as _out:
    import json
    json.dump({"ranges":func_ranges,"helpers":missing_seg1_addrs,"unhandled_opcodes":len(unhandled_ops)},_out,indent=2)
