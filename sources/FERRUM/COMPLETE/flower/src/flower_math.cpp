/*
 * flower_math.cpp -- Implementations for the Flower Alchemist math primitives.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 * AUTHOR: Star Seeker
 */

#include "flower_math.h"

#include <QCryptographicHash>
#include <algorithm>
#include <cmath>
#include <random>

namespace flower {

/* ---- Parastichy pair lookup ---- */
std::pair<int, int> parastichyPair(int n) {
    if (n <   8) return { 1,  2 };
    if (n <  20) return { 2,  3 };
    if (n <  55) return { 3,  5 };
    if (n < 144) return { 5,  8 };
    if (n < 377) return { 8, 13 };
    if (n < 987) return {13, 21 };
    return            {21, 34 };
}

/* ---- Gielis superformula ---- */
float gielis(float theta, float m,
             float n1, float n2, float n3,
             float a, float b)
{
    const float t  = m * theta * 0.25f;
    const float ct = std::cos(t);
    const float st = std::sin(t);

    /* Guard exponents and axis scales */
    const float aa = (a <= 0.0f) ? 1e-6f : a;
    const float bb = (b <= 0.0f) ? 1e-6f : b;
    const float nn = (n1 == 0.0f) ? 1e-6f : n1;

    const float term1 = std::pow(std::fabs(ct / aa), n2);
    const float term2 = std::pow(std::fabs(st / bb), n3);
    const float sum   = term1 + term2;

    /* Guard degenerate sum */
    if (sum <= 0.0f) return 0.0f;
    return std::pow(sum, -1.0f / nn);
}

/* ---- Whorl divergence array ---- */
std::vector<float> whorlAngles(int k, float phase) {
    std::vector<float> out;
    if (k <= 0) return out;
    out.reserve(static_cast<size_t>(k));
    const float step = TAU / static_cast<float>(k);
    for (int i = 0; i < k; ++i) {
        out.push_back(phase + static_cast<float>(i) * step);
    }
    return out;
}

/* ---- HashNoise ---- */
void HashNoise::seed(const QString &hexSeed) {
    seed(hexSeed.toUtf8());
}

void HashNoise::seed(const QByteArray &seedBytes) {
    /* Fold the hex seed into an MT19937 stream -- matches the aranea
       web_builder.cpp approach (hexVal(0, 8) seeds m_rng). */
    uint32_t seedVal = 0;
    for (int i = 0; i < seedBytes.size() && i < 8; ++i) {
        seedVal = (seedVal * 31u) + static_cast<unsigned char>(seedBytes[i]);
    }
    std::mt19937 rng(seedVal);
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    m_noise.resize(256);
    for (int i = 0; i < 256; ++i) m_noise[i] = dist(rng);
}

float HashNoise::at(int index) const {
    if (m_noise.empty()) return 0.0f;
    int i = ((index % 256) + 256) % 256;
    return m_noise[static_cast<size_t>(i)];
}

float HashNoise::at(int index, int offset) const {
    return at(index + offset);
}

/* ---- SHA-256 hex digest ---- */
QByteArray sha256Hex(const QString &essence) {
    return QCryptographicHash::hash(essence.toUtf8(),
                                    QCryptographicHash::Sha256)
           .toHex();
}

/* ---- Hermetic coordinate extraction ----
 *
 * Canonical hash_diviner formula (Mathematica Liber IV):
 *   raw_a = int(hex[ 0: 4], 16) / 65535
 *   raw_m = int(hex[ 4: 8], 16) / 65535
 *   raw_e = int(hex[ 8:12], 16) / 65535
 *   ALPHA = ((raw_a * ETA_SAT * F / H) * (1 + DELTA) * 10) - 5
 *   MU    = (raw_m * 15) * PHI_EULER + F          (PHI_EULER = 1/e)
 *   EPS   = max(DELTA, raw_e * 2)
 *   ZOOM  = (int(hex[12:14], 16) mod 20) + (H * 10)
 */
static uint32_t hexVal(const QByteArray &hex, int start, int len) {
    uint32_t v = 0;
    for (int i = 0; i < len && (start + i) < hex.size(); ++i) {
        char c = hex[start + i];
        int nib = 0;
        if      (c >= '0' && c <= '9') nib = c - '0';
        else if (c >= 'a' && c <= 'f') nib = 10 + (c - 'a');
        else if (c >= 'A' && c <= 'F') nib = 10 + (c - 'A');
        v = (v << 4) | static_cast<uint32_t>(nib);
    }
    return v;
}

/* ---- Python _hash_noise port ---- */
std::vector<float> hashNoiseArray(const QByteArray &hex, int count, int offset) {
    std::vector<float> out;
    out.reserve(static_cast<size_t>(std::max(0, count)));
    const int hexLen = hex.size();
    if (hexLen < 2) { out.resize(static_cast<size_t>(count), 0.0f); return out; }
    for (int i = 0; i < count; ++i) {
        const int idx = ((offset + i) * 2) % (hexLen - 1);
        auto hi = [&](int k) -> int {
            char c = hex[idx + k];
            if      (c >= '0' && c <= '9') return c - '0';
            else if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            else if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
            return 0;
        };
        const int byte = (hi(0) << 4) | hi(1);
        out.push_back((static_cast<float>(byte) / 127.5f) - 1.0f);
    }
    return out;
}

/* ---- Gaussian petal lobes ---- */
std::vector<float> petalLobes(const std::vector<float> &theta,
                              int nPetals, float width, float offset)
{
    std::vector<float> r(theta.size(), 0.0f);
    if (nPetals <= 0) return r;
    const float denom = 2.0f * width * width;
    const float step  = TAU / static_cast<float>(nPetals);
    for (int p = 0; p < nPetals; ++p) {
        const float center = offset + static_cast<float>(p) * step;
        for (size_t i = 0; i < theta.size(); ++i) {
            const float d = wrapAngle(theta[i] - center);
            r[i] += std::exp(-(d * d) / denom);
        }
    }
    return r;
}

/* ---- Linspace ---- */
std::vector<float> linspace(float a, float b, int n, bool endpointInclusive) {
    std::vector<float> out;
    if (n <= 0) return out;
    out.reserve(static_cast<size_t>(n));
    if (n == 1) { out.push_back(a); return out; }
    const float denom = endpointInclusive
                       ? static_cast<float>(n - 1)
                       : static_cast<float>(n);
    for (int i = 0; i < n; ++i) {
        out.push_back(a + (b - a) * static_cast<float>(i) / denom);
    }
    return out;
}

HermeticCoords diviner(const QByteArray &hexSeed) {
    constexpr float PHI_EULER = 0.3678794411f; /* 1/e */
    const float raw_a = static_cast<float>(hexVal(hexSeed,  0, 4)) / 65535.0f;
    const float raw_m = static_cast<float>(hexVal(hexSeed,  4, 4)) / 65535.0f;
    const float raw_e = static_cast<float>(hexVal(hexSeed,  8, 4)) / 65535.0f;

    HermeticCoords c;
    c.alpha = ((raw_a * ETA * F / H) * (1.0f + D) * 10.0f) - 5.0f;
    c.mu    = (raw_m * 15.0f) * PHI_EULER + F;
    c.eps   = std::max(D, raw_e * 2.0f);
    c.zoom  = static_cast<float>(hexVal(hexSeed, 12, 2) % 20) + H * 10.0f;
    return c;
}

} /* namespace flower */
