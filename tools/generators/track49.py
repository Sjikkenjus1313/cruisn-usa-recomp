# SPDX-License-Identifier: MIT
"""Locate the audio pool using the initial ROM configuration and staged heap bounds."""
import struct
from boot49 import need,pair,delta
def find(raw,base,end):
 w=struct.unpack_from('>7200I',raw,4096)
 main=int.from_bytes(raw[8:12],'big')
 def mem(i,op,s,t):
  need(w[i]>>16==(op<<10|s<<5|t))
  return delta(w[i])
 def alu(i,a,b,c,fn,shift=0):
  need(w[i]==(a<<21|b<<16|c<<11|shift<<6|fn))
 def shift(i,b,c):
  n=(w[i]>>6)&31;alu(i,0,b,c,0,n);return n
 def initial(i,j,r):
  p=pair(w,i,j,r)-main
  need(0<=p<0x3c860 and p%4==0)
  count=struct.unpack_from('>I',raw,4096+p)[0]
  need(0<count<=255)
  return count
 # Non-null destination argument saved by the bank loader and reloaded for alignment.
 need(mem(6846,5,5,0)+6847==6863)
 def global_at(i,j,reg,op,value):
  need(w[i]>>16==0x3c00+reg)
  return ((w[i]&65535)<<16)+mem(j,op,reg,value)
 need(global_at(6864,6865,1,43,5)==global_at(6974,6975,8,35,8))
 cursor=base
 for i,r in [(6977,25),(6979,14),(6982,15)]:
  mask=mem(i,12,8,r);need(mask==1<<((i-6977)//2))
  alu(i+1,8,r,8,33);cursor+=cursor&mask
 need(cursor==base and mem(6987,35,9,2)==12 and mem(6932,9,0,5)==32)
 size_field=mem(6989,35,2,3)
 need(0<=size_field<=28 and size_field%4==0)
 size=struct.unpack_from('>I',raw,0x5c40d0+size_field)[0]
 alu(6991,8,3,8,33)
 need(mem(7012,43,29,8)==mem(7013,35,29,8)==40 and mem(7015,4,0,0)+7016==7038)
 need(mem(7038,35,10,14)==mem(7043,35,10,25)==0 and mem(7041,43,14,8)==24)
 n=initial(7039,7040,13)
 need(mem(7042,35,13,15)==0)
 a=shift(7044,15,24);alu(7045,24,15,24,35);b=shift(7046,24,24)
 width=((1<<a)-1)<<b
 alu(7048,8,24,8,33);need(mem(7050,43,25,8)==28)
 pool=cursor+size+n*width
 tracks=initial(7047,7049,31)
 need(mem(7051,35,31,14)==mem(7052,35,10,24)==0)
 a=shift(7053,14,15);alu(7054,15,14,15,33);b=shift(7055,15,15)
 stride=((1<<a)+1)<<b
 alu(7056,8,15,8,33)
 need(mem(7057,43,24,8)==32 and mem(7180,9,2,2)==stride)
 need(base<cursor+size<pool and pool+tracks*stride<=end and stride==80)
 return pool,dict(initial_records=n,record_bytes=width,initial_tracks=tracks,track_bytes=stride,placement='conditional on staged heap and ROM defaults')
