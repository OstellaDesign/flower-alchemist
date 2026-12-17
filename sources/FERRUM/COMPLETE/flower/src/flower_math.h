#pragma once
/*
 * flower_math.h -- Mathematical primitives for the Flower Alchemist corpus.
 *
 * References (see CODEX/RESEARCH/papers/flower_geometry_papers/):
 *   Church (1904), Prusinkiewicz & Lindenmayer (1990), Vogel (1979),
 *   Douady & Couder (1992, 1996a/b/c), Mitchison (1977),
 *   Turing (1952), Gielis (2003), Ronse De Craene (2010).
 *
 * Sacred constants referenced:
 *   PHI_GOLDEN (1.6180339887) -- golden ratio anchor
 *   F_FERRITE  (1.1065)       -- structural rigidity
 *   H_DECAY    (0.6065)       -- persistence
 *   DELTA_ENT  (0.0120)       -- perturbation granule
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 * AUTHOR: Star Seeker
 */

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <utility>
#include <vector>

namespace flower {

/* ========================================================================
 * Sacred constants (mirrored from armistice_bootstrap for self-contained
 * math module -- values must match armistice_config.json to single-precision).
 * ======================================================================== */
constexpr float PHI      = 1.6180339887f;
constexpr float F        = 1.1065f;  // 1/2 + 1/sqrt(e); F_OPERANS 1.1063 retired 2026-06-06
constexpr float H        = 0.6065f;
constexpr float D        = 0.0120f;
constexpr float ETA      = 0.6620f;  // phi^(-6/7) Laminar Limit; 0.6627 Laplace near-miss retired 2026-06-01
constexpr float V        = 0.3000f;
constexpr float LAMBDA   = 0.1000f;
constexpr float LEIDEN   = 1.7321f;
constexpr float OMEGA    = 0.5120f;
constexpr float UNITY    = 0.9564f;
constexpr float PI_F     = 3.14159265358979323846f;
constexpr float TAU      = 2.0f * PI_F;

/* ========================================================================
 * 3.1 The Golden Angle -- 2*pi*(1 - 1/phi) = 2*pi / phi^2
 *     Exact numeric: 137.50776405...  degrees = 2.39996322973... radians.
 * ======================================================================== */
constexpr float GOLDEN_ANGLE = TAU / (PHI * PHI);  /* ~ 2.39996 rad */

/* ========================================================================
 * 3.2 Vogel's Spiral -- canonical disc-floret model (ABOP Ch. 4).
 *
 *     phi_n = n * GOLDEN_ANGLE
 *     r_n   = c * sqrt(n)
 *
 *     Output pair (theta, r) for floret index n; caller chooses scale c.
 * ======================================================================== */
inline std::pair<float, float> vogelSpiral(int n, float c = 1.0f) {
    const float theta = static_cast<float>(n) * GOLDEN_ANGLE;
    const float r     = c * std::sqrt(static_cast<float>(std::max(0, n)));
    return { theta, r };
}

/* ========================================================================
 * 3.3 Parastichy Pairs (Fibonacci contact-spiral counts).
 *
 *     For a given primordium count n, return the consecutive Fibonacci
 *     pair (i, j) that best characterizes the visible spiral families at
 *     that radius. See Mitchison 1977 contact-circle argument.
 *
 *     Transitions: (1,2) -> (2,3) -> (3,5) -> (5,8) -> (8,13) -> (13,21) ...
 *     Boundary n values (approximate, per Church & Douady-Couder):
 *        n <   8:  (1,2)
 *        n <  20:  (2,3)
 *        n <  55:  (3,5)
 *        n < 144:  (5,8)
 *        n < 377:  (8,13)
 *        n < 987:  (13,21)
 *        else:     (21,34)
 * ======================================================================== */
std::pair<int, int> parastichyPair(int n);

/* ========================================================================
 * 3.4 Gielis Superformula -- unified parametric for petal shapes.
 *
 *     r(theta) = [ |cos(m*theta/4) / a|^n2
 *                + |sin(m*theta/4) / b|^n3 ] ^ (-1/n1)
 *
 *     m  : rotational symmetry count (3 -> trimerous, 5 -> pentamerous, ...)
 *     a, b : axis scales (a != b introduces zygomorphic anisotropy)
 *     n1, n2, n3 : shape exponents (low -> round lobes; high -> pointed)
 *
 *     Returns the radial distance r at angle theta.
 * ======================================================================== */
float gielis(float theta, float m,
             float n1, float n2, float n3,
             float a = 1.0f, float b = 1.0f);

/* ========================================================================
 * 3.8 Whorl Divergence Angles.
 *
 *     Given a primordium count k per whorl, return an array of k angles
 *     evenly spaced on [0, 2*pi), offset by `phase`. This covers the
 *     non-spiral phyllotaxis cases (60, 72, 90, 120, 180 degrees for
 *     hexa/penta/tetra/tri/distichous whorls respectively).
 * ======================================================================== */
std::vector<float> whorlAngles(int k, float phase = 0.0f);

/* ========================================================================
 * Hash-seeded deterministic noise.
 *
 *     Ports the Python _hash_noise pattern: a SHA-256 hash of a seed
 *     string is expanded into a 256-entry float array in [-1, +1], then
 *     indexed by (idx + offset) mod 256.
 *
 *     This is the per-cultivar deterministic jitter source -- the same
 *     seed produces the same flower bit-for-bit.
 * ======================================================================== */
class HashNoise {
public:
    void seed(const QString &hexSeed);
    void seed(const QByteArray &seedBytes);
    float at(int index) const;
    float at(int index, int offset) const;
    bool  empty() const { return m_noise.empty(); }

private:
    std::vector<float> m_noise;
};

/* Convenience: SHA-256 hex digest of an arbitrary input string, used as
   the canonical cultivar key. Mirrors hash_diviner() on the Python side. */
QByteArray sha256Hex(const QString &essence);

/* ========================================================================
 * Python _hash_noise port -- hex-string-indexed deterministic noise in [-1,+1].
 *
 *   idx = ((offset + i) * 2) % (len(hex) - 1)
 *   val = (int(hex[idx:idx+2], 16) / 127.5) - 1.0
 * ======================================================================== */
std::vector<float> hashNoiseArray(const QByteArray &hex, int count, int offset = 0);

/* ========================================================================
 * Gaussian petal lobe envelope -- sum of Gaussians at evenly-spaced angles.
 *
 *   r(theta) = sum_{p=0..n-1} exp( -(d_p)^2 / (2 * width^2) )
 *   where d_p = wrap(theta - (offset + 2*pi*p/n))
 *
 * Returns an array of length thetaCount; caller supplies the theta array
 * via the same linspace pattern used in the Python (0..2*pi endpoint=False).
 * ======================================================================== */
std::vector<float> petalLobes(const std::vector<float> &theta,
                              int nPetals,
                              float width = 0.25f,
                              float offset = 0.0f);

/* Standard smoothstep: 0 when x<=edge0, 1 when x>=edge1, Hermite between. */
inline float smoothstep(float edge0, float edge1, float x) {
    const float t = std::min(1.0f, std::max(0.0f, (x - edge0) / (edge1 - edge0)));
    return t * t * (3.0f - 2.0f * t);
}
inline std::vector<float> smoothstep(float edge0, float edge1, const std::vector<float> &xs) {
    std::vector<float> out(xs.size());
    for (size_t i = 0; i < xs.size(); ++i) out[i] = smoothstep(edge0, edge1, xs[i]);
    return out;
}

/* Linspace on [a, b]. If endpointInclusive=false the last point is b - (b-a)/n. */
std::vector<float> linspace(float a, float b, int n, bool endpointInclusive = true);

/* Wrap-around angle difference atan2(sin(d), cos(d)) -- keeps diff in [-pi, pi]. */
inline float wrapAngle(float d) {
    return std::atan2(std::sin(d), std::cos(d));
}

/* ========================================================================
 * Hermetic coordinate extraction from a hash hex.
 *
 *     Given a SHA-256 hex digest, extract (alpha, mu, epsilon, zoom)
 *     per the canonical hash_diviner formula. Used for the per-cultivar
 *     Cosmopoiesis seed of individual flowers.
 * ======================================================================== */
struct HermeticCoords {
    float alpha;
    float mu;
    float eps;
    float zoom;
};
HermeticCoords diviner(const QByteArray &hexSeed);

} /* namespace flower */
