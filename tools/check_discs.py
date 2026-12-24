#!/usr/bin/env python3
"""Check the GameCube disc header locally; no data is uploaded."""
import pathlib,sys,struct
if len(sys.argv) not in (2,3):
    raise SystemExit("Usage: check_discs.py DISC1.iso [DISC2.iso]")
for index,name in enumerate(sys.argv[1:]):
    with pathlib.Path(name).open("rb") as file:
        data=file.read(32)
    if (len(data)!=32 or data[:6]!=b"GQSEAF" or data[6]!=index or data[7]!=0
        or struct.unpack(">I",data[28:32])[0]!=0xC2339F3D):
        raise SystemExit(f"Disc {index+1}: expected US GQSEAF revision 0, appropriate disc number, raw GameCube ISO.")
    print(f"Disc {index+1}: correct header (not a full-image integrity check).")
