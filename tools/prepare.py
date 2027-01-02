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
def checked_output(*args,cwd=root):
    return subprocess.check_output(args,cwd=cwd)

def expected_checkouts():
    return (
        (root/'gekko', 'gekko'),
        (root/'gekko/third_party/starlet', 'starlet'),
        (root/'gekko/third_party/sbc-port-overlay', 'overlay'),
        (root/'gekko/third_party/starlet/third_party/zstd', 'zstd'),
    )

def state():
    """Fingerprint all pinned inputs and prepared differences (not game data)."""
    from hashlib import sha256
    result = {}
    for directory, name in expected_checkouts():
        head = checked_output('git','rev-parse','HEAD',cwd=directory).decode().strip()
        if head != pins[name]:
            raise SystemExit(f'{directory}: expected {pins[name]}, got {head}')
        diff = checked_output('git','diff','--binary','HEAD','--ignore-submodules=all',cwd=directory)
        untracked = checked_output('git','ls-files','--others','--exclude-standard','-z',cwd=directory)
        files = {}
        for rel in untracked.decode().split('\0'):
            if rel:
                files[rel] = sha256((directory/rel).read_bytes()).hexdigest()
        result[name] = {'commit':head,'diff':sha256(diff).hexdigest(),'extra':files}
    # Record the public pins and patch/header bytes so updating the port cannot
    # accidentally reuse dependencies prepared from a different source revision.
    result['port_inputs'] = {
        str(path.relative_to(root)):sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest()
        for path in [root/'dependencies.json', *sorted((root/'patches').rglob('*'))] if path.is_file()
    }
    return result

def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--verify', action='store_true', help='check a previously prepared checkout has not changed')
    args = parser.parse_args()
    target=root/'gekko'
    stamp=target/'.git/tos-prepare.json'
    if args.verify:
        if not stamp.is_file():
            raise SystemExit('Unverified dependency checkout. Use a fresh clone of the port to prepare it.')
        if json.loads(stamp.read_text()) != state():
            raise SystemExit('Prepared source differs from recorded inputs. Use a fresh clone; no changes overwritten.')
        print('Pinned source and applied patches verified.')
        return
    if target.exists():
        raise SystemExit("gekko/ already exists. Use a fresh checkout to avoid overwriting local edits.")
    run('git','clone','https://github.com/Producdevity/gekko-recomp.git',str(target))
    run('git','checkout','--detach',pins['gekko'],cwd=target)
    run('git','submodule','update','--init','--recursive',cwd=target)
    starlet=target/'third_party/starlet'
    for directory, name in [(target,'gekko'),(starlet,'starlet'),(target/'third_party/sbc-port-overlay','overlay')]:
        if name=='starlet':
            run('git','checkout','--detach',pins[name],cwd=directory)
            run('git','submodule','update','--init','--recursive',cwd=directory)
        patch=root/'patches'/f'{name}-port.patch'
        apply(directory,patch)
        if name=='starlet':
            apply(directory,root/'patches/starlet-official-11-15.patch')
        extra=root/'patches/extra'/name
        if extra.is_dir():
            shutil.copytree(extra,directory,dirs_exist_ok=True)
    stamp.write_text(json.dumps(state(),sort_keys=True,indent=2)+'\n')
    print('Source dependencies prepared and pinned inputs verified.')

if __name__=='__main__':
    main()
