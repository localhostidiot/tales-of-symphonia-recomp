#!/usr/bin/env python3
"""Fetch only upstream code, never any game data. A fresh checkout is required."""
from pathlib import Path
import json, shutil, subprocess
root=Path(__file__).resolve().parents[1]
pins=json.loads((root/'dependencies.json').read_text())
def run(*args,cwd=root):
    subprocess.run(args,cwd=cwd,check=True)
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
    run('git','apply','--check',str(patch),cwd=directory)
    run('git','apply',str(patch),cwd=directory)
    shutil.copytree(root/'patches/extra'/name,directory,dirs_exist_ok=True)
print('Source dependencies prepared.')
