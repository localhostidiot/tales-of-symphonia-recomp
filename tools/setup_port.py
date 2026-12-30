#!/usr/bin/env python3
"""Stage a source-only ARM64 port with your own local GameCube ISO."""
import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PORT = "tales"
TITLE, GAME_ID, TARGET, FOLDER = {
    "tales": ("Tales of Symphonia", "GQSEAF", "tales-symphonia", "tales-symphonia"),
    "robo": ("Custom Robo", "GXCE01", "custom-robo-starlet", "custom-robo-starlet"),
    "pk": ("PK Colosseum", "GC6E01", "pokemon-colosseum", "pk-colosseum"),
}[PORT]
ISO_SIZE = 1459978240

def fail(message):
    raise SystemExit(message)

def run(*args, cwd=ROOT):
    print("+", " ".join(map(str, args)), flush=True)
    subprocess.run([str(a) for a in args], cwd=cwd, check=True)

def validate_disc(path, number):
    if not path.is_file() or path.stat().st_size != ISO_SIZE:
        fail(f"{path}: expected full-size raw GameCube ISO ({ISO_SIZE} bytes). Convert your own RVZ/GCM to ISO if needed.")
    with path.open("rb") as f:
        header = f.read(32)
    if (header[:6] != GAME_ID.encode() or header[6:8] != bytes([number, 0])
            or header[28:32] != bytes.fromhex("c2339f3d")):
        fail(f"{path}: expected USA {GAME_ID}, revision 0, disc {number + 1}.")
    print(f"Disc {number + 1} header/size OK (not a full integrity check).")

def validate_elf(path, shared=False):
    if not path.is_file():
        fail(f"Not found: {path}")
    with path.open("rb") as f:
        header = f.read(64)
    if (len(header) < 64 or header[:6] != b"\x7fELF\x02\x01"
            or struct.unpack_from("<H", header, 18)[0] != 183):
        fail(f"{path}: expected a 64-bit little-endian AArch64 ELF.")
    if struct.unpack_from("<H", header, 16)[0] not in ((3,) if shared else (2, 3)):
        fail(f"{path}: expected {'shared library' if shared else 'executable'}.")
    print(f"ARM64 ELF header OK: {path}")

def prepared_tales():
    directory = ROOT / "gekko"
    if not directory.exists():
        run(sys.executable, ROOT / "tools/prepare.py")
        return
    run(sys.executable, ROOT / "tools/prepare.py", "--verify")

def build(args):
    if platform.system() != "Linux":
        fail("Use Linux (Ubuntu under WSL2 is OK), or supply --runtime.")
    native = platform.machine().lower() in ("aarch64", "arm64")
    if not native and not args.arm64_prefix and not args.toolchain:
        fail("Cross-building requires --arm64-prefix /path/to/arm64/development/prefix or --toolchain. See README.")
    for tool in ("git", "cmake", "ninja"):
        if not shutil.which(tool):
            fail(f"Missing build tool: {tool}. See README prerequisites.")
    if PORT == "tales":
        prepared_tales()
    else:
        run(sys.executable, ROOT / "tools/prepare.py")
    from hashlib import sha256
    toolchain = args.toolchain or (None if native else ROOT / 'cmake/arm64-linux-gnu.cmake')
    signature = (str(toolchain), str(args.arm64_prefix), args.zyperos_save_states, platform.machine(), os.environ.get("CC", ""),
                 os.environ.get("CXX", ""), os.environ.get("CFLAGS", ""), os.environ.get("CXXFLAGS", ""))
    key = sha256(repr(signature).encode() + (toolchain.read_bytes() if toolchain else b"")).hexdigest()[:12]
    build_dir = ROOT / ("build-easy-arm64-" + key)
    config = ["cmake", "-S", ROOT, "-B", build_dir, "-G", "Ninja",
              "-DCMAKE_BUILD_TYPE=Release",
              "-DTOS_ZYPEROS_STATE=" + ("ON" if args.zyperos_save_states else "OFF")]
    if toolchain:
        config.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain}")
    if args.arm64_prefix:
        config.append(f"-DPORT_ARM64_PREFIX={args.arm64_prefix}")
    run(*config)
    run("cmake", "--build", build_dir, "--target", TARGET, "--parallel", args.jobs)
    return build_dir / TARGET

def copy_file(source, target, executable=False):
    shutil.copyfile(source, target)
    if executable and os.name != "nt":
        target.chmod(0o755)

