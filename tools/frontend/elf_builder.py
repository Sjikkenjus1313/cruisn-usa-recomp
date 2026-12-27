# SPDX-License-Identifier: MIT
"""Pure-Python big-endian MIPS ELF32 builder for Cruis'n USA ROM segments.

Eliminates any dependency on mips-linux-gnu-as / mips-linux-gnu-ld so ROM
preparation runs identically on Windows and Linux.
"""
import struct

SEGS = [
    (".seg_low", 0x7F110, 0x1370, 0x80000480),
    (".seg_game", 0x5EA10, 0x20700, 0x80025C80),
    (".seg_boot", 0x1000, 0x3C860, 0x80100000),
]

SHT_NULL = 0
SHT_PROGBITS = 1
SHT_SYMTAB = 2
SHT_STRTAB = 3

SHF_ALLOC = 0x2
SHF_EXECINSTR = 0x4

STB_GLOBAL = 1
STT_FUNC = 2


def _align4(n):
    return (n + 3) & ~3


def build_mips_elf(rom_bytes):
    """Build a big-endian ELF32 executable containing the 3 ROM code segments."""
    # Section order:
    # 0: NULL
    # 1: .seg_low
    # 2: .seg_game
    # 3: .seg_boot
    # 4: .symtab
    # 5: .strtab
    # 6: .shstrtab
    shstr_parts = [b"\x00"]
    shstr_off = {}

    def add_shstr(name):
        if name not in shstr_off:
            shstr_off[name] = sum(len(x) for x in shstr_parts)
            shstr_parts.append(name.encode("ascii") + b"\x00")
        return shstr_off[name]

    str_parts = [b"\x00"]
    str_off = {}

    def add_str(name):
        if name not in str_off:
            str_off[name] = sum(len(x) for x in str_parts)
            str_parts.append(name.encode("ascii") + b"\x00")
        return str_off[name]

    for sec_name, _, _, _ in SEGS:
        add_shstr(sec_name)
        add_str(sec_name[1:] + "_start")
    for meta in (".symtab", ".strtab", ".shstrtab"):
        add_shstr(meta)

    strtab_bytes = b"".join(str_parts)
    shstrtab_bytes = b"".join(shstr_parts)

    # Build .symtab: entry 0 = STN_UNDEF, entries 1..3 = global STT_FUNC matching ld symbol order
    sym_entries = [struct.pack(">IIIBBH", 0, 0, 0, 0, 0, 0)]
    for idx, (sec_name, _, size, vram) in reversed(list(enumerate(SEGS, start=1))):
        sym_name = sec_name[1:] + "_start"
        st_info = (STB_GLOBAL << 4) | STT_FUNC
        sym_entries.append(struct.pack(">IIIBBH", str_off[sym_name], vram, size, st_info, 0, idx))
    symtab_bytes = b"".join(sym_entries)

    # Layout file: ELF header (52 bytes) + 3 PT_LOAD program headers (96 bytes) + sections + section headers
    ehdr_size = 52
    phoff = ehdr_size
    phentsize = 32
    phnum = len(SEGS)
    cursor = ehdr_size + phnum * phentsize
    body = bytearray()

    sec_offsets = {}
    for sec_name, rom_off, size, _ in SEGS:
        pad = _align4(cursor) - cursor
        body.extend(b"\x00" * pad)
        cursor += pad
        sec_offsets[sec_name] = cursor
        chunk = rom_bytes[rom_off:rom_off + size]
        if len(chunk) != size:
            raise ValueError(f"ROM too short for {sec_name}")
        body.extend(chunk)
        cursor += size

    # .symtab
    pad = _align4(cursor) - cursor
    body.extend(b"\x00" * pad)
    cursor += pad
    symtab_off = cursor
    body.extend(symtab_bytes)
    cursor += len(symtab_bytes)

    # .strtab
    strtab_off = cursor
    body.extend(strtab_bytes)
    cursor += len(strtab_bytes)

    # .shstrtab
    shstrtab_off = cursor
    body.extend(shstrtab_bytes)
    cursor += len(shstrtab_bytes)

    # Section header table (aligned to 4)
    pad = _align4(cursor) - cursor
    body.extend(b"\x00" * pad)
    cursor += pad
    shoff = cursor

    shdrs = []
    # 0: NULL
    shdrs.append(struct.pack(">10I", 0, SHT_NULL, 0, 0, 0, 0, 0, 0, 0, 0))
    # 1..3: PROGBITS segments
    for sec_name, _, size, vram in SEGS:
        shdrs.append(struct.pack(
            ">10I",
            shstr_off[sec_name],
            SHT_PROGBITS,
            SHF_ALLOC | SHF_EXECINSTR,
            vram,
            sec_offsets[sec_name],
            size,
            0,
            0,
            4,
            0,
        ))
    # 4: .symtab (sh_link=5 [.strtab], sh_info=1 [first global symbol], sh_entsize=16)
    shdrs.append(struct.pack(
        ">10I",
        shstr_off[".symtab"],
        SHT_SYMTAB,
        0,
        0,
        symtab_off,
        len(symtab_bytes),
        5,
        1,
        4,
        16,
    ))
    # 5: .strtab
    shdrs.append(struct.pack(
        ">10I",
        shstr_off[".strtab"],
        SHT_STRTAB,
        0,
        0,
        strtab_off,
        len(strtab_bytes),
        0,
        0,
        1,
        0,
    ))
    # 6: .shstrtab
    shdrs.append(struct.pack(
        ">10I",
        shstr_off[".shstrtab"],
        SHT_STRTAB,
        0,
        0,
        shstrtab_off,
        len(shstrtab_bytes),
        0,
        0,
        1,
        0,
    ))

    # Program headers: one PT_LOAD per ROM code segment
    phdrs = []
    for sec_name, _, size, vram in SEGS:
        phdrs.append(struct.pack(
            ">8I",
            1,                       # p_type = PT_LOAD
            sec_offsets[sec_name],   # p_offset
            vram,                    # p_vaddr
            vram,                    # p_paddr
            size,                    # p_filesz
            size,                    # p_memsz
            5,                       # p_flags = PF_R | PF_X
            4,                       # p_align
        ))

    # ELF32 big-endian header: ET_EXEC(2), EM_MIPS(8), EV_CURRENT(1), entry=0x80100000
    e_ident = b"\x7fELF\x01\x02\x01" + b"\x00" * 9
    ehdr = e_ident + struct.pack(
        ">HHIIIIIHHHHHH",
        2,          # e_type = ET_EXEC
        8,          # e_machine = EM_MIPS
        1,          # e_version = EV_CURRENT
        0x80100000, # e_entry
        phoff,      # e_phoff
        shoff,      # e_shoff
        0x20001001, # e_flags (MIPS III / O32 / noreorder)
        52,         # e_ehsize
        phentsize,  # e_phentsize
        phnum,      # e_phnum
        40,         # e_shentsize
        len(shdrs), # e_shnum
        6,          # e_shstrndx (.shstrtab)
    )

    return ehdr + b"".join(phdrs) + bytes(body) + b"".join(shdrs)
