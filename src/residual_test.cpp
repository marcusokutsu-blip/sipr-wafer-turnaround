// Locks the C++ residual step to the Rust crate's published cases.
#include "sipr_residual.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

int fails = 0;

void expect(bool cond, const char* message) {
    if (!cond) {
        std::cerr << "FAIL " << message << "\n";
        fails += 1;
    }
}

void expect_near(double got, double want, const char* message) {
    if (!(std::abs(got - want) <= 1e-12)) {
        std::cerr << "FAIL " << message << " got " << got << " want " << want << "\n";
        fails += 1;
    }
}

}  // namespace

int main() {
    expect(sipr::inverse(sipr::MapIndex::Id) == sipr::MapIndex::Id, "id involution");
    expect(sipr::inverse(sipr::MapIndex::C) == sipr::MapIndex::C, "c involution");
    expect(sipr::inverse(sipr::MapIndex::Tau) == sipr::MapIndex::Tau, "tau involution");
    expect(sipr::inverse(sipr::MapIndex::TauC) == sipr::MapIndex::TauC, "tauc involution");

    sipr::ResidualToken token = sipr::ResidualToken::make(2.0, 0.0, 0.2, sipr::MapIndex::Id);
    sipr::RecoverablePond pond{5.0, 1.0, 0.0};
    sipr::ResidualParams params;
    const auto on = sipr::residual_step(token, pond, params, 0.1);
    expect(on.first == 0.0, "partner posts zero withheld");
    expect(token.obs_h > 0.0, "partner lifts observation residual");
    expect_near(token.model_r, 1.009375, "partner model residual");
    expect_near(token.obs_h, 0.7925, "partner observation residual");
    expect_near(pond.energy, 5.01009375, "partner pond energy");
    expect_near(token.reconstructible_fraction(), 0.8, "reconstructible at G=0.2");

    sipr::ResidualToken off_token = sipr::ResidualToken::make(2.0, 0.0, 0.2, sipr::MapIndex::Id);
    sipr::RecoverablePond off_pond{5.0, 1.0, 0.0};
    sipr::ResidualParams off_params;
    off_params.partner_enabled = false;
    const auto off = sipr::residual_step(off_token, off_pond, off_params, 0.1);
    expect_near(off.first, 0.990625, "withheld transfer");
    expect_near(off_pond.withheld_loss, 0.1009375, "pond books updated |R|");
    expect_near(off_pond.energy, 4.98990625, "withheld drains pond");
    expect(off_token.obs_h == 0.0, "withheld leaves H");

    sipr::ResidualToken quiet = sipr::ResidualToken::make(0.0, 0.0, 0.9, sipr::MapIndex::C);
    expect_near(quiet.reconstructible_fraction(), 1.0, "empty token is fully reconstructible");

    sipr::ResidualToken clamped = sipr::ResidualToken::make(1.0, 0.0, 2.5, sipr::MapIndex::Tau);
    expect_near(clamped.gradient_g, 1.0, "G clamps at the wall");
    expect(!params.inside_safety(clamped), "G at the wall is outside safety");

    sipr::ResidualParams loose;
    loose.chi_k = 4.0;
    expect(!loose.is_contractive(), "kappa >= 1 is not contractive");
    expect_near(loose.snap_cost(1.0), 0.99, "snap cost saturates");

    if (fails != 0) {
        std::cerr << fails << " failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "sipr residual lock: ok\n";
    return EXIT_SUCCESS;
}
