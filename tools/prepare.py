#!/usr/bin/env python3
"""Fetch only upstream code, never any game data. A fresh checkout is required."""
from pathlib import Path
import json, shutil, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
pins=json.loads((root/'dependencies.json').read_text())
def run(*args,cwd=root):
    subprocess.run(args,cwd=cwd,check=True)
def apply(directory,patch):
    data=patch.read_bytes()
    temp=None
    if b'\r' in data:
        # A Windows checkout can carry CRLF line endings; git apply needs LF.
        with tempfile.NamedTemporaryFile('wb',suffix='.patch',delete=False) as tmp:
            tmp.write(data.replace(b'\r\n',b'\n'))
            temp=Path(tmp.name)
    source=temp or patch
    try:
        run('git','apply','--check',str(source),cwd=directory)
        run('git','apply',str(source),cwd=directory)
    finally:
        if temp is not None:
            temp.unlink()
target=root/'gekko'
if target.exists():
    raise SystemExit("gekko/ already exists. Use a fresh checkout to avoid overwriting local edits.")
run('git','clone','https://github.com/Producdevity/gekko-recomp.git',str(target))
run('git','checkout','--detach',pins['gekko'],cwd=target)
run('git','submodule','update','--init','--recursive',cwd=target)
starlet=target/'third_party/starlet'
for directory, name in [(target,'gekko'),(starlet,'starlet')]:
    if name=='starlet':
        run('git','checkout','--detach',pins[name],cwd=directory)
        run('git','submodule','update','--init','--recursive',cwd=directory)
    patch=root/'patches'/f'{name}-port.patch'
    apply(directory,patch)
    shutil.copytree(root/'patches/extra'/name,directory,dirs_exist_ok=True)
print('Source dependencies prepared.')
