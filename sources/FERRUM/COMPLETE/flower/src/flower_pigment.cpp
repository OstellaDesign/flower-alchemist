/*
 * flower_pigment.cpp -- Gray-Scott implementation.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include "flower_pigment.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace flower {

void PigmentField::seed(uint32_t seedVal, int gridSize, int iterations) {
    m_grid = std::max(16, gridSize);
    const int N = m_grid;
    std::vector<float> U(N * N, 1.0f);
    std::vector<float> V(N * N, 0.0f);

    /* Canonical Gray-Scott params for spotted patterns. */
    const float F  = 0.037f;  /* feed rate   */
    const float K  = 0.060f;  /* kill rate   */
    const float Du = 0.16f;   /* U diffusion */
    const float Dv = 0.08f;   /* V diffusion */
    const float dt = 1.0f;

    /* Hash-seeded initial perturbations -- small V blobs scattered on a
       uniform U sea. 5-10 seed blobs per field, placed deterministically. */
    std::mt19937 rng(seedVal);
    std::uniform_real_distribution<float> uPos(0.15f, 0.85f);
    std::uniform_int_distribution<int>   uBlobs(5, 10);
    const int nBlobs = uBlobs(rng);
    for (int b = 0; b < nBlobs; ++b) {
        const int bx = static_cast<int>(uPos(rng) * N);
        const int by = static_cast<int>(uPos(rng) * N);
        const int bRad = 2 + (b % 3);
        for (int dy = -bRad; dy <= bRad; ++dy) {
            for (int dx = -bRad; dx <= bRad; ++dx) {
                if (dx * dx + dy * dy > bRad * bRad) continue;
                const int x = bx + dx;
                const int y = by + dy;
                if (x < 0 || x >= N || y < 0 || y >= N) continue;
                U[y * N + x] = 0.5f;
                V[y * N + x] = 0.25f;
            }
        }
    }

    std::vector<float> dU(N * N, 0.0f);
    std::vector<float> dV(N * N, 0.0f);

    auto idx = [N](int x, int y) {
        /* Toroidal wrap to avoid border artifacts. */
        if (x < 0)  x += N;
        if (x >= N) x -= N;
        if (y < 0)  y += N;
        if (y >= N) y -= N;
        return y * N + x;
    };

    for (int it = 0; it < iterations; ++it) {
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int i = idx(x, y);
                /* 5-point Laplacian (4-neighbour). */
                const float lapU = U[idx(x - 1, y)] + U[idx(x + 1, y)]
                                 + U[idx(x, y - 1)] + U[idx(x, y + 1)]
                                 - 4.0f * U[i];
                const float lapV = V[idx(x - 1, y)] + V[idx(x + 1, y)]
                                 + V[idx(x, y - 1)] + V[idx(x, y + 1)]
                                 - 4.0f * V[i];
                const float uv2 = U[i] * V[i] * V[i];
                dU[i] = Du * lapU - uv2 + F * (1.0f - U[i]);
                dV[i] = Dv * lapV + uv2 - (F + K) * V[i];
            }
        }
        for (int i = 0; i < N * N; ++i) {
            U[i] += dt * dU[i];
            V[i] += dt * dV[i];
            /* Clamp to [0, 1] to avoid numerical blow-ups */
            if (U[i] < 0.0f) U[i] = 0.0f; if (U[i] > 1.0f) U[i] = 1.0f;
            if (V[i] < 0.0f) V[i] = 0.0f; if (V[i] > 1.0f) V[i] = 1.0f;
        }
    }

    /* Use V (the activator concentration) as the pigment intensity. */
    m_field = std::move(V);
}

float PigmentField::sampleUV(float u, float v, bool interpolate) const {
    if (m_field.empty() || m_grid <= 0) return 0.0f;
    /* Clamp to [0, 1) with toroidal wrap for safety */
    u -= std::floor(u);
    v -= std::floor(v);
    const float gridX = u * m_grid;
    const float gridY = v * m_grid;
    const int x = std::min(m_grid - 1, static_cast<int>(gridX));
    const int y = std::min(m_grid - 1, static_cast<int>(gridY));
    const float a = m_field[y * m_grid + x];
    if (!interpolate) return a;

    const int nx = (x + 1) % m_grid;
    const int ny = (y + 1) % m_grid;
    const float dx = gridX - x;
    const float dy = gridY - y;
    const float top = a + dx * (m_field[y * m_grid + nx] - a);
    const float bottomLeft = m_field[ny * m_grid + x];
    const float bottom = bottomLeft + dx * (m_field[ny * m_grid + nx] - bottomLeft);
    return top + dy * (bottom - top);
}

float PigmentField::sampleAngular(float theta) const {
    if (m_field.empty()) return 0.0f;
    /* Map theta to a circular sample path at radius 0.35 (inner petal zone) */
    constexpr float sampleRadius = 0.35f;
    const float u = 0.5f + sampleRadius * std::cos(theta);
    const float v = 0.5f + sampleRadius * std::sin(theta);
    return sampleUV(u, v);
}

QColor PigmentField::tint(QColor base, QColor accent, float theta, float amount) const {
    if (!ready()) return base;
    const float t = std::min(1.0f, std::max(0.0f, sampleAngular(theta) * amount * 3.0f));
    /* LERP base <-> accent by t */
    const int r = static_cast<int>(base.red()   * (1.0f - t) + accent.red()   * t);
    const int g = static_cast<int>(base.green() * (1.0f - t) + accent.green() * t);
    const int b = static_cast<int>(base.blue()  * (1.0f - t) + accent.blue()  * t);
    return QColor(std::min(255, std::max(0, r)),
                  std::min(255, std::max(0, g)),
                  std::min(255, std::max(0, b)));
}

} /* namespace flower */
