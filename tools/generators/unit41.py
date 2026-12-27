# Private, host-specific, unreviewed.
from counter12 import local,need,sha,re
def generate(raw,source,owner,bindings):
 need(sha(owner)=='da099faa740f1d620a9ccdf65f9d0c412daaf3922b785da0090e7cd43e6b2440')
 need(sha(bindings)=='789b5f0c78b12304949d8f9e7eccd6aab23a51da8b1e4e45d5857d5f8415d6f8')
 out,tail=local(raw,source,owner)
 def constant(alias):
  q=[re.search(rb'0x[0-9a-fA-F]+',l) for l in bindings.splitlines() if b'E9_BIND_'+alias in l]
  need(len(q)==1 and q[0])
  return q[0][0]+b'u'
 keys=[b'F3B117AAD334B530C3AF',b'1C58628ECFD683066004',b'AE056E11E2EC996FFA95',b'2583F388EFE97806FBFD',b'94DD0F136BAF28A5E081',b'99F56CB4E0C75F5C1FFF']
 header=list(re.finditer(rb'(?m)^(?:RECOMP_FUNC )?void (func_[a-fA-F0-9]{8})\([^;\n]*\) \{',source))
 entry=header[6]
 gate=b"""
    z3::dependency("%s",false,true,false,uint32_t(ctx->r4),uint32_t(ctx->r5),uint32_t(ctx->r6),uint32_t(ctx->r7));
    auto word = [&](uint32_t p) -> uint32_t { return MEM_W(0,p); };
    uint32_t slot = uint32_t(ctx->r4), active = word(%s), size = word(%s);
    auto range_ok = [](uint32_t p,uint32_t bytes) {
        return (p & 3u)==0 && p >= %s && p <= %s - bytes;
    };
    uint32_t flag = 0;
    bool expected = false;
    if(active && int32_t(slot)>=0 && slot<size) {
        uint32_t base = word(%s);
        if(size != 173u || !range_ok(base,16)) std::abort();
        uint32_t device = word(base + 12);
        if(!range_ok(device,36)) std::abort();
        uint32_t entries = word(device + 32);
        if(entries != %s || !range_ok(entries,16*size)) std::abort();
        flag = entries + 16*slot + 12;
        expected = word(flag) != 0;
    }
    %s
    uint32_t remaining = flag ? word(flag) : 0;
    if(remaining || uint32_t(ctx->r2)!=uint32_t(expected)) std::abort();
}"""%tuple([entry[1]]+[constant(k) for k in keys]+[tail])
 out[6]=entry[0]+gate
 need(set(out)==set(range(50)))
 return b'#include <cstdlib>\n#include <cstdio>\n#include "stage99z3_guards.hpp"\n'+source[:header[0].start()]+b'\n\n'.join(out[j] for j in range(50))+b'\n'
