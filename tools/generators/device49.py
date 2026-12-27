# SPDX-License-Identifier: MIT
"""Check this ROM revision's PFS argument, record indexing and transfer sequences."""
import struct
from boot49 import need,call,delta,pair
def find(raw):
 w=struct.unpack_from('>21300I',raw,0x5ea10)
 def mem(i,op,base,r):
  need(w[i]>>16==(op<<10|base<<5|r))
  return delta(w[i])
 def alu(i,rs,rt,rd,fn,shift=0):
  need(w[i]==(rs<<21|rt<<16|rd<<11|shift<<6|fn))
 def record(steps,source,tmp,addr,output,literal):
  left,sub,right,add=steps
  a,b=[(w[i]>>6)&31 for i in [left,right]]
  alu(left,0,source,tmp,0,a);alu(sub,tmp,source,tmp,35)
  alu(right,0,tmp,tmp,0,b);alu(add,tmp,addr,output,33)
  return pair(w,*literal,addr),((1<<a)-1)<<b
 paths=[]
 for use,store,invoke,arg,read,reg,save in [
  (20297,20300,20306,20,20582,2,20585),
  (20661,20662,20667,24,20730,2,20733)]:
  local=mem(use,9,29,10)
  need(mem(store,43,29,10)==arg and call(w[invoke])!=0)
  need(local==mem(read,35,29,15) and local>arg)
  need(not any(q>>16==0x27bd or (q>>26==43 and q>>21&31==29 and delta(q)==local) for q in w[use+1:read]))
  need(mem(read-1,35,reg,14)==0 and mem(read+1,5,14,0)==2 and not w[read+2])
  paths.append(mem(save,43,reg,15))
 paths.append(mem(21289,35,18,5))
 need(len(set(paths))==1 and paths[0]>0 and not paths[0]%4)
 need(mem(21275,35,18,12)==0 and mem(21278,5,12,0)>0)
 need(w[21290]>>16&31!=5 and mem(21292,43,29,13)==16)
 apis=[call(w[n])for n in (20306,20667,21291)]
 need(len(set(apis))==3)
 records=[record((20530,20532,20536,20580),4,12,25,2,(20578,20579)),
          record((20725,20726,20727,20728),10,11,13,2,(20723,20724)),
          record((21263,21264,21271,21272),19,10,11,18,(21267,21268))]
 need(len(set(records))==1)
 table,stride=records[0]
 need(paths[0]+4<=stride)
 # Controller port zero is the first record after the cartridge record.
 return table+stride+paths[0],(table+stride,table+2*stride),apis,dict(stride=stride,field=paths[0],stores=2,loads=1)

