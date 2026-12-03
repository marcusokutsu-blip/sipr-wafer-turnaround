// SIPR residual step — C++ port of sipr_meteo_residual::residual_step.
// Constitutive post-processor surface only. Four Klein maps. No fifth face.
// Keep this file numerically locked to src/lib.rs in the parent crate.

#pragma once

#include <algorithm>
#include <cmath>
#include <utility>

namespace sipr {

enum class MapIndex { Id, C, Tau, TauC };

inline MapIndex inverse(MapIndex map) {
    switch (map) {
    case MapIndex::Id:
    case MapIndex::C:
    case MapIndex::Tau:
    case MapIndex::TauC:
        return map;
    }
    return map;
}

struct ResidualToken {
    double model_r = 0.0;
    double obs_h = 0.0;
    double gradient_g = 0.0;
    MapIndex map = MapIndex::Id;

    static ResidualToken make(double model_r, double obs_h, double gradient_g, MapIndex map) {
        ResidualToken token;
        token.model_r = model_r;
        token.obs_h = obs_h;
        token.gradient_g = std::clamp(gradient_g, 0.0, 1.0);
        token.map = map;
        return token;
    }

    // Dual inverse. Partner on posts the rebound; partner off returns withheld loss.
    std::pair<ResidualToken, double> dual_inverse(bool partner_enabled, double snap_cost) const {
        const double transfer =
            0.5 * std::abs(model_r) * (1.0 - 0.25 * std::min(snap_cost, 0.99));
        ResidualToken out = *this;
        out.model_r = std::max(model_r - transfer, 0.0);
        if (partner_enabled) {
            out.obs_h += transfer * (1.0 - gradient_g);
            out.map = inverse(map);
            return {out, 0.0};
        }
        return {out, transfer};
    }

    // Joint reconstructible fraction. Operative efficiency measure. Not RMSE.
    double reconstructible_fraction() const {
        const double total = std::abs(model_r) + std::abs(obs_h);
        if (total < 1e-12) {
            return 1.0;
        }
        return std::clamp(1.0 - gradient_g, 0.0, 1.0);
    }
};

struct ResidualParams {
    double chi_k = 0.25;
    double c_bmo = 0.5;
    bool partner_enabled = true;
    double safety_wall = 1.0;

    double contraction_factor() const { return std::max(chi_k * c_bmo, 0.0); }

    bool is_contractive() const { return contraction_factor() < 1.0; }

    double snap_cost(double width) const {
        return std::min(contraction_factor() * std::max(width, 1e-9), 0.99);
    }

    bool inside_safety(const ResidualToken& token) const {
        return token.gradient_g < safety_wall;
    }
};

struct RecoverablePond {
    double energy = 0.0;
    double energy_min = 0.0;
    double withheld_loss = 0.0;

    void apply_transfer(double transfer, bool partner_enabled, double dt) {
        if (partner_enabled) {
            energy = std::max(energy + transfer * dt, 0.0);
        } else {
            withheld_loss += transfer;
            energy = std::max(energy - transfer * dt, 0.0);
        }
    }

    bool near_floor() const { return std::abs(energy - energy_min) <= 1e-6; }
};

// One residual step. Pond is booked from the updated |R| * 0.1, matching the Rust crate.
inline std::pair<double, bool> residual_step(ResidualToken& token, RecoverablePond& pond,
                                              const ResidualParams& params, double dt) {
    const double h = std::max(dt, 0.0);
    const double snap = params.snap_cost(token.gradient_g + 0.1);
    const auto stepped = token.dual_inverse(params.partner_enabled, snap);
    token = stepped.first;
    pond.apply_transfer(std::abs(token.model_r) * 0.1, params.partner_enabled, h);
    const bool contractive = params.is_contractive() && params.inside_safety(token);
    return {stepped.second, contractive};
}

}  // namespace sipr
