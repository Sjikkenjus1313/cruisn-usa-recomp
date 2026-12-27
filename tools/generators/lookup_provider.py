# SPDX-License-Identifier: MIT
"""Local ROM entry point and filename adapter for the supported runtime ABI."""
from pathlib import Path
import hashlib,struct,sys
def generate(path):
 data=path.read_bytes()
 if hashlib.sha256(data).hexdigest()!='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6':
  raise ValueError('unsupported ROM')
 pc=struct.unpack_from('>I',data,8)[0]
 if pc&3 or pc>>24!=128:raise ValueError('invalid entry')
 return ('#include "recomp.h"\n\n'
         'gpr get_entrypoint_address() {\n'
         f' return (gpr)(int32_t)0x{pc:08X}u; }}\n'
         '\n'
         'const char* get_rom_name() { return "cruisn.z64"; }\n\n').encode('ascii')
if __name__=='__main__':
 b=generate(Path(sys.argv[1]))
 with Path(sys.argv[2]).open('xb') as f:f.write(b)



