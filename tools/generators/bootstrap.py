# SPDX-License-Identifier: MIT
"""Private offline preparation only. No packaging or publication operation."""
import hashlib,json,sys,struct,os,subprocess,tempfile
from pathlib import Path as P
romhash='86db95f334c54fd900db7dce9a2f5880e933cc3650e4e4ebfc2def0f4bcd59c6'
selhash='10af902e34f18559f96fb5e41d3a74b6461518823033d789a833a8fd129c4e8e'
def sha(b):return hashlib.sha256(b).hexdigest()
def require(value,label):
 if not value:raise ValueError(label)
def get(p,h):
 require(p.is_file() and not p.is_symlink(),'input type '+p.name)
 b=p.read_bytes();require(sha(b)==h,'hash '+p.name);return b
def put(p,b):
 p.parent.mkdir(parents=True,exist_ok=True)
 with p.open('xb') as out:out.write(b)
def run(cmd,cwd):
 res=subprocess.run(cmd,cwd=cwd,capture_output=True,timeout=450)
 require(res.returncode==0,'step failed '+P(cmd[2]).name)
def derive(rom,selectors):
 # Numeric candidates only. Matching a data word does not establish its intent.
 wanted={v[0] for v in selectors.values()};found={};pending={}
 def keep(v,offset,kind):
  if v>>24!=128:return
  k=sha(v.to_bytes(4,'big'))
  if k in wanted and k not in found:found[k]=(v,offset,kind)
 for i,(v,) in enumerate(struct.iter_unpack('>I',rom)):
  if i<1024:continue
  keep(v,i*4,'word')
  op=v>>26
  if op in (2,3):keep(0x80000000|((v&0x3ffffff)<<2),i*4,'jump')
  if v>>21==15<<5 and (v>>8)&255==128 and (v>>16)&31:
   pending[(v>>16)&31]=(i,(v&65535)<<16)
  elif op in (9,13,25,32,33,35,36,37,39,40,41,43,49,57):
   prev=pending.get((v>>21)&31)
   if prev and 0<i-prev[0]<=4:
    low=v&65535
    keep(prev[1]+(low if op==13 or low<32768 else low-65536),prev[0]*4,'pair+'+str(i-prev[0]))
 lines=[];proof={};missing=[]
 for alias,(k,prefix,upper,suffix,h) in sorted(selectors.items()):
  if k not in found:missing.append(alias);continue
  val,off,kind=found[k];s=prefix+format(val,'08X' if upper else '08x')+suffix
  require(sha(s.encode())==h,'token')
  lines.append('#define '+alias+' '+s+'\n');proof[alias]=[off,kind,h]
 return ''.join(lines).encode(),proof,missing
def prepare(rom,cache,kit,out):
 os.umask(0o077)
 require(not out.exists() and not out.is_symlink(),'destination exists')
 require(rom.stat().st_size==8388608,'ROM size')
 b=get(rom,romhash)
 sel=json.loads(get(kit/'selectors.json',selhash))
 rep=get(cache/'report.json','68f79ceae4b354e5fe18b7753ebcb3c877e2884cc7b96e950c2c8ed861758572')
 info=json.loads(rep)
 pins=get(kit/'SHA256SUMS.txt','fd31116ce7d7f4991956b55eacb888d9bc267a93b69e51314a94a1cbf3a0a337')
 renderer=json.loads(get(kit/'renderer-pin.json','6b59ba4c2a007bcff86b0bab0f06a34a3fafe600bd8601a148aa74cadd94d971'))
 with tempfile.TemporaryDirectory(dir=out.parent,prefix='.stage-') as tmp:
  t=P(tmp);deps=t/'deps';worker=t/'worker'
  for l in pins.decode().splitlines():
   h,n=l.split('  ',1)
   if n.startswith('frontend/') or n in ('n64recomp-source-pin.json','n64recomp-runtime-header.patch','prepare_runtime_header.py'):
    put(worker/n,get(kit/n,h))
  header=json.loads((worker/'n64recomp-source-pin.json').read_text())['header']
  put(deps/'report.json',rep)
  cli=info['cli_relative_path']
  put(deps/cli,get(cache/cli,info['cli_sha256']));(deps/cli).chmod(0o700)
  for n,h in info['notices'].items():put(deps/'notices'/n,get(cache/'notices'/n,h))
  for n,d in renderer['files'].items():put(deps/'renderer'/n,get(cache/'renderer'/n,d['sha256']))
  put(worker/'original.h',get(cache/'upstream/include/recomp.h',header['upstream_sha256_recovered']))
  (deps/'runtime').mkdir()
  run([sys.executable,'-B',worker/'prepare_runtime_header.py',worker/'original.h',deps/'runtime/recomp.h'],t)
  get(deps/'runtime/recomp.h',header['modified_sha256'])
  generated,proof,missing=derive(b,sel)
  put(t/'local.h',generated)
  put(t/'evidence.json',json.dumps(proof).encode())
  run([sys.executable,'-B',worker/'frontend/generate_frontend.py','--rom',rom,'--upstream',deps,'--output',t/'frontend'],t)
  front=json.loads((t/'frontend/report.json').read_text())
  require(front['status']=='INDEPENDENT_FRONTEND_PASS' and front['distribution_clearance'] is False,'frontend')
  get(rom,romhash)
  require(not list(t.rglob('*.z64')),'retained ROM')
  receipt=dict(status='HOLD',distribution_clearance=False,game_build=False,core_functions=front['core_functions'],local=len(proof),held=missing,renderer_files=len(renderer['files']),notices=len(info['notices']),header=sha(generated),rom=romhash)
  put(t/'receipt.json',json.dumps(receipt,indent=2).encode())
  out.mkdir(mode=0o700)
  for n in ('deps','frontend','local.h','evidence.json','receipt.json'):(t/n).rename(out/n)
  print('HOLD',len(proof),len(missing),front['core_functions'])
if __name__=='__main__':
 require(len(sys.argv)==5,'ROM CACHE KIT NEW_DESTINATION')
 prepare(*(P(n).absolute() for n in sys.argv[1:]))

