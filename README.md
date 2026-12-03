# Hanoi Traffic Lab V6 – GPU rendering

Build on Windows with existing vcpkg setup: `powershell -ExecutionPolicy Bypass -File .\build.ps1`. Copy `hanoi.map` from V5.2 or run `python fetch_map.py`, then run `.\build\Release\traffic.exe`. For a quick offline test run `.\build\Release\traffic.exe --gui demo.map`.

V6 replaces the per-frame CPU raster overlay and full image upload with GPU textured quads through Raylib/OpenGL. A single sprite atlas is created at startup; static map rasterization is still performed once on CPU then cached in VRAM. The renderer uses viewport rejection, zoom-dependent vehicle visibility, finite coordinate checks, snapshot ID validation and explicit batch flush every 256 accepted quads. Zoom in to see individual cars; overview uses road density. Signals use the same simulation phase as before. No custom GLSL, VBO instancing, CL/GL sharing or tile cache is implemented in this release. CPU still constructs draw commands and interpolates positions.

Validation: Linux Release CPU-only build and 100-tick demo at density 30: sequential and OpenMP 6 threads each retained 191/191 cars, 14409 movements, checksum 3893156058242126356. GUI and OpenCL were not compiled or tested in this environment; Windows test is required. No claim of fixed rendering or improved FPS until measured. Previous notes below are historical.

---

# V5.2 – Hanoi Traffic Lab: raster overlay and directional signals

## Changes
- Static map uses existing CPU raster texture. Dynamic road congestion, vehicle shapes and signal markers now also use a CPU raster overlay, uploaded once per frame. No DrawRectanglePro/DrawLineEx for map geometry. MSAA disabled. Labels flushed separately.
- At overview zoom (<0.45 pixels/metre), blue signals indicate active vertical axis; orange indicates active horizontal axis. Zoom in for red/green lamps on each incoming road. Each lamp uses phase[node] == axis[last_cell] (same condition as simulation). Signals ON/OFF button isolates this layer. Simulated two-axis signal model, not real Hanoi signal plans.
- Rendering-only changes; simulation and kernels unchanged. CPU raster work is outside headless benchmark. CPU overlay may reduce live FPS on dense maps.

## Run on Windows
Reuse hanoi.map from V5.1, then run build.ps1 and build/Release/traffic.exe. No new dependencies. Fresh build directory recommended. Existing data format unchanged.

## Verification
CPU-only build, demo.map sequential/OpenMP 4 threads, 100 ticks, 30% density, fixed policy: both 191 vehicles conserved, 14409 moves, checksum 3893156058242126356. Raster test passed. Windows Raylib and NVIDIA OpenCL simulation were not tested here. The exact cause of the original rendering artifact is not confirmed.

---

# Hanoi Traffic Lab V5 - Sample A

Windows native C++17 / Raylib / OpenMP / OpenCL 1.2. Target: i7-10750H (6C/12T), Quadro RTX 4000 Max-Q, optional Intel UHD. Existing CMake/VS 2022/vcpkg installation is reused. No new third-party Python packages required.

## Run (PowerShell, one command at a time)

1. Extract to `C:\Dev\ParallelTrafficSimulator_V5` and `cd` there.
2. `python fetch_map.py` downloads OSM data and writes `hanoi.map` plus raw JSON cache. Default bbox 21.005,105.815,21.055,105.875 (south,west,north,east), central Hanoi. The Overpass service is external and may be busy. If it fails, retry later or export the same query as JSON and run `python fetch_map.py --json path/to/export.json`. To reduce size, use `--bbox 21.020,105.835,21.040,105.860`. The map is not bundled because the build environment cannot access Overpass.
3. `powershell -ExecutionPolicy Bypass -File .\build.ps1`
4. ` .\build\Release\traffic.exe` (run from the project root). Or use `run_gui.bat` to download missing data and build automatically if needed.
5. Optional offline **synthetic test only**: ` .\build\Release\traffic.exe --gui demo.map`. This is not Hanoi. There is no silent fake-map fallback.

