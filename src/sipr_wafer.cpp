#include "sipr_wafer.h"

#include "sipr_residual.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

struct Pattern {
    std::vector<SiprPatternPoint> points;
    bool decreasing = true;
};

struct WaferResult {
    char id[24] = {};
    int row = 0;
    int bay = 0;
    double station_m = 0.0;
    double clock_deg = 0.0;
    double flights_flown = 0.0;
    double width_mm = 0.0;
    double thickness_mm = 0.0;
    double pattern_width_now = 0.0;
    double departure_mm = 0.0;
    double runs_at = 0.0;
    double pattern_runs_left = 0.0;
    double thickness_margin = 1.0;
    double runs = 0.0;
    double recon = 1.0;
    double withheld = 0.0;
    int contractive = 1;
    int disposition = SIPR_OPERATIONAL;
    bool past_pattern = false;
    bool thickness_nogo = false;
};

double clamp01(double value) {
    if (value < 0.0) {
        return 0.0;
    }
    if (value > 1.0) {
        return 1.0;
    }
    return value;
}

bool finite_point(const SiprPatternPoint& point) {
    return std::isfinite(point.runs) && std::isfinite(point.width_mm);
}

double width_at_runs(const Pattern& pattern, double runs) {
    const auto& points = pattern.points;
    if (runs <= points.front().runs) {
        return points.front().width_mm;
    }
    if (runs >= points.back().runs) {
        return points.back().width_mm;
    }
    for (std::size_t i = 1; i < points.size(); ++i) {
        if (runs <= points[i].runs) {
            const double span = points[i].runs - points[i - 1].runs;
            const double t = (runs - points[i - 1].runs) / span;
            return points[i - 1].width_mm + t * (points[i].width_mm - points[i - 1].width_mm);
        }
    }
    return points.back().width_mm;
}

struct Placement {
    double runs_at = 0.0;
    bool past = false;
};

Placement place_width(const Pattern& pattern, double width) {
    const auto& points = pattern.points;
    Placement out;
    const double first_w = points.front().width_mm;
    const double last_w = points.back().width_mm;
    const double first_r = points.front().runs;
    const double last_r = points.back().runs;
    if (pattern.decreasing) {
        if (width >= first_w) {
            out.runs_at = first_r;
            return out;
        }
        if (width <= last_w) {
            out.runs_at = last_r;
            out.past = width < last_w - 1e-9;
            return out;
        }
    } else {
        if (width <= first_w) {
            out.runs_at = first_r;
            return out;
        }
        if (width >= last_w) {
            out.runs_at = last_r;
            out.past = width > last_w + 1e-9;
            return out;
        }
    }
    for (std::size_t i = 1; i < points.size(); ++i) {
        const double w0 = points[i - 1].width_mm;
        const double w1 = points[i].width_mm;
        const bool inside = pattern.decreasing ? (width <= w0 && width >= w1) : (width >= w0 && width <= w1);
        if (!inside) {
            continue;
        }
        const double span = w1 - w0;
        const double t = (width - w0) / span;
        out.runs_at = points[i - 1].runs + t * (points[i].runs - points[i - 1].runs);
        return out;
    }
    out.runs_at = last_r;
    return out;
}

int bucket_of(double runs, bool nogo, bool past, int contractive) {
    if (nogo || past || !contractive || runs <= 0.05) {
        return SIPR_REPLACE_NOW;
    }
    if (runs <= 5.05) {
        return SIPR_RUNS_5;
    }
    if (runs <= 10.05) {
        return SIPR_RUNS_10;
    }
    return SIPR_OPERATIONAL;
}

const char* disposition_name(int disposition) {
    switch (disposition) {
    case SIPR_REPLACE_NOW:
        return "IMMEDIATE REPLACEMENT";
    case SIPR_RUNS_5:
        return "5 RUNS LEFT";
    case SIPR_RUNS_10:
        return "10 RUNS LEFT";
    default:
        return "OPERATIONAL";
    }
}

const char* hand_name(double clock_deg) {
    if (std::abs(clock_deg) < 8.0) {
        return "belly";
    }
    return clock_deg > 0.0 ? "starboard" : "port";
}

bool walk_less(const WaferResult* a, const WaferResult* b) {
    if (a->station_m != b->station_m) {
        return a->station_m < b->station_m;
    }
    if (std::abs(a->clock_deg) != std::abs(b->clock_deg)) {
        return std::abs(a->clock_deg) < std::abs(b->clock_deg);
    }
    return std::strcmp(a->id, b->id) < 0;
}

}  // namespace

struct SiprShipScan {
    sipr::ResidualParams params;
    double energy0 = 1.0;
    double energy_min = 0.15;
    double seat_dt = 0.1;
    Pattern pattern;
    double thickness_nominal = 0.0;
    double thickness_nogo = 0.0;
    bool nogo_set = false;
    std::vector<WaferResult> wafers;
};

