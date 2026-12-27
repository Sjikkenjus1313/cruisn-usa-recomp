# SPDX-License-Identifier: GPL-2.0-or-later
"""Audio host preparation for the verified local revision. No reference source input."""
import re,struct
from events51 import require,signed
def driver_callback(raw,v):
 off=52740
 pc=int.from_bytes(raw[8:12],'big')+off
 w=struct.unpack_from('>14I',raw,4096+off)
 require(w[12]==(31<<21|8))
 def arg(i,op,base,reg):
  require(w[i]>>16==(op<<10|base<<5|reg))
  return signed(w[i])
 def page(i,reg):return (arg(i,15,0,reg)&65535)<<16
 require(page(0,3)+arg(1,9,3,3)==v[43] and arg(2,43,3,4)==0)
 lines=['ctx->r3=S32(GUEST_U_43);','MEM_W(0,ctx->r3)=ctx->r4;']
 for i,op,base,reg in [(3,35,4,14),(4,15,0,1),(5,43,1,14),(6,35,4,15),
                      (7,15,0,1),(8,15,0,24),(9,35,24,24),(10,43,1,15),
                      (11,15,0,1),(13,40,1,24)]:
  n=arg(i,op,base,reg)
  var=f'ctx->r{reg}'
  if op==15:
   require(page(i,reg)==v[32])
   lines.append(f'{var}=S32(GUEST_U_32);')
  else:
   mem='MEM_%s(%d,ctx->r%d)'%('B' if op==40 else 'W',n,base)
   lines.append(f'{var}={mem};' if op==35 else f'{mem}={var};')
 require(v[32]+signed(w[5])==v[41] and v[32]+signed(w[10])==v[42])
 return pc,'\n'.join(lines)
def guard(n):
 return r'''
static void stage%u_require(bool accepted,const char* detail) {
    if (accepted) return;
    std::fprintf(stderr,"[AudioStage%u Refuse] %%s\n",detail);
    std::fflush(stderr);
    std::abort();
}
'''%(n,n)
def boundaries():
 text='#include "stage99z1_boot.hpp"\n'
 for n,method,extra in [(77,'bank',''),(78,'sequence',',z1::read_rom()'),(79,'sizing',',uint32_t(ctx->r2)'),(79,'preload',''),(80,'boot',',uint32_t(ctx->r29)')]:
  if n==78:text+=guard(n)
  label='size' if method=='sizing' else method
  text+=f'''
extern "C" __attribute__((noinline,noclone)) void stage{n}_{label}_boundary(uint8_t *rdram,recomp_context *ctx) {{
    z1::guard("{method}",[&](z1::Verifier &check){{check.{method}(rdram{extra});}});
    asm volatile("" : : "r"(rdram), "r"(ctx) : "memory");
}}
'''
 return text
