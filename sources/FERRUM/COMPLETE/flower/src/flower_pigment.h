#pragma once
/*
 * flower_pigment.h -- Turing reaction-diffusion petal pigmentation.
 *
 * Reference: Turing (1952), "The Chemical Basis of Morphogenesis".
 * Two-morphogen activator-inhibitor system on a 2D grid. The
 * canonical Gray-Scott parameters are used (f=0.037, k=0.06) which
 * give a spotted pattern appropriate for nectar-guides, disc-floret
 * variegation, and streak patterns (tulip flames, lily spotting).
 *
 * Cheap enough to run per-flower (CPU, <5ms at 96x96x200 iters).
 * Output sampled by angular position to modulate per-segment petal
 * color.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <QColor>
#include <cmath>
#include <cstdint>
#include <vector>

namespace flower {

class PigmentField {
public:
    /* Seed the field and run Gray-Scott iterations. Cheap for small grids. */
    void seed(uint32_t seedVal, int gridSize = 96, int iterations = 180);

    /* Sample the field at angular position theta (in radians). Returns a
       value in [0, 1] suitable for color modulation. */
    float sampleAngular(float theta) const;

    /* Sample the field at fractional (u, v) in [0, 1] x [0, 1]. */
    float sampleUV(float u, float v, bool interpolate = false) const;

    /* Modulate a base color by the pigment field at angle theta. A
       higher pigment value pushes toward secondary `accent`, lower
       toward the base. Amount in [0, 1] controls how much the field
       is allowed to alter the base. */
    QColor tint(QColor base, QColor accent, float theta, float amount = 0.35f) const;

    bool ready() const { return !m_field.empty(); }

private:
    std::vector<float> m_field;   /* grid x grid, values in [0, 1] */
    int m_grid = 0;
};

} /* namespace flower */