void sipr_life_params_default(SiprLifeParams* params) {
    if (!params) {
        return;
    }
    params->chi_k = 0.25;
    params->c_bmo = 0.5;
    params->partner_enabled = 1;
    params->safety_wall = 1.0;
    params->energy0 = 1.0;
    params->energy_min = 0.15;
    params->seat_dt = 0.1;
}

SiprShipScan* sipr_ship_scan_create(const SiprLifeParams* params) {
    SiprLifeParams fallback;
    if (!params) {
        sipr_life_params_default(&fallback);
        params = &fallback;
    }
    auto* scan = new SiprShipScan();
    scan->params.chi_k = params->chi_k;
    scan->params.c_bmo = params->c_bmo;
    scan->params.partner_enabled = params->partner_enabled != 0;
    scan->params.safety_wall = params->safety_wall;
    scan->energy0 = params->energy0;
    scan->energy_min = params->energy_min;
    scan->seat_dt = params->seat_dt;
    if (!(scan->energy0 > scan->energy_min)) {
        scan->energy0 = scan->energy_min + 1.0;
    }
    return scan;
}

void sipr_ship_scan_reset(SiprShipScan* scan) {
    if (scan) {
        scan->wafers.clear();
    }
}

int sipr_ship_scan_set_width_pattern(SiprShipScan* scan, const SiprPatternPoint* points, int count) {
    if (!scan || !points || count < 2 || count > SIPR_PATTERN_MAX) {
        return -1;
    }
    std::vector<SiprPatternPoint> copy(points, points + count);
    for (const SiprPatternPoint& point : copy) {
        if (!finite_point(point)) {
            return -1;
        }
    }
    std::sort(copy.begin(), copy.end(), [](const SiprPatternPoint& a, const SiprPatternPoint& b) {
        return a.runs < b.runs;
    });
    const bool decreasing = copy.back().width_mm < copy.front().width_mm;
    const bool increasing = copy.back().width_mm > copy.front().width_mm;
    if (!decreasing && !increasing) {
        return -1;
    }
    for (int i = 1; i < count; ++i) {
        if (!(copy[static_cast<std::size_t>(i)].runs > copy[static_cast<std::size_t>(i - 1)].runs)) {
            return -1;
        }
        const double dw =
            copy[static_cast<std::size_t>(i)].width_mm - copy[static_cast<std::size_t>(i - 1)].width_mm;
        if (decreasing && !(dw < 0.0)) {
            return -1;
        }
        if (increasing && !(dw > 0.0)) {
            return -1;
        }
    }
    scan->pattern.points = std::move(copy);
    scan->pattern.decreasing = decreasing;
    scan->wafers.clear();
    return 0;
}

int sipr_ship_scan_set_thickness_nogo(SiprShipScan* scan, double nominal_mm, double nogo_mm) {
    if (!scan || !std::isfinite(nominal_mm) || !std::isfinite(nogo_mm) || !(nominal_mm > nogo_mm)) {
        return -1;
    }
    scan->thickness_nominal = nominal_mm;
    scan->thickness_nogo = nogo_mm;
    scan->nogo_set = true;
    scan->wafers.clear();
    return 0;
}