def bank(v,rows,raw,header):
 b=[int(z,16)for z in re.findall(rb'#define \w+ 0x([a-fA-F0-9]{8})',header)]
 pc,transfer=driver_callback(raw,v)
 start=0x5c40d0
 seq=raw.index(b'SSEQ',start)
 def word(pos):return struct.unpack_from('>I',raw,pos)[0]
 require(raw[start:start+4]==b'SN64' and word(start+4)==word(seq+4)==2)
 count=struct.unpack_from('>H',raw,seq+14)[0]
 require(count==173 and b[179]-b[182]==count*16)
 require(b[182]-b[181]==64352 and b[183]-b[178]==29024)
 require(b[187]==v[47]-12 and b[38]+26344==v[47] and b[23]-b[33]==261*1024)
 require(b[23]==v[0]+(4<<20))
 labels=dict(callback=pc,boot=v[2]+811*4,header=start,after=start+56,buffer=b[182],
             preload=b[179],stream=b[178],aligned=b[183]-16,end=b[183])
 labels['window']=labels['boot']+448
 for i in (375,403,404,599,613):labels[str(i)]=int(rows[i][0],16)
 constants=dict(top=v[0]+(8<<20),heap=b[187]-4,capacity=b[23]-b[33],base=b[33],
                limit=b[23],cursor=b[187],bank=b[181],table=b[182],preload=b[179],
                stream=b[178],aligned=b[183]-16,end=b[183],page=b[38],header=start,
                after=start+56,magic=word(start),seq=seq,seqmagic=word(seq),
                samples=start+56+word(start+24),rate=struct.unpack('>I',struct.pack('>f',30.0))[0])
 def emit(t):
  t=re.sub(r'@([a-z0-9]+)([xX])@',lambda m:format(labels[m[1]],'08'+m[2]),t)
  t=re.sub(r'\$(\w+)',lambda m:str(constants[m[1]])+'u',t)
  t=re.sub(r'\bV(\d+)\b',r'GUEST_U_\1',t)
  t=re.sub(r'\bF(\d+)\b',lambda m:rows[int(m[1])][1].decode(),t)
  t=re.sub(r'\bR(\d+)\b',r'ctx->r\1',t)
  t=re.sub(r'\bU\(([0-9]+),([a-zA-Z0-9_]+)\)',r'uint32_t(MEM_W(\1,\2))',t)
  return t
 result='#include "bindings49.h"\n'+guard(77)
 result+=emit(r'''
static void stage77_bank_callback(uint8_t *rdram,recomp_context *ctx) {
    const uint32_t owner=R4;
    stage77_require(!stage77_callback_count && owner==V49 && U(0,V34)==1 && U(0,$cursor)==$table,"callback entry");
    const uint32_t first=U(24,owner),last=U(28,owner);
    stage77_require(first>=$bank && last>=first && last<$table,"callback pointers");
    @TRANSFER@
    ++stage77_callback_count;
    std::printf("[AudioStage77 Callback] bank=%08x ptr18=%08x ptr1c=%08x original=@callbackx@ PASS\n",owner,first,last);
    std::fflush(stdout);
}
'''.replace('@TRANSFER@',transfer))
 result+=boundaries()
 init=[(132,'int32_t($rate)'),(136,'22050'),(140,'3072'),(144,'int32_t(heap)'),(148,'$samples'),
       (152,'0'),(156,'0'),(72,'323'),(76,'40'),(80,'80'),(100,'56'),(108,'34')]
 stores='\n'.join(f'MEM_W({offset},sp)={value};'for offset,value in init)
 result+=emit(r'''
static bool audio11_partial_original_bootstrap(uint8_t *rdram,recomp_context *ctx) {
 const uint32_t initial=R29;
 if(initial<V1 || initial>=$top) {
    printf("[AudioStage11 STOP] Invalid N64 sp=%08X; using legacy shim\n",initial);
    return false;
 }
 const uint32_t sp=initial-168u;
 if(sp<V0 || sp+168u>$top) {
    printf("[AudioStage11 STOP] Stack frame out of RDRAM sp=%08X\n",sp);
    return false;
 }
 const int32_t link=R31, saved=R16;
 R29=int32_t(sp);
 MEM_W(36,sp)=link;
 MEM_W(32,sp)=saved;
 printf("[AudioStage11 Startup] original=@bootX@ sp=%08X recovered_window=@bootX@..@windowX@\n",sp);
 R4=int32_t(V18);
 F512(rdram,ctx);
 const uint32_t heap=$heap;
 R16=int32_t(heap);
 R4=int32_t(heap);
 R5=int32_t($base);
 R6=int32_t($capacity);
 F837(rdram,ctx);
 printf("[AudioStage11 Heap] base=%08X cursor=%08X size=%08X limit=%08X\n",U(0,heap),U(4,heap),U(8,heap),$limit);
 @INIT@
 R4=int32_t(sp+72);
 F386(rdram,ctx);
 const auto before=U(0,V34);
 printf("[AudioStage11 SynthInit] ENTER func=@375X@ config=%08X ready_before=%08X\n",sp+132,before);
 fflush(stdout);
 R4=int32_t(sp+132);
 F375(rdram,ctx);
 const auto ready=U(0,V34);
 printf("[AudioStage11 SynthInit] EXIT ready=%08X heap_cursor=%08X\n",ready,U(4,heap));
 fflush(stdout);
 {
    const auto banks=std::getenv("CRUISN_AUDIO_STAGE13");
    if(ready==1 && banks && !std::strcmp(banks,"rom-banks")) {
        printf("[AudioStage13 Bank] ENTER func=@403X@ rom=@headerX@\n");
        fflush(stdout);
        R4=int32_t($header);
        F403(rdram,ctx);
        const auto magic=U(0,V48),version=U(4,V48),cursor=U(4,V50);
        printf("[AudioStage13 Bank] EXIT result=%08X magic=%08X version=%08X cursor=%08X valid=%u\n",
            uint32_t(R2),magic,version,cursor,unsigned(magic==$magic && version==2));
        fflush(stdout);
    }
 }
'''.replace('@INIT@',stores))
 return result+emit(load_bank()+register_sequences()+preload())

