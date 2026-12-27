from leaves import reg,split,need
import struct
def emit(q):
 o,s,t,d,h,f,k=split(q)
 a,b,c=map(reg,(s,t,d))
 imm=('-' if k<0 else '')+'0X%X'%abs(k)
 if o==15:return f'{b}=S32(0X{k&65535:X}<<16);'
 if o==35:return f'{b}=MEM_W({a},{imm});'
 if o==43:return f'MEM_W({imm},{a})={b};'
 if o==9:return f'{b}=ADD32({a},{imm});'
 if o==0 and f in (33,35):return f'{c}='+('ADD32' if f==33 else 'SUB32')+f'({a},{b});'
 if o==0 and f==0 and q:return f'{c}=S32({b}<<{h});'
 if not q:return ''
 raise ValueError('unexpected instruction')
def generate(raw,pc,n):
 w=struct.unpack_from('>%dI'%n,raw,pc-0x80025c80+0x5ea10)
 need(w[-2]==0x03e00008)
 return [emit(q).encode() for q in w[:-2]+w[-1:] if q]

