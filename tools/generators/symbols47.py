"""Pinned symbol list reconstruction for the local build only."""
from leaves import sha,need
import json,re
def generate(image,header,layout,exceptions):
 need(sha(image)=='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6')
 need(sha(layout)==layout_pin and sha(exceptions)==exception_pin)
 profile=json.loads(layout)
 need(sha(header)==profile['header'])
 keys=re.findall(rb'\b\w+_[0-9A-Fa-f]{8}\b',header)
 need(len(keys)==len(set(keys))==1315)
 lookup={}
 anchors=json.loads(exceptions)
 needed=set(anchors)|{r[2]for r in profile['rows']}
 for lo,length,base in [(4096,0x3c860,0x80100000),(0x5ea10,0x40000,0x80025c80)]:
  for k in range(lo,lo+length,4):
   digest=sha(image[k:k+128])
   if digest in needed:
    need(digest not in lookup)
    lookup[digest]=base+k-lo
 need(len(lookup)==len(needed))
 addr=lambda s:int(s[-8:],16)
 entries={j:(lookup[h],lookup[h]+4*len(off))for i,j,h,off,_ in profile['rows'] if i==19}
 start=next(lookup[h]for i,j,h,*_ in profile['rows'] if (i,j)==(20,21))
 points=[start]+[entries[j][0]for j in range(30,36)]+[entries[j][1]for j in [30,34,35]]
 need(len(set(points))==10)
 callback=b' '.join(b'case 0x%08Xu:return &stage85_filter_%08X;'%(p,p)for p in sorted(points))
 names=sorted(keys[:984]+keys[1306:1314]+[b'stage99yc3_func_%08x'%lookup[anchors[0]]],key=addr)
 names+=sorted([keys[1314]]+[b'func_%08X'%lookup[h]for h in anchors[1:]],key=addr)
 names+=sorted(keys[989:1304],key=addr)+sorted(keys[984:989],key=addr)
 need(len(set(names))==1316)
 pairs=[b'{0x%08Xu,&%s},'%(addr(k),k) for k in names]
 return callback,pairs

layout_pin='be79c0942193ad9a5f5dae93d44e9d8c436214fa04a770b0708b71c34e90e7d7'
exception_pin='2afd55837b9fc4113ac9bda623784256d74fc223901f9b40138c4faaa72d0082'

