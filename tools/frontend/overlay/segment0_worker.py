# Private candidate: isolated ROM-driven translator from the verified E5C4H worker prefix. Not distribution-cleared.
import os
import re
import glob
import struct

with open("cruisn.z64", "rb") as f:
    rom = f.read()

seg0_bin = rom[0x03D860:0x03E6F0]

def translate_mips_func(bin_data, base_vram, start_off, end_off, fn_name, call_names):
    words = [struct.unpack(">I", bin_data[i:i+4])[0] for i in range(start_off, end_off, 4)]
    n = len(words)
    labels = set()

    # Pass 1: collect branch targets
    for idx, w in enumerate(words):
        pc = base_vram + start_off + idx * 4
        op = (w >> 26) & 0x3F
        if op in (0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17) or (op == 0x01 and ((w >> 16) & 0x1F) in (0x00, 0x01, 0x02, 0x03, 0x10, 0x11)):
            imm = w & 0xFFFF
            if imm & 0x8000:
                imm -= 0x10000
            target = (pc + 4 + (imm << 2)) & 0xFFFFFFFF
            labels.add(target)

    def gpr_r(reg):
        return "0" if reg == 0 else f"ctx->r{reg}"

    def gpr_w(reg, expr):
        if reg == 0:
            return f"(void)({expr});"
        return f"ctx->r{reg} = (int32_t)({expr});"

    def fpr_get_f(reg):
        return f"ctx->f{reg & ~1}.fl"

    def fpr_get_d(reg):
        return f"ctx->f{reg & ~1}.d"

    def fpr_get_u32(reg):
        if reg & 1:
            return f"ctx->f_odd[({reg} - 1) * 2]"
        return f"ctx->f{reg}.u32l"

    def decode_non_branch(w, pc):
        if w == 0:
            return "// nop"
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
            if fn == 0x20 or fn == 0x21: return gpr_w(rd, f"ADD32({gpr_r(rs)}, {gpr_r(rt)})")
            if fn == 0x22 or fn == 0x23: return gpr_w(rd, f"SUB32({gpr_r(rs)}, {gpr_r(rt)})")
            if fn == 0x24: return gpr_w(rd, f"({gpr_r(rs)} & {gpr_r(rt)})")
            if fn == 0x25: return gpr_w(rd, f"({gpr_r(rs)} | {gpr_r(rt)})")
            if fn == 0x26: return gpr_w(rd, f"({gpr_r(rs)} ^ {gpr_r(rt)})")
            if fn == 0x27: return gpr_w(rd, f"~({gpr_r(rs)} | {gpr_r(rt)})")
            if fn == 0x2A: return gpr_w(rd, f"(SIGNED({gpr_r(rs)}) < SIGNED({gpr_r(rt)}) ? 1 : 0)")
            if fn == 0x2B: return gpr_w(rd, f"(U32({gpr_r(rs)}) < U32({gpr_r(rt)}) ? 1 : 0)")
        elif op == 0x08 or op == 0x09:
            return gpr_w(rt, f"ADD32({gpr_r(rs)}, {simm})")
        elif op == 0x0A:
            return gpr_w(rt, f"(SIGNED({gpr_r(rs)}) < {simm} ? 1 : 0)")
        elif op == 0x0B:
            return gpr_w(rt, f"(U32({gpr_r(rs)}) < U32({simm}) ? 1 : 0)")
        elif op == 0x0C:
            return gpr_w(rt, f"({gpr_r(rs)} & 0x{uimm:04X})")
        elif op == 0x0D:
            return gpr_w(rt, f"({gpr_r(rs)} | 0x{uimm:04X})")
        elif op == 0x0E:
            return gpr_w(rt, f"({gpr_r(rs)} ^ 0x{uimm:04X})")
        elif op == 0x0F:
            return gpr_w(rt, f"S32(0x{uimm:04X} << 16)")
        elif op == 0x20:
            return gpr_w(rt, f"MEM_B({simm}, {gpr_r(rs)})")
        elif op == 0x21:
            return gpr_w(rt, f"MEM_H({simm}, {gpr_r(rs)})")
        elif op == 0x23:
            return gpr_w(rt, f"MEM_W({simm}, {gpr_r(rs)})")
        elif op == 0x24:
            return gpr_w(rt, f"MEM_BU({simm}, {gpr_r(rs)})")
        elif op == 0x25:
            return gpr_w(rt, f"MEM_HU({simm}, {gpr_r(rs)})")
        elif op == 0x28:
            return f"MEM_B({simm}, {gpr_r(rs)}) = (int8_t){gpr_r(rt)};"
        elif op == 0x29:
            return f"MEM_H({simm}, {gpr_r(rs)}) = (int16_t){gpr_r(rt)};"
        elif op == 0x2B:
            return f"MEM_W({simm}, {gpr_r(rs)}) = (int32_t){gpr_r(rt)};"
        elif op == 0x31: # lwc1
            return f"{fpr_get_u32(rt)} = (uint32_t)MEM_W({simm}, {gpr_r(rs)});"
        elif op == 0x39: # swc1
            return f"MEM_W({simm}, {gpr_r(rs)}) = (int32_t){fpr_get_u32(rt)};"
        elif op == 0x35: # ldc1
            return f"ctx->f{rt & ~1}.u64 = LD({gpr_r(rs)}, {simm});"
        elif op == 0x3D: # sdc1
            return f"MEM_W({simm}, {gpr_r(rs)}) = (int32_t)ctx->f{rt & ~1}.u32h; MEM_W({simm + 4}, {gpr_r(rs)}) = (int32_t)ctx->f{rt & ~1}.u32l;"
        elif op == 0x11: # COP1
            fmt = rs
            ft = rt
            fs = rd
            fd = sh
            if fmt == 0x00: # mfc1
                return gpr_w(ft, fpr_get_u32(fs))
            if fmt == 0x04: # mtc1
                return f"{fpr_get_u32(fs)} = (uint32_t){gpr_r(ft)};"
            if fmt == 0x02: # cfc1
                return gpr_w(ft, "0")
            if fmt == 0x06: # ctc1
                return "// ctc1"
            if fmt == 0x10: # .s
                if fn == 0x00: return f"{fpr_get_f(fd)} = {fpr_get_f(fs)} + {fpr_get_f(ft)};"
                if fn == 0x01: return f"{fpr_get_f(fd)} = {fpr_get_f(fs)} - {fpr_get_f(ft)};"
                if fn == 0x02: return f"{fpr_get_f(fd)} = {fpr_get_f(fs)} * {fpr_get_f(ft)};"
                if fn == 0x03: return f"{fpr_get_f(fd)} = ({fpr_get_f(ft)} != 0.0f) ? ({fpr_get_f(fs)} / {fpr_get_f(ft)}) : 0.0f;"
                if fn == 0x21: return f"{fpr_get_d(fd)} = (double){fpr_get_f(fs)};"
                if fn == 0x24: return f"{fpr_get_u32(fd)} = (uint32_t)(int32_t){fpr_get_f(fs)};"
            if fmt == 0x11: # .d
                if fn == 0x00: return f"{fpr_get_d(fd)} = {fpr_get_d(fs)} + {fpr_get_d(ft)};"
                if fn == 0x01: return f"{fpr_get_d(fd)} = {fpr_get_d(fs)} - {fpr_get_d(ft)};"
                if fn == 0x02: return f"{fpr_get_d(fd)} = {fpr_get_d(fs)} * {fpr_get_d(ft)};"
                if fn == 0x03: return f"{fpr_get_d(fd)} = ({fpr_get_d(ft)} != 0.0) ? ({fpr_get_d(fs)} / {fpr_get_d(ft)}) : 0.0;"
                if fn == 0x20: return f"{fpr_get_f(fd)} = (float){fpr_get_d(fs)};"
                if fn == 0x24: return f"{fpr_get_u32(fd)} = (uint32_t)(int32_t){fpr_get_d(fs)};"
            if fmt == 0x14: # .w
                if fn == 0x20: return f"{fpr_get_f(fd)} = (float)(int32_t){fpr_get_u32(fs)};"
                if fn == 0x21: return f"{fpr_get_d(fd)} = (double)(int32_t){fpr_get_u32(fs)};"
        return f"// unhandled 0x{w:08X} at 0x{pc:08X}"

    out = [
        f"void {fn_name}(uint8_t* rdram, recomp_context* ctx) {{",
        f'    printf("[Seg0] Entering {fn_name}...\\n"); fflush(stdout);',
        "    int cond = 0;"
    ]

    idx = 0
    while idx < n:
        pc = base_vram + start_off + idx * 4
        if pc in labels:
            out.append(f"L_{pc:08X}:;")
        w = words[idx]
        op = (w >> 26) & 0x3F
        rs = (w >> 21) & 0x1F
        rt = (w >> 16) & 0x1F
        uimm = w & 0xFFFF
        simm = uimm - 0x10000 if (uimm & 0x8000) else uimm
        delay_w = words[idx + 1] if (idx + 1 < n) else 0
        delay_pc = pc + 4

        # JAL
        if op == 0x03:
            target = ((pc & 0xF0000000) | ((w & 0x03FFFFFF) << 2)) & 0xFFFFFFFF
            out.append(f"    {decode_non_branch(delay_w, delay_pc)}")
            callee = call_names.get(target, f"func_{target:08X}")
            call_names[target] = callee
            out.append(f"    {callee}(rdram, ctx);")
            idx += 2
            continue

        # JR
        if op == 0x00 and (w & 0x3F) == 0x08:
            out.append(f"    {decode_non_branch(delay_w, delay_pc)}")
            if rs == 31:
                out.append(f'    printf("[Seg0] Completed {fn_name}!\\n"); fflush(stdout);')
                out.append("    return;")
            else:
                out.append(f"    LOOKUP_FUNC({gpr_r(rs)})(rdram, ctx); return;")
            idx += 2
            continue

        # Standard branches: BEQ, BNE, BLEZ, BGTZ, REGIMM
        if op in (0x04, 0x05, 0x06, 0x07) or (op == 0x01 and rt in (0x00, 0x01)):
            target = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
            if op == 0x04 and rs == 0 and rt == 0:
                out.append(f"    {decode_non_branch(delay_w, delay_pc)}")
                out.append(f"    goto L_{target:08X};")
            else:
                if op == 0x04: c_expr = f"({gpr_r(rs)} == {gpr_r(rt)})"
                elif op == 0x05: c_expr = f"({gpr_r(rs)} != {gpr_r(rt)})"
                elif op == 0x06: c_expr = f"(SIGNED({gpr_r(rs)}) <= 0)"
                elif op == 0x07: c_expr = f"(SIGNED({gpr_r(rs)}) > 0)"
                elif op == 0x01 and rt == 0x00: c_expr = f"(SIGNED({gpr_r(rs)}) < 0)"
                else: c_expr = f"(SIGNED({gpr_r(rs)}) >= 0)"
                out.append(f"    cond = {c_expr};")
                out.append(f"    {decode_non_branch(delay_w, delay_pc)}")
                out.append(f"    if (cond) goto L_{target:08X};")
            idx += 2
            continue

        # Branch likely: BEQL (0x14), BNEL (0x15), BLEZL (0x16), BGTZL (0x17)
        if op in (0x14, 0x15, 0x16, 0x17):
            target = (pc + 4 + (simm << 2)) & 0xFFFFFFFF
            if op == 0x14: c_expr = f"({gpr_r(rs)} == {gpr_r(rt)})"
            elif op == 0x15: c_expr = f"({gpr_r(rs)} != {gpr_r(rt)})"
            elif op == 0x16: c_expr = f"(SIGNED({gpr_r(rs)}) <= 0)"
            else: c_expr = f"(SIGNED({gpr_r(rs)}) > 0)"
            out.append(f"    if ({c_expr}) {{ {decode_non_branch(delay_w, delay_pc)} goto L_{target:08X}; }}")
            idx += 2
            continue

        out.append(f"    {decode_non_branch(w, pc)}")
        idx += 1

    out.append("}")
    return "\n".join(out)

seg0_calls = {0x8002692C: "seg0_func_8002692C"}
seg0_f1 = translate_mips_func(seg0_bin, 0x80025C80, 0x000, 0xCAC, "seg0_func_80025C80", seg0_calls)
seg0_f2 = translate_mips_func(seg0_bin, 0x80025C80, 0xCAC, 0xE70, "seg0_func_8002692C", seg0_calls)
extracted_seg0_funcs = [seg0_f2, seg0_f1]
referenced_in_seg0 = set(v for k, v in seg0_calls.items() if k != 0x8002692C)
print(f"Directly translated seg0_func_80025C80 and seg0_func_8002692C ({len(referenced_in_seg0)} external calls)!")


with open("segment0-generated.c", "w") as _out:
    _out.write("\n\n".join(extracted_seg0_funcs)+"\n")
