#!/usr/bin/env python3
"""Prepare a reviewed runtime header candidate from a pinned upstream file.
Private engineering aid; not an installer or rights approval. Does not alter input.
"""
import argparse, hashlib, json, pathlib, subprocess, tempfile
P=pathlib.Path; H=P(__file__).resolve().parent

def sha(b): return hashlib.sha256(b).hexdigest()
def prepare(upstream, output):
    pin=json.loads((H/'n64recomp-source-pin.json').read_text())['header']
    patch=H/'n64recomp-runtime-header.patch'
    if upstream.is_symlink() or not upstream.is_file(): raise ValueError('upstream header must be a regular file')
    if output.exists() or output.is_symlink(): raise FileExistsError(output)
    original=upstream.read_bytes()
    if sha(original)!=pin['upstream_sha256_recovered']: raise ValueError('upstream header hash differs from archived pin')
    if sha(patch.read_bytes())!=pin['patch_sha256']: raise ValueError('patch hash mismatch')
    with tempfile.TemporaryDirectory() as t:
        root=P(t); local=root/'include/recomp.h';local.parent.mkdir();local.write_bytes(original)
        subprocess.run(['git','apply','--check',str(patch)],cwd=root,check=True)
        subprocess.run(['git','apply',str(patch)],cwd=root,check=True)
        b=local.read_bytes()
        if sha(b)!=pin['modified_sha256']: raise ValueError('modified header hash mismatch')
        if upstream.read_bytes()!=original: raise ValueError('input changed during patch application')
        with output.open('xb') as f:f.write(b)
    return sha(b)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('upstream',type=P);p.add_argument('output',type=P);a=p.parse_args()
    print('E9_UPSTREAM_RUNTIME_HEADER_MATCH',prepare(a.upstream,a.output))
