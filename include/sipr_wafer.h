// C ABI — heat-shield maintenance scan.
// Buckets come from the manufacturer width degradation pattern,
// formulated against the thickness no-go spec.
// Positions are host grid coordinates. Pattern and no-go are host records.
// Nothing in this header is a flight limit.

#ifndef SIPR_WAFER_H
#define SIPR_WAFER_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#define SIPR_API __declspec(dllexport)
#else
#define SIPR_API __attribute__((visibility("default")))
#endif

#define SIPR_OPERATIONAL 0
#define SIPR_RUNS_10 1
#define SIPR_RUNS_5 2
#define SIPR_REPLACE_NOW 3

#define SIPR_PATTERN_MAX 8

typedef struct SiprShipScan SiprShipScan;

/* One point on the manufacturer width degradation pattern. */
typedef struct SiprPatternPoint {
    double runs;
    double width_mm;
} SiprPatternPoint;

/* One wafer at inspection. Width and thickness are the current measurements. */
typedef struct SiprWaferSeat {
    char wafer_id[24];
    int row;
    int bay;
    double station_m;
    double clock_deg;
    double flights_flown;
    double width_mm;
    double thickness_mm;
} SiprWaferSeat;

typedef struct SiprLifeParams {
    double chi_k;
    double c_bmo;
    int partner_enabled;
    double safety_wall;
    double energy0;
    double energy_min;
    double seat_dt;
} SiprLifeParams;

SIPR_API void sipr_life_params_default(SiprLifeParams* params);

SIPR_API SiprShipScan* sipr_ship_scan_create(const SiprLifeParams* params);
SIPR_API void sipr_ship_scan_reset(SiprShipScan* scan);

/* Manufacturer record. Two to SIPR_PATTERN_MAX points. Runs must increase.
   Width must be strictly monotonic. */
SIPR_API int sipr_ship_scan_set_width_pattern(SiprShipScan* scan, const SiprPatternPoint* points,
                                              int count);

/* Thickness no-go. nominal_mm is as-manufactured. At or below nogo_mm the wafer is no-go. */
SIPR_API int sipr_ship_scan_set_thickness_nogo(SiprShipScan* scan, double nominal_mm, double nogo_mm);

SIPR_API int sipr_ship_scan_push(SiprShipScan* scan, const SiprWaferSeat* seat);
SIPR_API int sipr_ship_report_fprint(const SiprShipScan* scan, FILE* out);
SIPR_API void sipr_ship_scan_destroy(SiprShipScan* scan);

/* Disposition of one wafer after the scan. Returns -1 if the id was not pushed. */
SIPR_API int sipr_ship_wafer_disposition(const SiprShipScan* scan, const char* wafer_id);

#ifdef __cplusplus
}
#endif

#endif
