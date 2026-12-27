# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate a bounded access check. The span policy is specific to the legacy host."""
import struct
def memory(image,vals,prepared,base):
 def require(ok):
  if not ok:raise ValueError('memory policy')
 a,b,c,d=struct.unpack_from('>4I',image,4096)
 require([x>>16 for x in (a,b,c,d)]==[0x3c08,0x3c09,0x2508,0x3529])
 bss=((a&65535)<<16)+struct.unpack('>h',struct.pack('>H',c&65535))[0]
 length=((b&65535)<<16)+(d&65535)
 # Preserve host windows as compatibility policy, never authorize the full BSS.
 stack_size=2304
 window_end=65536
 window_size=11520
 start=vals[45]
 require(vals[46]==bss and start< bss <start+stack_size<=start+window_end-window_size)
 require(start+window_end-window_size<=vals[48]<=vals[51]<start+window_end<=bss+length)
 # E9review28 leaves 6496 bytes at the end of guest RAM.
 limit=vals[0]+(4<<20)-6496
 require({vals[47]-12,base,limit}<=prepared and base<limit)
 return f'''
static void stage84_mem(uint8_t *rdram, uint32_t addr, unsigned bytes, bool writing) {{
    const auto cursor=uint32_t(MEM_W(0,GUEST_U_47-12));
    const bool on_stack=addr>=GUEST_U_45 && addr<=GUEST_U_45+{stack_size}u-bytes;
    const bool state_data=addr>=GUEST_U_33 && addr<=GUEST_U_44-bytes;
    const bool work_area=addr>=GUEST_U_45+{window_end-window_size}u && addr<=GUEST_U_45+{window_end}u-bytes;
    const bool allocated=cursor=={limit}u && addr>={base}u && addr<=cursor-bytes;
    const bool lookup=!writing && addr>=GUEST_U_4 && addr<=GUEST_U_46-bytes;
    if ((addr & (bytes-1u)) || !(on_stack || state_data || work_area || allocated || lookup))
        stage84_fail(addr,bytes | (writing ? (1u<<8) : 0u));
}}
'''
