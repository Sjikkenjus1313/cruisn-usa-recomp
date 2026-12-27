# Private provider. ROM references establish location; increment is a host contract.
import re,struct,collections
from leaves import need,sha
from read12 import readers
def references(words):
 for i,q in enumerate(words):
  if q>>26!=9:continue
  base=q>>21&31
  for back in range(1,min(i,4)+1):
   upper=words[i-back]
   if upper>>26==15 and (upper>>16&31)==base:
    value=((upper&65535)<<16)+((q&65535)^32768)-32768
    if 0x80000000<=value<0x80800000:yield value
    break
def local(raw,source,owner):
 out,tail=readers(raw,source)
 starts=re.findall(rb'(?m)^(?:RECOMP_FUNC )?void func_([a-fA-F0-9]{8})\(',owner)
 need(len(starts)==50)
 lo,hi=[int(k,16)-0x80100000+4096 for k in starts[5:7]]
 need(4096<=lo<hi<0x3e000)
 sample=collections.Counter(references(struct.unpack_from('>%dI'%((hi-lo)//4),raw,lo)))
 need(len(sample)==5)
 global_counts=collections.Counter(references(struct.unpack('>%dI'%(len(raw)//4),raw)))
 shared=[v for v,n in sample.items() if n==2 and global_counts[v]>=9]
 need(len(shared)==1)
 field=b'MEM_W(0, 0x%08Xu)'%shared[0]
 pieces=re.split(rb'(?m)(?=^(?:RECOMP_FUNC )?void func_[a-fA-F0-9]{8}\()',source)
 need(len(pieces)==51)
 out[21]=pieces[22].rstrip().replace(b'\n',b'\n    '+field+b' = '+field+b' + 1;\n',1)
 return out,tail
