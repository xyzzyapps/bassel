// Loaded circular membrane: the physics that makes a drum pitched.
//
// An unloaded head has partials at the Bessel-zero ratios 1 : 1.59 : 2.14 ...,
// which is inharmonic, so it has no clear pitch. That is a timpani or a bass
// drum. A tabla, mridangam, dholak, bayan and most other South Asian drums get a
// definite pitch by gluing a heavier patch of material to the head:
//
//   - tabla dayan  : syahi (iron oxide, soot, starch), concentric, ~8x density,
//                    covering roughly a quarter of the area
//   - tabla bayan  : syahi placed ECCENTRICALLY, so the player can press the heel
//                    of the hand on the bare side and glide the pitch
//   - mridangam    : similar concentric loading, temporary (flour paste) on the
//                    left head
//   - dholak/dhol  : no patch, or a small one; low and largely inharmonic
//
// Physics: inside the loaded region (r < b) the wave speed is lower by
// sqrt(sigma), where sigma is the density ratio. Matching displacement and slope
// at r = b and clamping at r = R gives a transcendental equation whose roots are
// the mode frequencies. Raman (1934) showed that the right loading collapses the
// first nine modes into five nearly harmonic partials.
//
// Model: a STEPPED density (uniform patch, uniform skin). A gradually varying
// patch has no closed form, which is why the literature uses this approximation;
// the stepped model reproduces Raman's measured ratios well enough to be
// musically useful, and unlike a fudge factor it is derived.
#pragma once

namespace bassel::core {

// A loaded membrane. Sigma = 1 and load_radius = 0 is an unloaded head.
struct Loading {
    // Density ratio of the patch to the skin. 1 = no loading at all.
    // Tabla syahi is around 8.
    double density_ratio = 1.0;
    // Radius of the patch as a fraction of the head radius, 0..1.
    double load_radius = 0.0;
};

// One eigenvalue of the loaded membrane.
struct LoadedMode {
    int n = 0;          // angular order
    int m = 1;          // radial index among roots for this n
    double k = 0.0;     // dimensionless wavenumber k = omega * R / c_skin
    double ratio = 0.0; // k / k_fundamental_of_reference, i.e. frequency ratio
};

// Solves for the first `count` eigenvalues for angular order n, for the given
// loading, on a head of unit radius. Writes them into `out` sorted ascending and
// returns how many were found.
//
// `k_max` bounds the search: roots above it are not needed (they would be above
// the audio band for any realistic tuning) and the search cost grows with it.
int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out);

// Frequency ratio of the loaded head's fundamental to an unloaded head's
// fundamental. Loading lowers the pitch, so this is < 1 for any real loading.
// Used to keep the Tune parameter meaning the same thing across instruments: the
// user sets the pitch they hear, and the ratios are applied relative to it.
double loaded_fundamental_ratio(const Loading &loading);

// The first `count` partial ratios (relative to the loaded fundamental, so the
// first entry is 1.0) for the modes the synth uses, flattened across angular
// orders and sorted ascending.
//
// With no loading these are the familiar Bessel ratios 1 : 1.593 : 2.136 ...
// With tabla-like loading they collapse towards 1 : 2 : 3, which is the whole
// point.
void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count);

} // namespace bassel::core