Wheel = zoom at cursor; right mouse drag = pan; Space = pause. Buttons choose backend, fixed/adaptive lights, density, CPU threads, GPU group size, speed, congestion overlay and fit view. Changing simulation configuration resets with deterministic seed 42. Road names are displayed when there is enough screen space; Arial on Windows is used for Vietnamese characters. UI labels are English to avoid missing font glyphs. The static vector map is cached to a texture; traffic and labels render separately. Map data persists locally and does not require network after downloading.

## Benchmark and validation

`python benchmark.py --ticks 100 --repeat 2 --densities 10,30`

Add `--intel` to test Intel GPU, or `--cpu-only` to exclude GPU. For Linux headless build use `cmake -S . -B build -DENABLE_GPU=OFF -DENABLE_GUI=OFF`, `cmake --build build`, and `python benchmark.py --exe build/traffic --map demo.map --cpu-only`. The first run of each configuration is excluded from the median; initialization and kernel compilation are excluded from compute timing. GPU buffers stay resident between ticks in headless mode; a final snapshot transfers data for validation. GUI snapshots once per tick for rendering, so GUI timing is not comparable to headless benchmark. Report end-to-end batch time and separately summed kernel time. GPU efficiency is not calculated as if GPU work-items were CPU cores. Each run verifies vehicle count, movement count and checksum against sequential. No fabricated GPU data.

## Model

OSM directed road graph built from actual node IDs and coordinates, respecting basic oneway and access tags. Road segments divided into ~8 m cells; two-way roads use separate directed lanes. Terminal cells choose an allowed outgoing edge with a deterministic hash of vehicle ID and time, avoiding immediate reversal when alternatives exist. At tagged traffic signals, incoming directions are classified into two approximate phases. The adaptive policy uses occupancy near intersections. Three stages: lights, movement proposals, conflict resolution/commit. CSR lists encode outgoing targets and incoming candidates. Each occupied cell proposes at most one target, only if empty in current snapshot; target chooses lowest-index proposer, source clears only when it won. Ping-pong state buffers preserve consistency; CPU and GPU implement same integer rules. Each vehicle has a persistent ID, so rendering interpolates between its previous and current positions instead of animating unrelated dots. Visual interpolation is a straight line over one graph transition. Traffic color uses exponentially smoothed cell occupancy, not real traffic measurements.

## Limitations

Prototype, not traffic engineering calibration. It is one simulated lane per directed segment; no lane changes, traffic speed limits, turn-restriction relations, OD routing or detailed signal timing from authorities. Short segments can distort effective speed; crossings use simplified orientation phases and collision arbitration at shared target cells, not full geometric conflict detection. No entry/exit demand or real-time traffic. Dead-end directed subgraphs are pruned; disconnected components may remain. No vehicle spawn/despawn during a run. Water/park polygons are closed OSM ways only, not multipolygon relations, so some geographic areas may be absent. No building footprints in this first map version. Rendering target 60 FPS is not guaranteed. UI and OpenCL runtime not tested here on Windows, only CPU build/validation and kernel syntax. OSM download and geometry not verified on live Hanoi data in this environment.

Map attribution: © OpenStreetMap contributors, ODbL, https://www.openstreetmap.org/copyright. No OSM map data bundled except separately marked synthetic demo (not derived from OSM).

## V5.1 rendering fix
Use the existing hanoi.map from V5 for a quick test. Run `python fetch_map.py` to refresh the map with building footprints (requires network). Then run `powershell -ExecutionPolicy Bypass -File .\build.ps1` and `.\build\Release\traffic.exe` from this folder. See V5_1_FIX.txt for limitations and tests. Existing benchmark commands remain unchanged. The CPU raster map is cached as one texture; dynamic overlay and vehicles use bounded batches. No live traffic data.
