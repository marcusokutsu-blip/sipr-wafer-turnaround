WORKING NOTE — HEAT-SHIELD WAFER WORK LIFE

Width degradation pattern, formulated against the thickness no-go

3 December 2026

Author. Marcus Scott Okutsu · Independent researcher · Clovis, California

Repository. https://github.com/marcusokutsu-blip/sipr-wafer-turnaround

Parent. SIPR meteorological residual engine. Locked NASA / SpaceX meteorological note, 29 October 2026.

House rules. Given first. Constitutive second. Open named. No fifth face. Software paths only. Pattern and no-go stay host records. No flight limits invented here.

1. Purpose

Maintenance buckets for a ship of wafers.
The host brings the manufacturer width degradation pattern and the thickness no-go spec.
The plug-in places the current width on that pattern, then formulates the remaining runs against the thickness no-go.
It prints immediate replacement, 5 runs left, 10 runs left, or operational, and a walk order for the wafers that are actually no-go or past the pattern.

This tree does not ship SpaceX data and does not speak for SpaceX.

2. Given host objects

- Manufacturer pattern. Two or more recorded points `(runs, width)`. Runs increase. Width is strictly monotonic. The last point is the end of the recorded pattern.
- Thickness no-go. Nominal thickness, and the thickness at or below which the wafer is no-go.
- Per wafer: current width, current thickness, flights flown, row, bay, station, clock.

The demo pattern (250.00 mm at 0 runs down to 249.20 mm at 100 runs) and the demo no-go (27.50 mm under 30.00 mm) are stand-ins so the report can be read. They are not a vehicle specification.

3. Constitutive map

Place the current width on the pattern by inverse interpolation. That station is the pattern life already used.

```
pattern runs left = pattern end runs − runs at the current width
margin            = (thickness − no-go) / (nominal − no-go)
runs left         = pattern runs left × margin
```

Margin is 0 at or below the no-go, and it does not exceed 1. A width past the last pattern point has no pattern runs left.

Width departure from the pattern at the flights already flown is the model residual on map Id. Thickness against the no-go is map Tau. TauC is the composition. Not a fifth constructor. The residual step is unchanged. The bucket uses the formulation above, not an external skill score.

4. Ship

Immediate if thickness is no-go, width is past the pattern, the step leaves the safety ceiling, or formulated runs are gone.
Otherwise 5 runs, 10 runs, or operational above 10.
The ship takes the worst wafer.
The off-spec walk lists only thickness no-go and width past the pattern, station down the ship, then clock out from the belly.

5. Status

Report prints from the pattern and the no-go. Residual step remains locked to `src/lib.rs`.
Real patterns, real no-go specs, and any decision to pull a ship stay with the host program.

Clovis, California

3 December 2026

M. S. O.
