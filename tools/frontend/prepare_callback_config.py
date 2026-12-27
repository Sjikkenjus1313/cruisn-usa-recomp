"""Private ROM-lifting candidate for two missing callbacks. No game implementation is embedded.
Writes a new configuration only. The end-of-gap boundaries are candidates, not proven entry ranges.
"""
import argparse, hashlib, pathlib, tomllib
CONFIG_SHA='2175e0c62c5e192b6dcc375dd1a45d7250750e70e4649a76fad9c3bd8f8367ab'
ENTRIES=(0x80029CA8,0x8002D684)

def prepare(text,entries=ENTRIES):
    obj=tomllib.loads(text); original=obj['input']['manual_funcs']; game=sorted((x for x in original if x['section']=='.seg_game'),key=lambda x:x['vram']); new=[]
    for address in entries:
        if address%4 or any(x['vram']==address or x['vram']<address<x['vram']+x['size'] for x in game): raise ValueError('entry overlaps configured function or is unaligned')
        prior=max((x for x in game if x['vram']<address),key=lambda x:x['vram'],default=None)
        following=min((x for x in game if x['vram']>address),key=lambda x:x['vram'],default=None)
        if prior is None or following is None or prior['vram']+prior['size']!=address: raise ValueError('no bounded gap at entry')
        size=following['vram']-address
        if not 0<size<=4096 or size%4:raise ValueError('bad gap size')
        name=f'func_{address:08X}'
        if any(x['name']==name for x in original) or name in obj.get('patches',{}).get('stubs',[]):raise ValueError('entry already present or stubbed')
        new.append({'name':name,'section':'.seg_game','vram':address,'size':size})
    if len(set(entries))!=len(entries):raise ValueError('duplicate entry')
    result=text.rstrip()+'\n'
    for x in new:result+=f'\n[[input.manual_funcs]]\nname = "{x["name"]}"\nsection = ".seg_game"\nvram = {x["vram"]}\nsize = {x["size"]}\n'
    check=tomllib.loads(result);assert check['input']['manual_funcs']==original+new
    check['input']['manual_funcs']=original;assert check==obj
    return result,new

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('original',type=pathlib.Path);p.add_argument('output',type=pathlib.Path);a=p.parse_args()
    raw=a.original.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=CONFIG_SHA:raise SystemExit('Unexpected original config hash')
    result,new=prepare(raw.decode());
    with a.output.open('x') as f:f.write(result)
    for x in new:print(x['name'],hex(x['vram']),hex(x['size']))
    print('PRIVATE_CALLBACK_CONFIG_CANDIDATE_ONLY: real ROM generation and semantic validation not performed')
if __name__=='__main__':main()