int sipr_ship_scan_push(SiprShipScan* scan, const SiprWaferSeat* seat) {
    if (!scan || !seat || seat->wafer_id[0] == '\0') {
        return -1;
    }
    if (scan->pattern.points.size() < 2 || !scan->nogo_set) {
        return -1;
    }
    if (!std::isfinite(seat->station_m) || !std::isfinite(seat->clock_deg) ||
        !std::isfinite(seat->flights_flown) || !std::isfinite(seat->width_mm) ||
        !std::isfinite(seat->thickness_mm)) {
        return -1;
    }

    WaferResult wafer;
    for (std::size_t i = 0; i + 1 < sizeof(wafer.id); ++i) {
        wafer.id[i] = seat->wafer_id[i];
        if (seat->wafer_id[i] == '\0') {
            break;
        }
    }
    wafer.row = seat->row;
    wafer.bay = seat->bay;
    wafer.station_m = seat->station_m;
    wafer.clock_deg = seat->clock_deg;
    wafer.flights_flown = std::max(seat->flights_flown, 0.0);
    wafer.width_mm = seat->width_mm;
    wafer.thickness_mm = seat->thickness_mm;

    const Placement placed = place_width(scan->pattern, wafer.width_mm);
    const double end_runs = scan->pattern.points.back().runs;
    wafer.runs_at = placed.runs_at;
    wafer.past_pattern = placed.past;
    wafer.pattern_runs_left = std::max(0.0, end_runs - placed.runs_at);
    wafer.pattern_width_now = width_at_runs(scan->pattern, wafer.flights_flown);
    wafer.departure_mm = wafer.width_mm - wafer.pattern_width_now;

    const double span_t = scan->thickness_nominal - scan->thickness_nogo;
    wafer.thickness_nogo = wafer.thickness_mm <= scan->thickness_nogo;
    if (wafer.thickness_nogo) {
        wafer.thickness_margin = 0.0;
    } else {
        wafer.thickness_margin = clamp01((wafer.thickness_mm - scan->thickness_nogo) / span_t);
    }
    wafer.runs = wafer.thickness_nogo ? 0.0 : wafer.pattern_runs_left * wafer.thickness_margin;

    const double span_w = std::abs(scan->pattern.points.back().width_mm - scan->pattern.points.front().width_mm);
    const double r_width = span_w > 0.0 ? std::abs(wafer.departure_mm) / span_w : 0.0;
    double g_width = end_runs > 0.0 ? clamp01(wafer.runs_at / end_runs) : 1.0;
    if (wafer.past_pattern) {
        g_width = 1.0;
    }
    const double r_thick =
        span_t > 0.0 ? std::abs(scan->thickness_nominal - wafer.thickness_mm) / span_t : 0.0;
    const double g_thick = wafer.thickness_nogo ? 1.0 : clamp01(1.0 - wafer.thickness_margin);

    sipr::ResidualToken tok_id = sipr::ResidualToken::make(r_width, 0.0, g_width, sipr::MapIndex::Id);
    sipr::ResidualToken tok_tau = sipr::ResidualToken::make(r_thick, 0.0, g_thick, sipr::MapIndex::Tau);
    sipr::ResidualToken tok_tc = sipr::ResidualToken::make(0.5 * (r_width + r_thick), 0.0,
                                                            std::max(g_width, g_thick), sipr::MapIndex::TauC);

    sipr::RecoverablePond pond;
    pond.energy = scan->energy0;
    pond.energy_min = scan->energy_min;
    pond.withheld_loss = 0.0;
    const auto id_step = sipr::residual_step(tok_id, pond, scan->params, scan->seat_dt);
    const auto tau_step = sipr::residual_step(tok_tau, pond, scan->params, scan->seat_dt);
    const auto tc_step = sipr::residual_step(tok_tc, pond, scan->params, scan->seat_dt);

    wafer.recon = std::min(tok_id.reconstructible_fraction(),
                            std::min(tok_tau.reconstructible_fraction(), tok_tc.reconstructible_fraction()));
    wafer.withheld = pond.withheld_loss;
    wafer.contractive = (id_step.second && tau_step.second && tc_step.second) ? 1 : 0;
    wafer.disposition = bucket_of(wafer.runs, wafer.thickness_nogo, wafer.past_pattern, wafer.contractive);

    const auto existing = std::find_if(scan->wafers.begin(), scan->wafers.end(), [&](const WaferResult& item) {
        return std::strcmp(item.id, wafer.id) == 0;
    });
    if (existing == scan->wafers.end()) {
        scan->wafers.push_back(wafer);
    } else {
        *existing = wafer;
    }
    return 0;
}

int sipr_ship_wafer_disposition(const SiprShipScan* scan, const char* wafer_id) {
    if (!scan || !wafer_id) {
        return -1;
    }
    for (const WaferResult& wafer : scan->wafers) {
        if (std::strcmp(wafer.id, wafer_id) == 0) {
            return wafer.disposition;
        }
    }
    return -1;
}

namespace {

void print_wafer(FILE* out, const SiprShipScan* scan, const WaferResult& wafer) {
    fprintf(out, "  %s\n", wafer.id);
    fprintf(out, "    position   row %-3d bay %-3d   sta %6.2f m   clock %+6.1f° %s\n", wafer.row,
                 wafer.bay, wafer.station_m, wafer.clock_deg, hand_name(wafer.clock_deg));
    const char* width_state = wafer.past_pattern ? "PAST PATTERN" : "on pattern";
    fprintf(out, "    width      %7.3f mm   pattern at %.0f flown says %7.3f mm   departure %+7.3f mm\n",
                 wafer.width_mm, wafer.flights_flown, wafer.pattern_width_now, wafer.departure_mm);
    fprintf(out, "               sits at %5.1f pattern runs    %5.1f pattern runs left    %s\n",
                 wafer.runs_at, wafer.pattern_runs_left, width_state);
    const char* thick_state = wafer.thickness_nogo ? "NO-GO" : "above no-go";
    fprintf(out,
                 "    thickness  %7.3f mm   nominal %7.3f   no-go %7.3f   margin %.2f   %s\n",
                 wafer.thickness_mm, scan->thickness_nominal, scan->thickness_nogo, wafer.thickness_margin,
                 thick_state);
    fprintf(out, "    formulated %5.1f runs left\n", wafer.runs);
}

}  // namespace

