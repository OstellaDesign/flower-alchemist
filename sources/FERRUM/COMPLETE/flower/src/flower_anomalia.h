#pragma once
/*
 * flower_anomalia.h -- Stochastic developmental noise for botanical geometry.
 *
 * Sister module to Aranea's weaver_anomalia. Where Aranea tracks two
 * anomaly types (Pasquet 2013 / Toscani 2012: Non-Parallel, Two-Stuck),
 * flowers admit four (per FLOWER_GEOMETRY_MATHEMATICS.md Section V.3):
 *
 *   ANGLE_JITTER          -- per-primordium divergence deviation +-2-4 deg
 *   RADIAL_JITTER         -- per-primordium radial position +-3%
 *   PARASTICHY_TRANSITION -- local 5-10 primordia swap to next Fib. pair
 *   MEROSITY_DRIFT        -- whorl-level +-1 organ count
 *
 * Canonical reference for the mechanism:
 *   Douady & Couder (1996c) "Part III: Simulation of Transient Regimes of
 *   Ontogeny", Journal of Theoretical Biology 178: 295-312.
 *
 * Default rate 0.03 per primordium (biologically plausible baseline);
 * tunable 0.0-0.15 via caller, mapped to an "aging slider" that also
 * couples to turgor and merosity drift probability.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <cmath>
#include <cstdint>

namespace flower {

enum class AnomalyKind : uint8_t {
    NONE                  = 0,
    ANGLE_JITTER          = 1,
    RADIAL_JITTER         = 2,
    PARASTICHY_TRANSITION = 3,
    MEROSITY_DRIFT        = 4,
};

/* Roll a four-way classifier using two decorrelated hashNoise samples
   in [-1, +1]. The rollSample gates whether an anomaly fires at all;
   the typeSample selects which of the four kinds. Equal-weight
   partition on [-1, +1]: 4 buckets of width 0.5. */
inline AnomalyKind rollAnomalyKind(float rollSample, float typeSample, float anomalyRate) {
    const float threshold = 1.0f - anomalyRate * 2.0f;
    if (rollSample <= threshold) return AnomalyKind::NONE;
    /* typeSample in [-1, +1] -> 4 equal buckets */
    if      (typeSample < -0.5f) return AnomalyKind::ANGLE_JITTER;
    else if (typeSample <  0.0f) return AnomalyKind::RADIAL_JITTER;
    else if (typeSample <  0.5f) return AnomalyKind::PARASTICHY_TRANSITION;
    else                         return AnomalyKind::MEROSITY_DRIFT;
}

/* ---- Per-kind application helpers ------------------------------------- */

/* Angle jitter: nudge an angle by up to +-2.3 deg 1-sigma. */
inline float applyAngleJitter(float angle, float sample) {
    /* sample in [-1, +1], normal-ish via a light transform: use as linear
       jitter at roughly 0.04 rad = 2.3 deg max amplitude. */
    constexpr float kJitterRad = 0.04f;
    return angle + sample * kJitterRad;
}

/* Radial jitter: scale radius by 1 +- ~3%. */
inline float applyRadialJitter(float r, float sample) {
    constexpr float kScale = 0.03f;
    return r * (1.0f + sample * kScale);
}

/* Merosity drift: +-1 organ count in a whorl (delta = sign of sample). */
inline int merositySign(float sample) {
    return (sample >= 0.0f) ? +1 : -1;
}

/* Parastichy transition: returns the next Fibonacci pair given the
   current one. Caller applies this to a local window of primordia. */
inline void nextParastichyPair(int &i, int &j) {
    const int nextJ = i + j;
    i = j;
    j = nextJ;
}

/* ---- Aging coupling ---------------------------------------------------- */

/* Map an aging slider value (0.0 young ... 1.0 over-mature) to the
   effective anomaly rate. Young flowers nearly zero; mature at baseline;
   over-mature saturated. Baseline rate passed separately. */
inline float effectiveAnomalyRate(float agingSlider, float baselineRate) {
    const float a = (agingSlider < 0.0f) ? 0.0f : (agingSlider > 1.0f ? 1.0f : agingSlider);
    /* Piecewise-linear: 0 -> 0, 0.5 -> baseline, 1 -> 0.15 cap. */
    if (a <= 0.5f) return baselineRate * (a * 2.0f);
    return baselineRate + (0.15f - baselineRate) * ((a - 0.5f) * 2.0f);
}

/* Turgor coupling: as aging increases past 0.5, turgor drops toward 0.15.
   Mirrors the synthesis V.5.2 hierarchical-material model (turgor =
   botanical prestress analog; wilting regime transitions). */
inline float effectiveTurgor(float agingSlider) {
    const float a = (agingSlider < 0.0f) ? 0.0f : (agingSlider > 1.0f ? 1.0f : agingSlider);
    if (a <= 0.5f) return 1.0f;
    /* Linear from 1.0 -> 0.15 as aging goes 0.5 -> 1.0 */
    return 1.0f - (a - 0.5f) * 2.0f * (1.0f - 0.15f);
}

} /* namespace flower */
