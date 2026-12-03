// Maintenance buckets from a manufacturer width pattern, formulated against a thickness no-go.
// The pattern and the no-go in this file are stand-ins, not a vehicle spec.

#include "sipr_wafer.h"

#include <cstdio>
#include <cstring>

namespace {

void set_id(SiprWaferSeat* seat, const char* id) {
    std::snprintf(seat->wafer_id, sizeof(seat->wafer_id), "%s", id);
}

int expect(const SiprShipScan* scan, const char* id, int want) {
    const int got = sipr_ship_wafer_disposition(scan, id);
    if (got != want) {
        std::fprintf(stderr, "bucket mismatch %s got %d want %d\n", id, got, want);
        return 1;
    }
    return 0;
}

}  // namespace

int main() {
    SiprLifeParams params;
    sipr_life_params_default(&params);
    SiprShipScan* scan = sipr_ship_scan_create(&params);

    // Recorded manufacturer pattern: width wears down. End of pattern is 100 runs at 249.20 mm.
    const SiprPatternPoint pattern[] = {
        {0.0, 250.00},
        {40.0, 249.80},
        {80.0, 249.40},
        {100.0, 249.20},
    };
    if (sipr_ship_scan_set_width_pattern(scan, pattern, 4) != 0) {
        std::fprintf(stderr, "pattern rejected\n");
        return 1;
    }
    // Thickness no-go is a hard floor, not a symmetric tolerance.
    if (sipr_ship_scan_set_thickness_nogo(scan, 30.0, 27.50) != 0) {
        std::fprintf(stderr, "no-go rejected\n");
        return 1;
    }

    SiprWaferSeat seat{};

    set_id(&seat, "W-0102");
    seat.row = 1;
    seat.bay = 1;
    seat.station_m = 2.40;
    seat.clock_deg = 0.0;
    seat.flights_flown = 4;
    seat.width_mm = 250.00;
    seat.thickness_mm = 30.00;
    sipr_ship_scan_push(scan, &seat);

    set_id(&seat, "W-0308");
    seat.row = 4;
    seat.bay = 2;
    seat.station_m = 6.10;
    seat.clock_deg = -12.0;
    seat.flights_flown = 11;
    seat.width_mm = 249.90;
    seat.thickness_mm = 29.80;
    sipr_ship_scan_push(scan, &seat);

    set_id(&seat, "W-2101");
    seat.row = 26;
    seat.bay = 1;
    seat.station_m = 33.00;
    seat.clock_deg = 2.0;
    seat.flights_flown = 6;
    seat.width_mm = 249.95;
    seat.thickness_mm = 29.90;
    sipr_ship_scan_push(scan, &seat);

    // Pattern places this width at 90 runs. Thickness still at nominal → 10 runs.
    set_id(&seat, "W-0611");
    seat.row = 8;
    seat.bay = 3;
    seat.station_m = 11.20;
    seat.clock_deg = 24.0;
    seat.flights_flown = 20;
    seat.width_mm = 249.30;
    seat.thickness_mm = 30.00;
    sipr_ship_scan_push(scan, &seat);

    // Pattern says 20 runs left. Thickness margin 0.50 formulates that down to 10.
    set_id(&seat, "W-0902");
    seat.row = 11;
    seat.bay = 1;
    seat.station_m = 15.00;
    seat.clock_deg = 4.0;
    seat.flights_flown = 20;
    seat.width_mm = 249.40;
    seat.thickness_mm = 28.75;
    sipr_ship_scan_push(scan, &seat);

    // Pattern says 10 runs left. Thickness margin 0.50 formulates that down to 5.
    set_id(&seat, "W-0707");
    seat.row = 9;
    seat.bay = 4;
    seat.station_m = 12.80;
    seat.clock_deg = -6.0;
    seat.flights_flown = 40;
    seat.width_mm = 249.30;
    seat.thickness_mm = 28.75;
    sipr_ship_scan_push(scan, &seat);

    // Width at 95 pattern runs, thickness nominal → 5 runs.
    set_id(&seat, "W-1206");
    seat.row = 15;
    seat.bay = 6;
    seat.station_m = 19.50;
    seat.clock_deg = -30.0;
    seat.flights_flown = 30;
    seat.width_mm = 249.25;
    seat.thickness_mm = 30.00;
    sipr_ship_scan_push(scan, &seat);

    // Thickness at or under the no-go. Width pattern does not save it.
    set_id(&seat, "W-1603");
    seat.row = 19;
    seat.bay = 2;
    seat.station_m = 24.20;
    seat.clock_deg = 8.0;
    seat.flights_flown = 20;
    seat.width_mm = 249.90;
    seat.thickness_mm = 27.40;
    sipr_ship_scan_push(scan, &seat);

    // Width past the last recorded pattern point.
    set_id(&seat, "W-1844");
    seat.row = 22;
    seat.bay = 5;
    seat.station_m = 28.80;
    seat.clock_deg = 16.0;
    seat.flights_flown = 17;
    seat.width_mm = 249.05;
    seat.thickness_mm = 29.50;
    sipr_ship_scan_push(scan, &seat);

    const int rc = sipr_ship_report_fprint(scan, stdout);
    int fails = 0;
    fails += expect(scan, "W-0102", SIPR_OPERATIONAL);
    fails += expect(scan, "W-0308", SIPR_OPERATIONAL);
    fails += expect(scan, "W-2101", SIPR_OPERATIONAL);
    fails += expect(scan, "W-0611", SIPR_RUNS_10);
    fails += expect(scan, "W-0902", SIPR_RUNS_10);
    fails += expect(scan, "W-0707", SIPR_RUNS_5);
    fails += expect(scan, "W-1206", SIPR_RUNS_5);
    fails += expect(scan, "W-1603", SIPR_REPLACE_NOW);
    fails += expect(scan, "W-1844", SIPR_REPLACE_NOW);
    sipr_ship_scan_destroy(scan);
    if (rc != 0 || fails != 0) {
        return 1;
    }
    return 0;
}
