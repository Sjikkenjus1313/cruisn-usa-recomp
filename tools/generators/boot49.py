# SPDX-License-Identifier: MIT
"""Derive the boot boundary SP for the supported synchronous host ABI."""
import hashlib,struct
def need(v):
 if not v:raise ValueError('boot stack evidence mismatch')
def sha(b):return hashlib.sha256(b).hexdigest()
def delta(q):return (q&65535)-2*(q&32768)
def call(q):
 need(q>>26==3)
 return 0x80000000|((q&0x3ffffff)<<2)
def pair(w,hi,lo,r):
 need(w[hi]>>16==0x3c00+r and w[lo]>>16==0x2400+33*r)
 return ((w[hi]&65535)<<16)+delta(w[lo])
def stack(q):return q>>16==0x27bd
def frame(w,start,end):
 need(stack(w[start]) and stack(w[end]) and delta(w[start])==-delta(w[end])<0)
 need(not any(stack(q) for q in w[start+1:end]))
 return -delta(w[start])
def find(raw):
 w=struct.unpack_from('>206I',raw,4096)
 top=pair(w,10,13,29)
 main=pair(w,9,11,10)-20*4
 need(w[12]==(10<<21)|8 and main==int.from_bytes(raw[8:12],'big'))
 need(top==main+0x3c860+256)
 # The first two launches share the caller's context. Both pass entry in a2.
 create=call(w[33]);launch=call(w[36]);need(create!=launch)
 for start,hi,lo,make,run,end,dest in [(20,27,28,33,36,39,42),(42,55,58,62,65,70,73)]:
  need(start<hi<lo<make<run<end and pair(w,hi,lo,6)==main+dest*4)
  need(call(w[make])==create and call(w[run])==launch)
  need(all(q>>26 not in (1,2,4,5,6,7,20,21) for q in w[start:run]))
 need(call(w[190])==create and call(w[193])==launch)
 frames=[frame(w,i,j) for i,j in [(20,39),(42,70),(73,204)]]
 # The third launch is queued by the host. The next overlay call uses segment zero.
 overlay=call(w[197])
 need(w[198]==0)
 v=struct.unpack_from('>924I',raw,4096+0x3c860)
 boundary=call(v[708])
 need(boundary==overlay+811*4 and v[809]==v[922]==0x03e00008)
 frames.append(frame(v,0,810))
 transient=frame(v,811,921)
 need(0<sum(frames)<256)
 return top-sum(frames),dict(frames=frames,restored=transient,dispatch='two synchronous starts',source='ROM and verified host stack convention')

