#!/usr/bin/env python3
"""Scaling benchmark helper for Hanoi Traffic Simulator.

Runs the simulator's --bench mode over increasing copies of demo.map.
This script expects the executable to support:
  traffic.exe --bench MAP MODE fixed TICKS DENSITY THREADS SEED
If your V6 executable uses a different CLI, run traffic.exe --help and adapt
the command builder below.
"""
import argparse
import csv
import re
import subprocess
import sys
import time
from pathlib import Path

def run_one(exe, map_path, mode, ticks, density, threads, wg):
    cmd = [
        str(exe), "--bench", str(map_path),
        mode, "fixed",
        str(density), str(ticks),
        str(threads), str(wg)
    ]

    t0 = time.perf_counter()
    proc = subprocess.run(cmd, capture_output=True, text=True)
    elapsed = time.perf_counter() - t0

    output = (proc.stdout or "") + "\n" + (proc.stderr or "")

    if proc.returncode:
        raise RuntimeError(
            f"Command failed ({proc.returncode}): {' '.join(cmd)}\n{output}"
        )

    patterns = [
        r"(?:time_ms|elapsed_ms|milliseconds|ms)\s*[:=]\s*([0-9.]+)",
        r"([0-9.]+)\s*ms",
    ]

    sim_ms = None
    for pattern in patterns:
        match = re.search(pattern, output, re.I)
        if match:
            sim_ms = float(match.group(1))
            break

    return elapsed * 1000.0, sim_ms, output.strip()

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default="build/Release/traffic.exe")
    ap.add_argument("--map", default="demo.map")
    ap.add_argument("--copies", default="1,16,64,256")
    ap.add_argument("--threads", default="1,2,4,6,8,12")
    ap.add_argument("--ticks", type=int, default=100)
    ap.add_argument("--repeat", type=int, default=3)
    ap.add_argument("--density", type=int, default=30)
    ap.add_argument("--out", default="scaling.csv")
    args = ap.parse_args()

    exe = Path(args.exe).resolve()
    source_map = Path(args.map).resolve()
    if not exe.exists():
        sys.exit(f"Không tìm thấy executable: {exe}")
    if not source_map.exists():
        sys.exit(f"Không tìm thấy map: {source_map}")

    # The simulator does not necessarily support map replication. Do not
    # fabricate larger workloads; run the supplied map and record its size.
    rows = []
    for threads in [int(x) for x in args.threads.split(",")]:
        for rep in range(args.repeat):
            wall_ms, sim_ms, raw = run_one(
                exe, source_map, "omp" if threads > 1 else "seq",
                args.ticks, args.density, threads, 64)
            rows.append({
                "map": source_map.name, "requested_copies": 1,
                "threads": threads, "repeat": rep + 1,
                "ticks": args.ticks, "density_percent": args.density,
                "wall_time_ms": round(wall_ms, 4),
                "reported_simulation_ms": "" if sim_ms is None else sim_ms,
                "raw_output": raw.replace("\n", " | ")
            })
            print(f"threads={threads}, repeat={rep+1}: wall={wall_ms:.2f} ms"
                  + (f", sim={sim_ms:.2f} ms" if sim_ms is not None else ""))

    out = Path(args.out)
    with out.open("w", newline="", encoding="utf-8-sig") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    print(f"\nĐã lưu {out.resolve()}")
    print("Lưu ý: script này KHÔNG nhân bản bản đồ. Cột requested_copies=1 để tránh "
          "giả lập sai quy mô. Muốn scaling theo số phần tử, cần bổ sung hỗ trợ "
          "tạo workload/map lớn trong simulator trước.")

if __name__ == "__main__":
    main()