int sipr_ship_report_fprint(const SiprShipScan* scan, FILE* out) {
    if (!scan || !out) {
        return -1;
    }

    int counts[4] = {};
    int worst = SIPR_OPERATIONAL;
    int off_count = 0;
    for (const WaferResult& wafer : scan->wafers) {
        counts[wafer.disposition] += 1;
        if (wafer.disposition > worst) {
            worst = wafer.disposition;
        }
        if (wafer.thickness_nogo || wafer.past_pattern) {
            off_count += 1;
        }
    }

    fprintf(out, "SIPR WAFER MAINTENANCE REPORT\n");
    fprintf(out, "Buckets from the manufacturer width pattern, formulated against the thickness no-go.\n");
    fprintf(out, "Records below are host parameters, not flight limits.\n\n");

    fprintf(out, "Manufacturer width degradation pattern\n");
    if (scan->pattern.points.empty()) {
        fprintf(out, "  not recorded\n");
    } else {
        for (const SiprPatternPoint& point : scan->pattern.points) {
            fprintf(out, "  %6.1f runs    %7.3f mm\n", point.runs, point.width_mm);
        }
    }
    fprintf(out, "Thickness no-go spec\n");
    if (!scan->nogo_set) {
        fprintf(out, "  not recorded\n\n");
    } else {
        fprintf(out, "  nominal %7.3f mm    no-go %7.3f mm\n\n", scan->thickness_nominal,
                     scan->thickness_nogo);
    }
    fprintf(out, "Recorded residual parameters\n");
    fprintf(out, "  chi_k %.3f   c_bmo %.3f   kappa %.3f   safety wall %.3f   partner %s\n\n",
                 scan->params.chi_k, scan->params.c_bmo, scan->params.contraction_factor(),
                 scan->params.safety_wall, scan->params.partner_enabled ? "on" : "off");

    fprintf(out, "Wafers %zu    no-go or past pattern %d    operational %d    10 runs %d    5 runs %d    replace %d\n",
                 scan->wafers.size(), off_count, counts[SIPR_OPERATIONAL], counts[SIPR_RUNS_10],
                 counts[SIPR_RUNS_5], counts[SIPR_REPLACE_NOW]);
    if (worst == SIPR_OPERATIONAL) {
        fprintf(out, "SHIP: OPERATIONAL — no maintenance from this scan\n\n");
    } else if (worst == SIPR_RUNS_10) {
        fprintf(out, "SHIP: SCHEDULE MAINTENANCE — WITHIN 10 RUNS\n\n");
    } else if (worst == SIPR_RUNS_5) {
        fprintf(out, "SHIP: SCHEDULE MAINTENANCE — WITHIN 5 RUNS\n\n");
    } else {
        fprintf(out, "SHIP: SCHEDULE MAINTENANCE — IMMEDIATE\n\n");
    }

    std::vector<const WaferResult*> off;
    for (const WaferResult& wafer : scan->wafers) {
        if (wafer.thickness_nogo || wafer.past_pattern) {
            off.push_back(&wafer);
        }
    }
    std::sort(off.begin(), off.end(), walk_less);
    fprintf(out, "OFF SPEC WALK  (nose to aft, belly first)\n");
    if (off.empty()) {
        fprintf(out, "  none\n\n");
    } else {
        int step = 1;
        for (const WaferResult* wafer : off) {
            const char* why = wafer->thickness_nogo ? "thickness NO-GO" : "width PAST PATTERN";
            fprintf(out, "  %d. %-8s  row %-3d bay %-3d  sta %6.2f m  clock %+6.1f° %-9s  %s\n", step++,
                         wafer->id, wafer->row, wafer->bay, wafer->station_m, wafer->clock_deg,
                         hand_name(wafer->clock_deg), why);
        }
        fprintf(out, "\n");
    }

    const int sections[4] = {SIPR_REPLACE_NOW, SIPR_RUNS_5, SIPR_RUNS_10, SIPR_OPERATIONAL};
    for (int section : sections) {
        fprintf(out, "%s\n", disposition_name(section));
        std::vector<const WaferResult*> group;
        for (const WaferResult& wafer : scan->wafers) {
            if (wafer.disposition == section) {
                group.push_back(&wafer);
            }
        }
        std::sort(group.begin(), group.end(), walk_less);
        if (group.empty()) {
            fprintf(out, "  none\n\n");
            continue;
        }
        for (const WaferResult* wafer : group) {
            print_wafer(out, scan, *wafer);
        }
        fprintf(out, "\n");
    }
    return 0;
}

void sipr_ship_scan_destroy(SiprShipScan* scan) { delete scan; }
