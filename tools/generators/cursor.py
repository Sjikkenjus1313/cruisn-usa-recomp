# SPDX-License-Identifier: MIT
"""Verify the heap cursor through the caller and allocator in the supported boot image."""
import hashlib,json,struct
def need(v):
 if not v:raise ValueError('heap proof failed')
def sha(b):return hashlib.sha256(b).hexdigest()
def op(q):return q>>26
def s(q):return q>>21&31
def t(q):return q>>16&31
def d(q):return q>>11&31
def ar(q,f,a,b,c):return op(q)==0 and q&63 in f and (s(q),t(q),d(q))==(a,b,c)
def writes(q):
 if op(q)==0:return d(q)
 if op(q) in (1,2,4,5,6,7,40,41,43,49,57):return 0
 if op(q)==3:return 31
 return t(q)
def find(raw):
 w=struct.unpack_from('>'+str((0x3e6f0-4096)//4)+'I',raw,4096)
 matches=[]
 for j in range(6,0x3c860//4-14):
  ld=w[j];st=w[j+12]
  if op(ld)!=35 or s(ld)!=6 or t(ld)!=4 or op(st)!=43 or s(st)!=6 or t(st)!=10:continue
  off=ld&65535
  if off!=st&65535 or off>=16 or off%4:continue
  if not (op(w[j+1])==9 and s(w[j+1])==0 and t(w[j+1])==1 and w[j+1]&65535==65520):continue
  if not (op(w[j+5])==9 and s(w[j+5])==t(w[j+5])==2 and w[j+5]&65535==15):continue
  if not ar(w[j+6],[36],2,1,15) or not ar(w[j+10],[33],4,15,10):continue
  if any(writes(q) in (4,6) for q in w[j+1:j+12]):continue
  if any(writes(q)==15 for q in w[j+7:j+10]) or writes(w[j+11])==10:continue
  target=0x80100000+4*(j-6)
  for i in range(0x3c860//4+1,len(w)-100):
   hi,lo=w[i-1:i+1]
   if hi>>21!=480 or op(lo)!=9 or t(hi)!=s(lo) or t(lo)!=16:continue
   base=((hi&65535)<<16)+(lo&65535)-2*(lo&32768)
   if not 0x80000000<=base<0x80400000:continue
   calls=[]
   for k in range(i+3,i+99):
    if writes(w[k-2])==16:break
    if op(w[k])!=3 or (0x80000000|((w[k]&0x3ffffff)<<2))!=target:continue
    if not ar(w[k-2],(33,37),16,0,6) or any(writes(x) in (6,16) for x in w[k-1:k+2]):continue
    calls.append(k)
   if len(calls)>=3:matches.append((base,off,i,j,calls))
 print('counts',len(matches),[len(q[-1]) for q in matches][:6]);need(len(matches)==1)
 return matches[0]
def apply(rom,kit,folder):
 r=json.loads((folder/'receipt.json').read_bytes())
 raw=rom.read_bytes();need(sha(raw)==r['rom'] and r['status']=='HOLD' and not r['distribution_clearance'])
 base,off,i,j,calls=find(raw)
 spec=json.loads((kit/'constraints.json').read_bytes())
 a,l,h,span=spec['heap_cursor']
 head=(folder/'local.h').read_bytes();need(sha(head)==r['header'])
 defs={n:int(v[2:10],16) for _,n,v in (x.split() for x in head.decode().splitlines()) if v.startswith(('0x','0X'))}
 need(defs[l]==base and base<base+off<defs[h] and a in r['held'])
 v=base+off
 digest,prefix,upper,suffix,expected=json.loads((kit/'selectors.json').read_bytes())[a]
 token=prefix+format(v,'08X' if upper else '08x')+suffix
 need(sha(v.to_bytes(4,'big'))==digest and sha(token.encode())==expected)
 head+=('#define '+a+' '+token+'\n').encode()
 r['held'].remove(a);r['resolved']+=1;r['profile_free_matches']+=1
 r.update(header=sha(head),cursor_proof=dict(source='ROM',calls=len(calls),load_index=j,anchor_index=i))
 (folder/'local.h').write_bytes(head)
 (folder/'receipt.json').write_text(json.dumps(r,sort_keys=True,indent=2))
if __name__=='__main__':
 import sys
 print('verified calls',len(find(open(sys.argv[1],'rb').read())[-1]))



