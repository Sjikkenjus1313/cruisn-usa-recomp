/* Stage92A adapter: in-process, serialized, scratch-RDRAM ABI1 rendering. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "hle_internal.h"
#include "hle_external.h"
#include "memory.h"
#define SIZE 0x400000u
static unsigned done, warnings;
static uint32_t dram[SIZE/4], dmem[0x1000/4];
static unsigned char before[SIZE], allowed[SIZE];
void HleWarnMessage(void *user, const char *fmt, ...) {
    (void)user; va_list ap; va_start(ap,fmt); vfprintf(stderr,fmt,ap); va_end(ap); fputc('\n',stderr); warnings++;
}
void rsp_break(struct hle_t *hle, unsigned int bits) { (void)hle; done=bits; }
static int span(unsigned a,unsigned n,unsigned lo,unsigned hi){return a>=lo && a<=hi && n<=hi-a;}
static unsigned round8(unsigned n){return (n+7u)&~7u;}
static int state(unsigned a,unsigned n){
    if((a&7)||!span(a,n,0x3e2150u,0x3fe6a0u))return 0;
    for(unsigned i=0;i<n;i++) allowed[(a+i)^3u]=1;
    return 1;
}
static int fail(unsigned i,unsigned a,unsigned b,const char *why){fprintf(stderr,"[Stage91 WorkerRefuse] command=%u %08x %08x %s\n",i,a,b,why);return 8;}
/* Serialized caller, scratch-only execution; output unchanged on failure. */
__attribute__((visibility("default"))) int stage92_render(const unsigned char *input, unsigned char *output, unsigned cmd, unsigned count, unsigned pcm) {
    if(!input || !output || input==output) return 2;
    done=warnings=0;
    memset(dmem,0,sizeof(dmem)); memset(allowed,0,sizeof(allowed));
    /* Size is derived from contiguous SAVE commands, independently checked by caller. */
    if(!count||count>3072||cmd%8||pcm%8||!span(cmd,count*8,0x3d31e0u,0x3e2150u)||!span(pcm,4,0x3d31e0u,0x3e2150u))return 3;
    memcpy(dram,input,SIZE);
    memcpy(before,dram,SIZE); unsigned n=0,ib=0,ob=0,total=0,stores=0; int configured=0,segment=0,loop_set=0;
    for(unsigned i=0;i<count;i++){
        unsigned a=dram[cmd/4+2*i],b=dram[cmd/4+2*i+1],op=a>>24,fl=(a>>16)&255,x=a&65535,y=b>>16,z=b&65535;
        switch(op){
        case 7: if(a!=0x07000000u||b) return fail(i,a,b,"segment"); segment=1;break;
        case 2: if(fl||!span(x,(z+15u)&~15u,0,0x1000))return fail(i,a,b,"clear");break;
        case 8: if(fl==0){ib=x;ob=y;n=z;configured=1;}else if(fl!=8)return fail(i,a,b,"setbuff flags");if(x>=0x1000||y>=0x1000||(fl==8&&z>=0x1000))return fail(i,a,b,"setbuff range");break;
        case 11: if(fl||!x||x>256||x%16||!span(b,x,0x3e2150u,0x3fe6a0u)||b%8)return fail(i,a,b,"book");break;
        case 4: if(fl||!configured||!segment||!span(ib&~3u,round8(n),0,0x1000)||!span(b&~7u,round8(n),0x3bf1e0u,0x3d31e0u))return fail(i,a,b,"sample load");break;
        case 15: /* SETLOOP: read-only 16-sample ADPCM history, segment zero. */
            if(a!=0x0f000000u||!segment||(b&7u)||!span(b,32,0x3e2150u,0x3fe6a0u))return fail(i,a,b,"loop history range");
            loop_set=1;break;
        case 1: if(fl>2||!configured||!state(b,32)||!span(ib,9*((n+31u)/32u),0,0x1000)||!span(ob,32+((n+31u)&~31u),0,0x1000))return fail(i,a,b,"ADPCM");
            if(fl==2 && (!loop_set||!segment||!span(ib,9*((n+31u)/32u),0,0xa40u)||!span(ob,32+((n+31u)&~31u),0,0xa40u)))return fail(i,a,b,"ADPCM loop state or DMEM bounds");
            break;
        case 10: /* DMEMMOVE: ABI1 offsets relative to 0x5c0. */
            if(fl||!span(x,(z+15u)&~15u,0,0xa40u)||!span(y,(z+15u)&~15u,0,0xa40u))return fail(i,a,b,"DMEM move range");break;
        case 5: if(fl>1||!configured||!state(b,10)||ib<8||!span(ib-8,8+2*((((n+15u)&~15u)/2u)*2u*x/65536u+5u),0,0x1000)||!span(ob,(n+15u)&~15u,0,0x1000))return fail(i,a,b,"resample");break;
        case 9: if(fl!=0&&fl!=2&&fl!=4&&fl!=6&&fl!=8)return fail(i,a,b,"volume flags");break;
        case 3: if((fl!=8&&fl!=9)||!configured||!state(b,80)||!span(ib,(n+15u)&~15u,0,0x1000)||!span(ob,(n+15u)&~15u,0,0x1000))return fail(i,a,b,"envelope");break;
        case 12: if(fl||!configured||!span(y,(n+31u)&~31u,0,0x1000)||!span(z,(n+31u)&~31u,0,0x1000))return fail(i,a,b,"mix");break;
        case 13: if(fl||!configured||!span(y,(n+15u)&~15u,0,0x1000)||!span(z,(n+15u)&~15u,0,0x1000)||!span(ob,2*((n+15u)&~15u),0,0x1000))return fail(i,a,b,"interleave");break;
        case 6: { unsigned len=round8(n); if(fl||!configured||!segment||!len||b!=pcm+total||!span(b,len,0x3d31e0u,0x3e2150u)||!span(ob&~3u,len,0,0x1000)||!(b+len<=cmd||cmd+count*8<=b))return fail(i,a,b,"save coverage"); for(unsigned j=0;j<len;j++)allowed[(b+j)^3u]=1;total+=len;stores++;break; }
        default:return fail(i,a,b,"unsupported opcode");
        }
    }
    if(!stores||!total||total>16384u)return 9;
    struct hle_t hle={0}; hle.dram=(unsigned char *)dram; hle.dmem=(unsigned char *)dmem;
    dmem[TASK_DATA_PTR/4]=cmd; dmem[TASK_DATA_SIZE/4]=count*8;
    alist_process_audio(&hle);
    if(warnings || !(done&SP_STATUS_TASKDONE)) return 10;
    for(unsigned base=0;base<SIZE;base+=256u){
        if(memcmp((unsigned char*)dram+base,before+base,256u)==0)continue;
        for(unsigned i=base;i<base+256u;++i)if(((unsigned char*)dram)[i]!=before[i]&&!allowed[i]){fprintf(stderr,"[Stage91 WorkerRefuse] unexpected RAM write %08x\n",i^3u);return 11;}
    }
    memcpy(output,dram,SIZE);
    return 0;
}
