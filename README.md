# SIPR Wafer Turnaround

SpaceX has a goal for a cognizant sun and an interplanetary humanity. To aid in the advancement of those goals and to enhance maintenance and relaunch turnaround, this plug-in was designed to make the process more efficient.

A ship that can be inspected, cleared, and flown again is part of that work. Heat-shield wafers are on the critical path. This plug-in takes the manufacturer’s recorded width degradation pattern and the thickness no-go spec, and it prints a maintenance sheet a crew can walk: which wafers are operational, which have about 10 runs left, which have about 5, and which must be replaced before the next launch. Off-spec wafers are listed with row, bay, station, and clock, nose to aft and belly first, so the turnaround is not spent hunting tiles.

Author: Marcus Scott Okutsu · Independent researcher · Fresno, California  
Program: SIPR · Quadratic Relativity

This is an independent constitutive plug-in. It is not a SpaceX product, it does not speak for SpaceX, and the numbers in the demo are stand-ins, not flight limits. The host keeps the real pattern, the real no-go, and the decision to fly.

## What you record

1. **Manufacturer width degradation pattern.** A series of `(runs, width)` points. Runs increase. Width is strictly monotonic. The last point is the end of the recorded pattern.
2. **Thickness no-go.** Nominal thickness, and the thickness at or below which the wafer is no-go.
3. **Each wafer.** Current width, current thickness, flights already flown, and where it sits: row, bay, axial station, clock from the windward centerline.

## How the buckets are calculated

Current width is placed on the manufacturer pattern. That is the pattern life already used. Thickness then formulates the remaining runs:

```
pattern runs left = pattern end − runs at the current width
margin            = (thickness − no-go) / (nominal − no-go)
runs left         = pattern runs left × margin
```

Margin is 0 at or below the no-go, and it does not exceed 1. A width past the last pattern point has no pattern runs left.

| Bucket | When |
|---|---|
| Immediate replacement | Thickness is no-go, width is past the pattern, or formulated life is gone |
| 5 runs left | Formulated life is about 5 runs or less |
| 10 runs left | Formulated life is about 10 runs or less |
| Operational | More than 10 formulated runs |

The ship takes the worst wafer. If any wafer is short of operational, the sheet says to schedule maintenance on that window.

The departure of current width from the pattern, at the flights already flown, is posted through the SIPR residual step (same four-map ledger as [sipr-meteo-residual-engine](https://github.com/marcusokutsu-blip/sipr-meteo-residual-engine)). That step does not replace the formulation above. Four maps. No fifth face. Software only.

## Build

`g++` with C++17 is enough.

```sh
make test demo
```

`test` locks the residual step to the published SIPR cases. `demo` prints a full maintenance report and checks the four buckets.

## Call

```c
#include "sipr_wafer.h"

SiprShipScan* scan = sipr_ship_scan_create(NULL);

SiprPatternPoint pattern[] = {
    {0.0, 250.00},
    {40.0, 249.80},
    {80.0, 249.40},
    {100.0, 249.20},
};
sipr_ship_scan_set_width_pattern(scan, pattern, 4);
sipr_ship_scan_set_thickness_nogo(scan, 30.0, 27.50);

SiprWaferSeat seat{};
/* wafer_id, row, bay, station_m, clock_deg, flights_flown, width_mm, thickness_mm */
sipr_ship_scan_push(scan, &seat);

sipr_ship_report_fprint(scan, stdout);
sipr_ship_scan_destroy(scan);
```

The shared library is `build/libsipr_tps_wafer.so`. The header is `include/sipr_wafer.h`.

## Demo

Stand-in pattern: 250.00 mm new, wearing to 249.20 mm at 100 runs. Stand-in thickness no-go: 27.50 mm under a 30.00 mm nominal. Not a vehicle specification.

The ship on that sheet is **schedule maintenance — immediate**.

```
OFF SPEC WALK
  1. W-1603  row 19 bay 2  sta 24.20 m  clock +8.0° starboard   thickness NO-GO
  2. W-1844  row 22 bay 5  sta 28.80 m  clock +16.0° starboard  width PAST PATTERN

W-1603  width still had 80 pattern runs; thickness 27.40 mm is under the no-go → replace
W-1844  width 249.05 mm is past the pattern; thickness still above no-go → replace
W-1206  pattern says 5 runs, thickness margin 1.00 → 5 runs
W-0707  pattern says 10 runs, thickness margin 0.50 → 5 runs
W-0611  pattern says 10 runs, thickness at nominal → 10 runs
W-0902  pattern says 20 runs, thickness margin 0.50 → 10 runs
W-0102, W-0308, W-2101  operational
```

## Layout

```
include/sipr_residual.hpp   residual step, locked to the meteorological crate
include/sipr_wafer.h        C ABI
src/sipr_wafer.cpp          pattern placement, no-go formulation, report
src/demo_main.cpp           stand-in ship
src/residual_test.cpp       residual lock
docs/SIPR_SpaceX_heatshield_wafer.md
```

## House rules

Given first. Constitutive second. Open named. No fifth face. Software paths only. The host owns the aerothermal truth, the recorded pattern, and the no-go.

## License

MIT. Copyright (c) 2026 Marcus Scott Okutsu.
