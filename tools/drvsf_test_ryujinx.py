#!/usr/bin/env python3
"""Boot Driver SF Switch NRO (drvsf-nx.nro) in Ryujinx 1.3.3 for automated bring-up testing."""
import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PARENT = ROOT.parent
RYU_DIR = PARENT.parent / "Ryujinx 1.3.3"
RYU_EXE = RYU_DIR / "Ryujinx.exe"
ASSETS_DIR = PARENT / "app" / "assets"
NRO_SRC = ROOT / "out" / "drvsf-nx.nro"
DKSH_CACHE = PARENT / "out" / "deko_d2ezvj95" / "package" / "deko3d_shaders.bin"
RUN_DIR = ROOT / "out" / "ryu_run"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seconds", type=int, default=45)
    ap.add_argument("--nro", type=Path, default=NRO_SRC)
    args = ap.parse_args()

    if not args.nro.exists():
        sys.exit(f"NRO not found: {args.nro}")
    if not RYU_EXE.exists():
        sys.exit(f"Ryujinx not found: {RYU_EXE}")

    sd_root = RUN_DIR / "sdcard"
    sd_dsf = sd_root / "switch" / "drvsf-nx"
    sd_dsf.mkdir(parents=True, exist_ok=True)
    nro_dst = sd_dsf / "drvsf-nx.nro"
    shutil.copyfile(args.nro, nro_dst)
    # Ryujinx CLI launch resolves GetExecutableFolder() to sdmc:/, so stage game_root & cache at both sdmc:/ and sdmc:/switch/dsfnx/
    for target_dir in (sd_root, sd_dsf):
        if DKSH_CACHE.exists():
            dksh_dst = target_dir / "deko3d_shaders.bin"
            if not dksh_dst.exists() or dksh_dst.stat().st_size == 0:
                shutil.copyfile(DKSH_CACHE, dksh_dst)
        game_root = target_dir / "game_root"
        if not game_root.exists():
            subprocess.run(["cmd", "/c", "mklink", "/J", str(game_root), str(ASSETS_DIR)], check=True)

    # Junction bis -> %APPDATA%\Ryujinx\bis (installed Switch firmware & system fonts)
    bis_dst = RUN_DIR / "bis"
    bis_src = Path(os.environ.get("APPDATA", "")) / "Ryujinx" / "bis"
    if not bis_dst.exists() and bis_src.exists():
        subprocess.run(["cmd", "/c", "mklink", "/J", str(bis_dst), str(bis_src)], check=True)

    # Config.json + prod.keys
    cfg_src = PARENT / "out" / "ryu_test" / "Config.json"
    cfg_dst = RUN_DIR / "Config.json"
    if cfg_src.exists():
        cfg_dst.write_text(cfg_src.read_text(encoding="utf-8").replace('"PromptAtStartup"', '0'), encoding="utf-8")
    sys_dir = RUN_DIR / "system"
    sys_dir.mkdir(exist_ok=True)
    key_dst = sys_dir / "prod.keys"
    if not key_dst.exists():
        shutil.copyfile(RYU_DIR / "prod.keys", key_dst)

    log_path = ROOT / "out" / "ryujinx.log"
    print(f"Launching Ryujinx for {args.seconds}s: {nro_dst}")
    t0 = time.time()
    with open(log_path, "wb") as logf:
        proc = subprocess.Popen([str(RYU_EXE), "-r", str(RUN_DIR), str(nro_dst)], cwd=str(RYU_DIR), stdout=logf, stderr=subprocess.STDOUT)
        try:
            proc.wait(timeout=args.seconds)
        except subprocess.TimeoutExpired:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
    dt = time.time() - t0
    print(f"Ryujinx exited/stopped after {dt:.1f}s (rc={proc.returncode})")

    # Print any logs created by dsfnx on the virtual SD card
    for base_dir in (sd_root, sd_dsf):
        logs_dir = base_dir / "logs"
        if logs_dir.exists():
            logs = sorted(logs_dir.glob("renut_*.log"))
            if logs:
                latest = logs[-1]
                print(f"=== {latest.relative_to(sd_root)} (tail 45) ===")
                lines = latest.read_text(encoding="utf-8", errors="ignore").splitlines()
                for ln in lines[-45:]:
                    print(" ", ln)
        for err_sub in ("rex_crash.log", "rex_stderr.log", "logs/rex/rex_crash.log", "logs/rex/rex_stderr.log"):
            ep = base_dir / err_sub
            if ep.exists() and ep.stat().st_size > 0:
                print(f"=== {ep.relative_to(sd_root)} ===")
                print(ep.read_text(encoding="utf-8", errors="ignore")[:2000])

if __name__ == "__main__":
    main()