def load_bank():
 return r'''
 {
    const auto payload=std::getenv("CRUISN_AUDIO_STAGE14");
    const auto banks=std::getenv("CRUISN_AUDIO_STAGE13");
    if(ready==1 && payload && !std::strcmp(payload,"asset-payload") && banks && !std::strcmp(banks,"rom-banks")) {
        const uint32_t size=R2;
        stage77_require(size==64352 && U(0,$cursor)==$bank && U(0,V48)==$magic &&
                        U(4,V48)==2 && U(4,V50)==$after,"bank header/size/cursor");
        std::printf("[AudioStage77 Header] SN64 version=2 size=fb60 cursor=@afterx@ PASS\n");
        std::fflush(stdout);
        const auto signature=U(0,V48), version=U(4,V48);
        const auto base=U(0,heap), cursor=U(4,heap), cap=U(8,heap);
        const uint32_t parent=R29;
        const bool fits=signature==$magic && version==2 && size>=32 && size<=(128u<<10) &&
                 base==$base && cap==$capacity && cursor>=base && cursor<base+cap &&
                 size<=base+cap-cursor && parent>=V1 && parent<$top;
        printf("[AudioStage14 Preflight] ok=%u size=%08X base=%08X cursor=%08X cap=%08X\n",
               unsigned(fits),size,base,cursor,cap);
        fflush(stdout);
        if(fits) {
            const auto child=parent-168u;
            const int32_t ra=R31,prior=R16;
            R29=int32_t(child);
            R16=int32_t(heap);
            MEM_W(16,child)=int32_t(size);
            R4=0; R5=0; R6=int32_t(heap); R7=1;
            F883(rdram,ctx);
            const uint32_t dst=R2;
            stage77_require(dst==$bank && U(4,heap)==$table,"bank allocation");
            printf("[AudioStage14 Alloc] dest=%08X size=%08X cursor=%08X\n",dst,size,U(4,heap));
            fflush(stdout);
            if(dst>=base && dst<base+cap && size<=base+cap-dst) {
                R4=int32_t($header); R5=int32_t(dst); R6=int32_t(size);
                printf("[AudioStage14 Load] ENTER func=@404X@ rom=@headerX@\n");
                fflush(stdout);
                F404(rdram,ctx);
                stage77_require(uint32_t(R2)==1 && U(0,V35)==1 && stage77_callback_count==1 &&
                                U(0,V43)==V49 && U(0,V42)==U(24,V49) && U(0,V41)==U(28,V49) &&
                                U(4,heap)==$table,"bank return state/callback");
                std::printf("[AudioStage77 BankState] loaded=1 callback=1 cursor=@bufferx@ PASS\n");
                std::fflush(stdout);
                stage77_bank_boundary(rdram,ctx);
                printf("[AudioStage14 Load] EXIT ret=%08X state=%08X bytes=%02X%02X%02X%02X\n",uint32_t(R2),U(0,V35),
                       unsigned(MEM_BU(0,dst)),unsigned(MEM_BU(1,dst)),unsigned(MEM_BU(2,dst)),unsigned(MEM_BU(3,dst)));
                fflush(stdout);
            } else {
                printf("[AudioStage14 STOP] Allocator returned invalid destination; no payload read\n");
            }
            R16=prior; R31=ra; R29=int32_t(parent);
        }
    }
 }
'''
def probe(after):
 check=r'''
    const uint32_t ptr=(id>=0 && id<173)?uint32_t(MEM_W(12,table+uint32_t(id)*16u)):0u;
    stage78_require(!ptr || (id<159 && ptr>=base && ptr<end),"loaded descriptor pointer out of bounds");
    F393(rdram,&test);
    stage78_require(uint32_t(test.r2)==unsigned(ptr!=0),"post-load original validator mismatch");
    valid+=uint32_t(test.r2);
'''if after else r'''
    const bool present=id>=0 && id<173 && uint32_t(MEM_W(12,table+uint32_t(id)*16u))!=0;
    F393(rdram,&test);
    stage78_require(uint32_t(test.r2)==unsigned(present),"original ID validator mismatch");
    passed+=uint32_t(test.r2);
    expected+=unsigned(present);
'''
 return '''
 for(int id=-1;id<=173;++id) {
    recomp_context test=*ctx;
    test.r4=S32(uint32_t(id));
'''+check+' }\n'
def register_sequences():
 return r'''
 stage78_require(U(0,V34)==1 && U(0,V35)==1 && stage77_callback_count==1 &&
                 U(4,heap)==$table && uint32_t(R29)==sp && !U(0,V55),"bank/stack/refcount precondition");
 F390(rdram,ctx);
 const uint32_t driver=R2;
 stage78_require(driver==V49 && U(12,driver)==V48,"original driver pointer/context");
 R5=S32($seq); R4=R2;
 F599(rdram,ctx);
 const uint32_t bytes=R2;
 stage78_require(bytes==2768 && U(0,V53)==$seqmagic && U(4,V53)==2 &&
                 uint16_t(MEM_H(14,V53))==173 && !U(0,V55) && uint32_t(R29)==sp,
                 "original sequence sizing return");
 std::printf("[AudioStage78 Size] original=@599x@ driver=%08x bytes=%u refs=0 PASS\n",driver,bytes);
 std::fflush(stdout);
 MEM_W(44,sp)=R2;
 R4=0; R5=0; R6=S32(heap); R7=1; MEM_W(16,sp)=R2;
 F883(rdram,ctx);
 const uint32_t table=R2;
 stage78_require(table==$table && U(4,heap)==$preload,"original sequence allocation");
 MEM_W(48,sp)=R2;
 F390(rdram,ctx);
 stage78_require(uint32_t(R2)==driver,"driver changed");
 R12=MEM_W(44,sp); R5=S32($seq); R4=R2; R6=0;
 R7=MEM_W(48,sp); MEM_W(16,sp)=R12;
 F601(rdram,ctx);
 stage78_require(uint32_t(R2)==bytes && uint32_t(R29)==sp && U(0,V54)==173 &&
                 U(0,V56)==1 && !U(0,V55) && U(32,V48)==table && U(4,heap)==$preload,
                 "sequence registration return contract");
 unsigned passed=0,expected=0;
'''+probe(False)+r'''
 std::printf("[AudioStage78 Validator] tested=175 accepted=%u expected=%u invalid=2 PASS\n",passed,expected);
 std::fflush(stdout);
 std::printf("[AudioStage78 SequenceState] count=173 table=@bufferx@ cursor=@preloadx@ registered=1 refs=0 PASS\n");
 std::fflush(stdout);
 stage78_sequence_boundary(rdram,ctx);
'''
def preload():
 return r'''
 stage78_require(U(4,heap)==$preload && uint32_t(R29)==sp,"preload heap/stack");
 R4=0; R5=159;
 F613(rdram,ctx);
 const uint32_t need=R2;
 std::printf("[AudioStage79 Size] original=@613x@ bytes=%u available=%u track_cap=%u\n",need,$limit-$preload,U(0,V40));
 std::fflush(stdout);
 stage79_size_boundary(rdram,ctx);
 stage78_require(need>0 && need<=$limit-$preload && uint32_t(R29)==sp,"original preload allocation does not fit");
 R4=0; R5=0; R6=S32(heap); R7=1;
 MEM_W(16,sp)=S32(need);
 F883(rdram,ctx);
 const uint32_t base=R2,end=U(4,heap);
 stage78_require(base==$preload && end==base+((need+15u)&~15u) && end<=$limit,"original preload allocation failed");
 R4=0; R5=159; R6=R2;
 F614(rdram,ctx);
 const uint32_t used=R2;
 stage78_require(used>0 && used<=end-base && uint32_t(R29)==sp && !U(0,V55) && U(4,heap)==end,"original preload return");
 unsigned valid=0;
'''+probe(True)+r'''
 std::printf("[AudioStage79 PreloadState] size=%u used=%u base=%08x end=%08x accepted=%u refs=0\n",need,used,base,end,valid);
 std::fflush(stdout);
 stage79_preload_boundary(rdram,ctx);
 stage78_require(valid==159 && end==$stream && uint32_t(R29)==sp && U(4,heap)==end &&
                 U(8,heap)==$capacity && end+29008+16u<=$limit,"final boot allocation bounds");
 R13=29000; MEM_W(16,sp)=R13;
 R4=0; R5=0; R6=R16; R7=1;
 stage78_require(uint32_t(R6)==heap,"original s0 heap");
 F883(rdram,ctx);
 stage78_require(uint32_t(R2)==end && U(4,heap)==$aligned,"original stream buffer allocation");
 R1=S32($page); R14=4;
 MEM_W(26344,R1)=R2;
 MEM_W(16,sp)=R14;
 R4=0; R5=0; R6=R16; R7=1;
 F883(rdram,ctx);
 stage78_require(uint32_t(R2)==$aligned && U(4,heap)==$end && U(0,V47)==end && uint32_t(R29)==sp,"final four-byte allocation");
 stage78_require(U(36,sp)==uint32_t(link) && U(32,sp)==uint32_t(saved),"saved boot registers changed");
 R31=MEM_W(36,sp); R16=MEM_W(32,sp); R29=ADD32(R29,168);
 stage78_require(uint32_t(R29)==initial && U(0,V34)==1,"original boot epilogue");
 std::printf("[AudioStage80 BootState] stream=@streamx@ bytes=29000 aligned_end=@alignedx@ final=@endx@ ready=1 accepted=159 stack=%08x PASS\n",uint32_t(R29));
 std::fflush(stdout);
 stage80_boot_boundary(rdram,ctx);
 return true;
}
'''