LAUNCH = r"""#!/bin/sh
set -eu
ports=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
@ROOT@
saves="$root/saves"
cd "$root"
test -x "./@TARGET@" && test -r "./@DISC@" && test -r "./@CFG@" || {
    printf '%s\n' 'Missing locally built game runtime, config or disc. See README.' >&2
    exit 1
}
mkdir -p "$saves" "$root/cache"
@EXTRA@
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-alsa}" SDL_JOYSTICK_HIDAPI=0
export GCRT_VI=lock MESA_SHADER_CACHE_DIR="$root/cache" XDG_CACHE_HOME="$root/cache"
exec "./@TARGET@" "$root/@DISC@" "$saves" "$root/cache" --draw-rate 30 >"$root/last-run.log" 2>&1
"""

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disc", type=Path, required=True, help="your USA revision 0 raw ISO")
    if PORT == "tales":
        p.add_argument("--disc2", type=Path, help="optional original US disc 2")
    p.add_argument("--output", type=Path, required=True,
                   help="new local staging directory outside repo; never overwrites")
    p.add_argument("--runtime", type=Path, required=PORT == "pk",
                   help="existing locally built ARM64 executable instead of building")
    if PORT != "pk":
        p.add_argument("--jobs", type=int, default=4)
        p.add_argument("--arm64-prefix", type=Path)
        p.add_argument("--toolchain", type=Path)
    if PORT == "pk":
        p.add_argument("--config", required=True, type=Path,
                       help="colosseum.cfg from the same local build")
        p.add_argument("--overlay", type=Path,
                       help="optional matching local ARM64 controller overlay shim; RG28XX only")
    if PORT == "robo":
        p.add_argument("--fonts", type=Path,
                       help="optional folder containing the three pinned Dolphin replacement font files")
    p.add_argument("--device", choices=["generic", "gkd-pixel2", "rg28xx"], default="generic",
                   help="select the controller defaults for your handheld")
    p.add_argument("--layout", choices=["muos", "zyperos", "paperplane", "portable"],
                   help="SD layout; defaults to muOS for RG28XX, ZyperOS for GKD and portable otherwise")
    p.add_argument("--zyperos-save-states", action="store_true", help="experimental ZyperOS checkpoint build; opt-in only")
    p.add_argument("--check", action="store_true", help="validate inputs; no build, copy or download")
    args = p.parse_args()
    for name, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, name, value.expanduser().resolve())
    output = args.output
    layout = args.layout or {"rg28xx": "muos", "gkd-pixel2": "zyperos", "generic": "portable"}[args.device]
    if args.zyperos_save_states and (args.device != "gkd-pixel2" or layout != "zyperos"):
        fail("--zyperos-save-states currently requires the GKD Pixel 2 and ZyperOS layout.")
    if args.zyperos_save_states and args.runtime:
        fail("Build the opt-in checkpoint variant locally; --runtime cannot verify its compile mode.")
    if output == ROOT or ROOT in output.parents or output.exists():
        fail("Choose a new staging directory outside the source repository.")
    if not output.parent.is_dir():
        fail("Create the staging directory's parent first.")
    validate_disc(args.disc, 0)
    disc2 = getattr(args, "disc2", None)
    if disc2:
        validate_disc(disc2, 1)
    if args.runtime:
        validate_elf(args.runtime)
    if PORT == "pk":
        if not args.config.is_file() or not args.config.stat().st_size:
            fail("Supply matching nonempty local colosseum.cfg.")
        if args.overlay:
            if args.device != "rg28xx":
                fail("--overlay is only for --device rg28xx; do not preload it on GKD.")
            validate_elf(args.overlay, shared=True)
    if PORT != "pk":
        if args.jobs < 1:
            fail("--jobs must be positive.")
        if args.toolchain and not args.toolchain.is_file():
            fail("Toolchain file not found.")
        if args.arm64_prefix and not args.arm64_prefix.is_dir():
            fail("ARM64 development prefix not found.")
    if PORT == "robo" and args.fonts:
        for name in ("font_western.bin", "font_japanese.bin", "font-licenses.txt"):
            if not (args.fonts / name).is_file():
                fail(f"Missing local replacement font file: {name}")
    if args.check:
        print("Input check complete. Nothing copied, built or downloaded.")
        return
    runtime = args.runtime or build(args)
    validate_elf(runtime)
    needed = args.disc.stat().st_size + (disc2.stat().st_size if disc2 else 0)
    needed += runtime.stat().st_size + 16 * 1024 * 1024
    if shutil.disk_usage(output.parent).free < needed:
        fail("Not enough free space for the new staging directory.")
    # Never write to an existing port or save directory.
    output.mkdir()
    if layout == "muos":
        # muOS scans ROMS/PORTS but PortMaster payloads belong in root ports.
        launches = output / "ROMS" / "PORTS"
        payloads = output / "ports"
        root_line = 'root="$ports/../../ports/' + FOLDER + '"'
    elif layout in ("zyperos", "paperplane"):
        launches = payloads = output / "Roms" / ("Ports" if layout == "zyperos" else "PORTS")
        root_line = 'root="$ports/' + FOLDER + '"'
    else:
        launches = payloads = output / "Ports"
        root_line = 'root="$ports/' + FOLDER + '"'
    # Resolve absolute data path before changing cwd, including the split layout.
    root_line += '\nroot=$(CDPATH= cd -- "$root" && pwd -P)'
    root = payloads / FOLDER
    root.mkdir(parents=True)
    launches.mkdir(parents=True, exist_ok=True)
    if PORT == "robo":
        (root / "bin").mkdir()
        copy_file(runtime, root / "bin" / TARGET, True)
        launcher = launches / "Custom Robo.sh"
        code = (ROOT / "ports" / "Custom Robo.sh").read_text()
        code = code.replace('root="$ports/custom-robo-starlet"', root_line)
        if layout != "zyperos" or args.device != "gkd-pixel2":
            # Do not apply the RK3326 clock profile on other OS/hardware.
            code = code.replace("set -eu", "set -eu\nexport CR_CPU_PROFILE=original CR_MEMORY_PROFILE=original", 1)
        launcher.write_bytes(code.encode())
        if os.name != "nt":
            launcher.chmod(0o755)
        copy_file(args.disc, root / "game.iso")
        fonts = root / "sys"
        if args.fonts:
            fonts.mkdir()
            for name in ("font_western.bin", "font_japanese.bin", "font-licenses.txt"):
                copy_file(args.fonts / name, fonts / name)
        run(sys.executable, ROOT / "tools/fetch_fonts.py", fonts)
    else:
        copy_file(runtime, root / TARGET, True)
        if PORT == "tales":
            copy_file(args.disc, root / "disc1.iso")
            if disc2:
                copy_file(disc2, root / "disc2.iso")
            copy_file(ROOT / "disc1.cfg", root / "disc1.cfg")
            disc, cfg = "disc1.iso", "disc1.cfg"
            extra = 'unset GCRT_TOS_NEXT_DISC\nif [ -r "$root/disc2.iso" ]; then export GCRT_TOS_NEXT_DISC="$root/disc2.iso"; fi'
        else:
            copy_file(args.disc, root / "disc.iso")
            copy_file(args.config, root / "colosseum.cfg")
            disc, cfg, extra = "disc.iso", "colosseum.cfg", ""
            if args.overlay:
                copy_file(args.overlay, root / "controller-overlay.so")
                extra = ('export SPO_CONFIG="$root/overlay.ini" SPO_PORT_NAME="PK Colosseum"\n'
                         'export LD_PRELOAD="$root/controller-overlay.so${LD_PRELOAD:+:$LD_PRELOAD}"')
        if args.device == "gkd-pixel2":
            extra += "\nexport SDL_GAMECONTROLLERCONFIG='19000000010000000221000000010000,gkd_pixel2_joypad,a:b0,b:b1,x:b3,y:b2,back:b8,start:b9,leftshoulder:b4,rightshoulder:b5,dpup:b10,dpdown:b11,dpleft:b12,dpright:b13,lefttrigger:b6,righttrigger:b7,-lefty:b10,+lefty:b11,-leftx:b12,+leftx:b13,crc:d243,platform:Linux,'"
            if PORT == "pk":
                extra += "\nexport GCRT_PIXEL2=1"
            elif PORT == "tales":
                extra += "\nexport TOS_PIXEL2_LABELS=1"
        elif args.device == "rg28xx" and PORT == "tales":
            extra += "\nexport TOS_RG28XX_REMAP=1"
        # Tales already emits native 30 Hz scenes: the generic nonzero draw limiter
        # rejects every other frame. The tested public default uses original cadence.
        launcher = LAUNCH.replace("--draw-rate 30", "--draw-rate 0") if PORT == "tales" else LAUNCH
        for name, value in (("ROOT", root_line), ("TARGET", TARGET), ("DISC", disc),
                            ("CFG", cfg), ("EXTRA", extra)):
            launcher = launcher.replace("@" + name + "@", value)
        launch_path = launches / (TITLE + ".sh")
        launch_path.write_bytes(launcher.encode())
        if os.name != "nt":
            launch_path.chmod(0o755)
    print(f"Staged {TITLE} at {output} (layout: {layout})")
    if layout == "portable":
        print("Copy contents of Ports to your configured Ports directory, preserving launcher and data folder together.")
    else:
        print("Copy the CONTENTS of this staging directory to the SD card's games partition root; preserve both directory paths.")
    print("Never overwrite an existing port or saves without backing up.")
    print("First launch translates your own game locally; allow space for caches and saves.")
    if args.zyperos_save_states:
        print("Experimental ZyperOS checkpoint build selected. Manually add Tales of Symphonia.sh to ZyperOS/portstates.txt only on compatible firmware. Start a fresh game, not an old process checkpoint.")
    print("Keep this staged folder, discs, executable and saves private. Do not publish them.")

if __name__ == "__main__":
    main()
