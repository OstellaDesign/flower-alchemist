/*
 * flower_builder.cpp -- Stage B: 10 generator ports from flower-alchemist.py.
 *
 * Each _generate_<genus>() function is ported line-by-line from the Python
 * source at ANIMA/COMPLETE/flower-alchemist.py. Gaussian-lobe envelopes
 * (petalLobes) are preserved verbatim to keep aesthetic parity with the
 * Python output; the Gielis superformula is available in flower_math.h
 * for per-genus override in later stages.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include "flower_builder.h"
#include "flower_anomalia.h"
#include "flower_syndromes.h"
#include "flower_pigment.h"
#include "flower_inflorescence.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

namespace flower {

/* ======== Helpers ======== */

/* Convert a polar (theta, r) pair array to a PetalCurve (x, y polyline). */
static PetalCurve polarToCurve(const std::vector<float> &theta,
                               const std::vector<float> &r,
                               const QColor &color,
                               float strokeWidth,
                               float alpha = 1.0f)
{
    PetalCurve c;
    c.color = color;
    c.strokeWidth = strokeWidth;
    c.alpha = alpha;
    const size_t n = std::min(theta.size(), r.size());
    c.xs.reserve(n + 1);
    c.ys.reserve(n + 1);
    for (size_t i = 0; i < n; ++i) {
        c.xs.push_back(r[i] * std::cos(theta[i]));
        c.ys.push_back(r[i] * std::sin(theta[i]));
    }
    /* Close closed-loop curves */
    if (!c.xs.empty()) {
        c.xs.push_back(c.xs.front());
        c.ys.push_back(c.ys.front());
    }
    return c;
}

/* Python's _weave_in tail taper for spiral multi-wind generators. */
static void weaveIn(std::vector<float> &theta,
                    std::vector<float> &rMain,
                    std::vector<float> &rSec,
                    int nTaper = 60)
{
    if (theta.size() < 2) return;
    const float tEnd    = theta.back();
    const float r1End   = rMain.back();
    const float r2End   = rSec.back();
    const float tStart  = theta.front();
    const float r1Start = rMain.front();
    const float r2Start = rSec.front();
    (void)tStart;

    const float taperSpan = TAU / std::max(6.0f, static_cast<float>(theta.size()) / 200.0f);
    for (int i = 0; i < nTaper; ++i) {
        const float frac = (nTaper > 1) ? static_cast<float>(i) / static_cast<float>(nTaper - 1) : 0.0f;
        const float ease = 0.5f * (1.0f + std::cos(frac * PI_F));  /* 1 -> 0 */
        theta.push_back(tEnd + frac * taperSpan);
        rMain.push_back(r1Start + (r1End - r1Start) * ease);
        rSec .push_back(r2Start + (r2End - r2Start) * ease);
    }
}

/* ======== FlowerBuilder plumbing ======== */

FlowerBuilder::FlowerBuilder() = default;

void FlowerBuilder::setAging(float a) {
    m_aging = (a < 0.0f) ? 0.0f : (a > 1.0f ? 1.0f : a);
    /* Derive the effective anomaly rate from aging on each set call. */
    m_anomalyRate = effectiveAnomalyRate(m_aging, 0.03f);
}

FlowerState FlowerBuilder::build(const QString &seed, BloomLayout layout, PigmentStyle pigment) {
    const QByteArray hex = sha256Hex(seed);
    m_hash.seed(hex);
    FlowerRecipe recipe = populateRecipe(hex);
    recipe.layout = layout;
    recipe.pigment = pigment;
    FlowerState state = buildFromRecipe(recipe);
    state.seed = seed;
    return state;
}

static float bloomRadius(const FlowerState &state) {
    float radiusSquared = 0.01f;
    for (const auto *curves : {&state.petals, &state.secondary}) {
        for (const auto &curve : *curves) {
            for (size_t i = 0; i < curve.xs.size(); ++i) {
                const float x = curve.xs[i];
                const float y = curve.ys[i];
                radiusSquared = std::max(radiusSquared, x * x + y * y);
            }
        }
    }
    return std::sqrt(radiusSquared);
}

static QColor pigmentColor(const FlowerRecipe &recipe, float mix) {
    return QColor(
        static_cast<int>(recipe.c1.red() * (1.0f - mix) + recipe.c2.red() * mix),
        static_cast<int>(recipe.c1.green() * (1.0f - mix) + recipe.c2.green() * mix),
        static_cast<int>(recipe.c1.blue() * (1.0f - mix) + recipe.c2.blue() * mix));
}

static void applyPigment(FlowerState &state) {
    if (state.petals.empty()) return;
    const FlowerRecipe &recipe = state.recipe;
    const uint32_t seed = static_cast<uint32_t>(
        (std::hash<float>{}(recipe.alpha) * 31u) ^
        (std::hash<float>{}(recipe.mu) * 17u) ^
        (std::hash<float>{}(recipe.eps) * 11u));
    PigmentField field;
    field.seed(seed, 64, 120);

    if (recipe.pigment == PigmentStyle::Uniform) {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k)
            sum += field.sampleAngular((static_cast<float>(k) / 4.0f) * 2.0f * PI_F);
        const QColor color = pigmentColor(recipe, std::clamp(sum * 0.65f, 0.0f, 1.0f));
        for (auto &curve : state.petals) {
            if (curve.xs.size() >= 2) curve.color = color;
        }
        return;
    }

    // Sample in specimen coordinates so markings follow the material as it wilts.
    const float uvScale = 0.46f / bloomRadius(state);
    constexpr float colorSteps = 24.0f;
    for (auto &curve : state.petals) {
        if (curve.xs.size() < 2) continue;
        curve.segmentColors.reserve(curve.xs.size() - 1);
        for (size_t i = 1; i < curve.xs.size(); ++i) {
            const float x = (curve.xs[i - 1] + curve.xs[i]) * 0.5f;
            const float y = (curve.ys[i - 1] + curve.ys[i]) * 0.5f;
            const float intensity = field.sampleUV(0.5f + x * uvScale, 0.5f + y * uvScale, true);
            const float mix = std::clamp(intensity * 4.0f, 0.0f, 1.0f);
            curve.segmentColors.push_back(pigmentColor(recipe, std::round(mix * colorSteps) / colorSteps));
        }
    }
}

static void arrangeCluster(FlowerState &state) {
    const float radius = bloomRadius(state);
    const auto marks = cymoseScatter(1, 3, 1.85f * radius);
    const FlowerState bloom = state;
    state.scatterSize.resize(state.scatterX.size(), 4.0f);
    for (size_t i = 1; i < marks.size(); ++i) {
        const auto &mark = marks[i];
        const float c = std::cos(mark.heading) * mark.scale;
        const float s = std::sin(mark.heading) * mark.scale;
        auto xAt = [&](float x, float y) { return mark.x + c * x - s * y; };
        auto yAt = [&](float x, float y) { return mark.y + s * x + c * y; };
        auto appendCurves = [&](const auto &source, auto &destination) {
            for (auto curve : source) {
                for (size_t j = 0; j < curve.xs.size(); ++j) {
                    const float x = curve.xs[j];
                    const float y = curve.ys[j];
                    curve.xs[j] = xAt(x, y);
                    curve.ys[j] = yAt(x, y);
                }
                curve.strokeWidth *= mark.scale;
                destination.push_back(std::move(curve));
            }
        };
        appendCurves(bloom.petals, state.petals);
        appendCurves(bloom.secondary, state.secondary);
        for (size_t j = 0; j < bloom.scatterX.size(); ++j) {
            state.scatterX.push_back(xAt(bloom.scatterX[j], bloom.scatterY[j]));
            state.scatterY.push_back(yAt(bloom.scatterX[j], bloom.scatterY[j]));
            const float size = j < bloom.scatterSize.size() ? bloom.scatterSize[j] : 4.0f;
            state.scatterSize.push_back(size * mark.scale);
        }
        PetalCurve stem;
        stem.color = state.recipe.c1;
        stem.color.setAlpha(110);
        stem.strokeWidth = 1.2f;
        for (int step = 0; step <= 20; ++step) {
            const float t = static_cast<float>(step) / 20.0f;
            const float bend = std::sin(t * PI_F) * 0.14f;
            stem.xs.push_back(mark.x * t - mark.y * bend);
            stem.ys.push_back(mark.y * t + mark.x * bend);
        }
        state.stems.push_back(std::move(stem));
    }
}

FlowerState wiltBloom(const FlowerState &pristine, float aging) {
    FlowerState state = pristine;
    state.recipe.aging = aging;
    state.recipe.turgor = effectiveTurgor(aging);
    if (state.recipe.turgor >= 0.99f) return state;

    const float wilt = 1.0f - state.recipe.turgor;
    const float droopStrength = wilt * wilt * 0.55f;
    const float radialScale = 1.0f - wilt * 0.22f;
    auto droop = [&](float &x, float &y) {
        x *= radialScale;
        y *= radialScale;
        const float radius = std::sqrt(x * x + y * y);
        y -= droopStrength * std::pow(radius, 1.35f);
    };
    for (auto *curves : {&state.stems, &state.petals, &state.secondary}) {
        for (auto &curve : *curves) {
            for (size_t i = 0; i < curve.xs.size(); ++i) droop(curve.xs[i], curve.ys[i]);
        }
    }
    for (size_t i = 0; i < state.scatterX.size(); ++i) droop(state.scatterX[i], state.scatterY[i]);
    return state;
}

static void applyPostProcess(FlowerState &s) {
    const FlowerRecipe &r = s.recipe;
    applyPigment(s);
    if (r.layout == BloomLayout::Cluster) arrangeCluster(s);

    /* ---- Turgor droop (V.5.2 hierarchical material / wilting) ---- */
    if (r.turgor < 0.99f) {
        const float wilt = 1.0f - r.turgor;
        /* Downward axial bias: high turgor keeps petals upright; low
           turgor bends them earthward. Effect scales quadratically for
           a more dramatic visual at low turgor. */
        const float droopStrength = wilt * wilt * 0.45f;
        /* Radial shrink mirrors the synthesis recipe: wilted flower
           shrinks toward the hub as turgor falls. */
        const float radialScale = 1.0f - wilt * 0.2f;
        auto droop = [&](std::vector<PetalCurve> &curves) {
            for (auto &c : curves) {
                for (size_t i = 0; i < c.xs.size(); ++i) {
                    c.xs[i] *= radialScale;
                    c.ys[i] *= radialScale;
                    /* Droop is larger for points further from hub */
                    const float rFromHub = std::sqrt(c.xs[i] * c.xs[i]
                                                    + c.ys[i] * c.ys[i]);
                    c.ys[i] -= droopStrength * rFromHub;
                }
            }
        };
        droop(s.stems);
        droop(s.petals);
        droop(s.secondary);
        for (size_t i = 0; i < s.scatterX.size(); ++i) {
            s.scatterX[i] *= radialScale;
            s.scatterY[i] *= radialScale;
            const float rFromHub = std::sqrt(s.scatterX[i] * s.scatterX[i]
                                            + s.scatterY[i] * s.scatterY[i]);
            s.scatterY[i] -= droopStrength * rFromHub;
        }
    }
}

FlowerState FlowerBuilder::buildFromRecipe(const FlowerRecipe &recipe) {
    FlowerState s;
    switch (recipe.genus) {
        case Genus::ROSA:          s = generateRosa(recipe); break;
        case Genus::HELIANTHUS:    s = generateHelianthus(recipe); break;
        case Genus::DAHLIA:        s = generateDahlia(recipe); break;
        case Genus::CHRYSANTHEMUM: s = generateChrysanthemum(recipe); break;
        case Genus::TULIPA:        s = generateTulipa(recipe); break;
        case Genus::PLUMERIA:      s = generatePlumeria(recipe); break;
        case Genus::LILIUM:        s = generateLilium(recipe); break;
        case Genus::ORCHID:        s = generateOrchid(recipe); break;
        case Genus::ASTERACEAE:    s = generateAsteraceae(recipe); break;
        case Genus::PROTEA:        s = generateProtea(recipe); break;
        case Genus::RANUNCULUS:    s = generateRanunculus(recipe); break;
        case Genus::PAPAVER:       s = generatePapaver(recipe); break;
        case Genus::MAGNOLIA:      s = generateMagnolia(recipe); break;
        case Genus::CAMPANULA:     s = generateCampanula(recipe); break;
        case Genus::VIOLA:         s = generateViola(recipe); break;
        case Genus::HIBISCUS:      s = generateHibiscus(recipe); break;
        case Genus::DIANTHUS:      s = generateDianthus(recipe); break;
        case Genus::NYMPHAEA:      s = generateNymphaea(recipe); break;
        case Genus::IRIS:          s = generateIris(recipe); break;
        case Genus::SALVIA:        s = generateSalvia(recipe); break;
        default:                   s = generateGeneric(recipe); break;
    }
    applyPostProcess(s);
    return s;
}


void FlowerBuilder::applyPointAnomalies(const FlowerRecipe &r,
                                        std::vector<float> &theta,
                                        std::vector<float> &rMain,
                                        std::vector<float> &rSec,
                                        int seedOffset) const
{
    if (r.anomalyRate <= 0.0f || theta.empty()) return;
    /* Use decorrelated hashNoise streams per-point. We already have m_hash
       seeded from the cultivar hex; offset the indexing per generator so
       no two generators roll identical anomaly patterns. */
    const int n = static_cast<int>(theta.size());
    for (int i = 0; i < n; ++i) {
        const float rollSample = m_hash.at(i * 3 + seedOffset + 0);
        const float typeSample = m_hash.at(i * 3 + seedOffset + 1);
        const float signSample = m_hash.at(i * 3 + seedOffset + 2);
        const AnomalyKind kind = rollAnomalyKind(rollSample, typeSample, r.anomalyRate);
        switch (kind) {
            case AnomalyKind::ANGLE_JITTER:
                theta[i] = applyAngleJitter(theta[i], signSample);
                break;
            case AnomalyKind::RADIAL_JITTER:
                rMain[i] = applyRadialJitter(rMain[i], signSample);
                rSec [i] = applyRadialJitter(rSec [i], signSample);
                break;
            case AnomalyKind::PARASTICHY_TRANSITION:
                /* At the point level this surfaces as a localized radial
                   perturbation toward the next Fibonacci shell -- conceptually
                   the primordium "jumped" to the next parastichy. Apply a
                   5% radial nudge scaled by the sign sample. */
                rMain[i] = applyRadialJitter(rMain[i], signSample * 1.6f);
                break;
            case AnomalyKind::MEROSITY_DRIFT:
                /* Point-level merosity shift is not visible per-primordium;
                   it's a whorl-level effect. Treated as angle jitter here to
                   break the per-petal symmetry subtly. Full whorl drift
                   handled in populateRecipe via petal-count perturbation. */
                theta[i] = applyAngleJitter(theta[i], signSample * 0.6f);
                break;
            case AnomalyKind::NONE:
            default:
                break;
        }
    }
}

/* Parse the two hex chars at offset as a single byte value. The hex
   string is the ASCII representation of the SHA-256 digest (length 64);
   we need to reconstruct the raw byte to match what genusFromByte
   expects. */
static uint8_t hexByte(const QByteArray &hex, int offset) {
    auto hx = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return 0;
    };
    if (offset + 1 >= hex.size()) return 0;
    return static_cast<uint8_t>((hx(hex[offset]) << 4) | hx(hex[offset + 1]));
}

FlowerRecipe FlowerBuilder::populateRecipe(const QByteArray &hex) const {
    FlowerRecipe r;
    r.anomalyRate = m_anomalyRate;
    r.aging       = m_aging;
    r.turgor      = effectiveTurgor(m_aging);

    if (!hex.isEmpty())
        r.genus = genusFromByte(hexByte(hex, 0));

    const HermeticCoords c = diviner(hex);
    r.alpha = c.alpha;
    r.mu    = c.mu;
    r.eps   = c.eps;

    const uint8_t pbyte = hexByte(hex, 4);
    r.petals = 3 + (pbyte % 10);

    /* Whorl-level merosity drift: if a single anomaly roll fires at high
       aging, perturb the petal count by +-1. Applied once per build; not
       per-primordium (which is handled in applyPointAnomalies). */
    if (m_anomalyRate > 0.0f) {
        const float rollSample = m_hash.at(37);
        const float signSample = m_hash.at(41);
        const AnomalyKind kind = rollAnomalyKind(rollSample, m_hash.at(39),
                                                 m_anomalyRate * 3.0f);
        if (kind == AnomalyKind::MEROSITY_DRIFT) {
            r.petals = std::max(3, r.petals + merositySign(signSample));
        }
    }

    r.twist   = m_hash.at(11) * 0.5f;
    r.flare   = 0.3f + std::fabs(m_hash.at(17)) * 0.4f;
    r.strain  = std::fabs(m_hash.at(23)) * 0.3f;
    r.layers  = 1 + (hex.size() > 4 ? (static_cast<uint8_t>(hex[4]) % 3) : 0);

    /* Palette: choose via pollination syndrome. If the genus has a
       canonical syndrome affinity (Stage D), use it; otherwise pick
       one from the hash. Each syndrome carries a curated (c1, c2)
       palette tuned to the pollinator's visual signature. */
    const int genusIdx = static_cast<int>(r.genus);
    const int affinity = defaultSyndromeForGenus(genusIdx);
    int synIdx;
    if (affinity >= 0) {
        synIdx = affinity;
    } else {
        const uint8_t sbyte = hexByte(hex, 14);
        synIdx = sbyte % static_cast<int>(Syndrome::NUM_SYNDROMES);
    }
    const SyndromePalette &sp = syndromePalette(static_cast<Syndrome>(synIdx));
    r.c1 = sp.c1;
    r.c2 = sp.c2;

    return r;
}

/* ======== Shared rosette (Stage C default for extended genera) ======== */
FlowerState FlowerBuilder::buildRosette(const FlowerRecipe &r, float baseRadius) const {
    FlowerState s;
    s.recipe = r;
    const auto theta = linspace(0.0f, TAU, 256, false);
    std::vector<float> radii(theta.size());
    for (size_t i = 0; i < theta.size(); ++i) {
        const float rr = gielis(theta[i], r.gielis_m, r.gielis_n1,
                                r.gielis_n2, r.gielis_n3, r.gielis_a, r.gielis_b);
        radii[i] = baseRadius * rr * r.turgor;
    }
    s.petals.push_back(polarToCurve(theta, radii, r.c1, 1.4f));
    return s;
}

/* ===================================================================
 * 1. ROSA -- nested spiral whorls with decreasing amplitude per layer.
 *    Multi-wind; uses weave-in taper on each layer. Ported from
 *    flower-alchemist.py:147 _generate_rosa.
 * =================================================================== */
FlowerState FlowerBuilder::generateRosa(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                               + QString::number(r.mu));
    /* Reseed to produce decorrelated but seed-reproducible noise for Rosa. */
    auto noise = hashNoiseArray(sha256Hex(QString::fromUtf8(genusName(r.genus))
                                          + QString::number(r.alpha)), 40, 0);
    const int nLayers = 2 + static_cast<int>(std::fabs(noise[0]) * 1.5f);
    constexpr int PTS_PER_LAYER = 600;
    constexpr float MAX_THETA   = 4.0f * PI_F;

    for (int layer = 0; layer < nLayers; ++layer) {
        const float layerScale  = 1.0f - layer * 0.22f;
        const float layerOffset = layer * 0.4f + noise[layer % noise.size()] * 0.15f;
        const float startR = 0.15f + layer * 0.1f;
        const float targetR = 2.8f * F * layerScale;

        std::vector<float> theta(PTS_PER_LAYER);
        for (int i = 0; i < PTS_PER_LAYER; ++i)
            theta[i] = (static_cast<float>(i) / static_cast<float>(PTS_PER_LAYER - 1)) * MAX_THETA + layerOffset;

        std::vector<float> decay(PTS_PER_LAYER, 1.0f);
        const int tuckStart = static_cast<int>(PTS_PER_LAYER * 0.75f);
        for (int i = tuckStart; i < PTS_PER_LAYER; ++i) {
            const float tv = PI_F * static_cast<float>(i - tuckStart)
                           / static_cast<float>(PTS_PER_LAYER - tuckStart - 1);
            decay[i] = 0.5f * (1.0f + std::cos(tv));
        }

        const float waveAmp = 0.35f * layerScale
                            * (1.0f + noise[(layer + 5) % noise.size()] * 0.2f);
        std::vector<float> rMain(PTS_PER_LAYER);
        std::vector<float> rSec (PTS_PER_LAYER);
        for (int i = 0; i < PTS_PER_LAYER; ++i) {
            const float prog = static_cast<float>(i) / static_cast<float>(PTS_PER_LAYER - 1);
            const float baseR = startR + (targetR - startR) * prog;
            const float wave  = std::cos((theta[i] + baseR * r.twist) * static_cast<float>(r.petals))
                              * waveAmp * baseR;
            const float wobble = std::sin(theta[i] * r.strain * 0.3f) * 0.02f * baseR;
            rMain[i] = std::max(0.01f, (baseR + wave + wobble) * decay[i]);
            rSec [i] = std::max(0.01f, (baseR - wave * 0.5f + wobble) * decay[i]);
        }

        weaveIn(theta, rMain, rSec);
        s.petals.push_back(polarToCurve(theta, rMain, r.c1, 1.3f));
        s.secondary.push_back(polarToCurve(theta, rSec, r.c2, 0.9f));
    }

    /* Stamen scatter */
    std::mt19937 rng(static_cast<uint32_t>(
        hashNoiseArray(hex, 1).empty() ? 1u : static_cast<uint32_t>(std::hash<std::string>{}(hex.toStdString()))));
    std::uniform_real_distribution<float> uThe(0.0f, TAU);
    std::uniform_real_distribution<float> uR(0.05f, 0.4f);
    std::uniform_real_distribution<float> uS(2.0f, 8.0f);
    const int nStamen = static_cast<int>(r.petals * 1.5f);
    for (int i = 0; i < nStamen; ++i) {
        const float t = uThe(rng), rr = uR(rng), ss = uS(rng);
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(ss);
    }
    return s;
}

/* ===================================================================
 * 2. HELIANTHUS -- sunflower: disc + ray florets + Vogel phyllotaxis.
 * =================================================================== */
FlowerState FlowerBuilder::generateHelianthus(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 5);
    constexpr int N_PTS = 800;

    const int rayCount = std::max(13, r.petals + 8);
    const float discR = 1.2f;
    const float petalLen = 1.0f + r.flare * 0.4f;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    const auto lobes = petalLobes(theta, rayCount, 0.08f);

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        const float rayVar = 1.0f + std::sin(theta[i] * rayCount * 0.5f) * noise[1] * 0.12f;
        rMain[i] = discR + lobes[i] * petalLen * rayVar;
        rSec [i] = discR + lobes[i] * 0.3f;
    }

    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.4f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.9f));

    /* Vogel phyllotaxis seed scatter */
    const int nSeeds = static_cast<int>(120 + std::fabs(noise[0]) * 60);
    for (int i = 0; i < nSeeds; ++i) {
        const float th = static_cast<float>(i) * GOLDEN_ANGLE;
        const float rr = discR * std::sqrt(static_cast<float>(i) / static_cast<float>(nSeeds)) * 0.95f;
        const float sz = 3.0f + noise[i % noise.size()] * 1.5f;
        s.scatterX.push_back(rr * std::cos(th));
        s.scatterY.push_back(rr * std::sin(th));
        s.scatterSize.push_back(sz);
    }
    return s;
}

/* ===================================================================
 * 3. DAHLIA -- concentric staggered rings of pointed petals.
 * =================================================================== */
FlowerState FlowerBuilder::generateDahlia(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 10);
    const int nRings = 3 + static_cast<int>(std::fabs(noise[0]) * 2.0f);
    constexpr int PTS_PER_RING = 400;

    for (int ring = 0; ring < nRings; ++ring) {
        const float ringR = 0.4f + ring * 0.55f;
        const int ringPetals = r.petals + ring * 2;
        const float ringOffset = static_cast<float>(ring) * PI_F / std::max(1, ringPetals);
        const float petalWidth = std::max(0.08f, 0.15f - ring * 0.01f);
        const float lobeHeight = (0.4f + ring * 0.12f)
                               * (1.0f + noise[(ring * 3) % noise.size()] * 0.1f);

        const auto theta = linspace(0.0f, TAU, PTS_PER_RING, false);
        const auto lobes = petalLobes(theta, ringPetals, petalWidth, ringOffset);

        std::vector<float> rMain(PTS_PER_RING), rSec(PTS_PER_RING);
        for (int i = 0; i < PTS_PER_RING; ++i) {
            rMain[i] = ringR + lobes[i] * lobeHeight;
            rSec [i] = ringR + lobes[i] * lobeHeight * 0.3f;
        }
        s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.3f));
        s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.8f));
    }

    std::mt19937 rng(static_cast<uint32_t>(std::hash<std::string>{}(hex.toStdString())));
    std::uniform_real_distribution<float> uThe(0.0f, TAU);
    std::uniform_real_distribution<float> uR(0.05f, 0.3f);
    std::uniform_real_distribution<float> uS(3.0f, 10.0f);
    const int nSc = r.petals * 2;
    for (int i = 0; i < nSc; ++i) {
        const float t = uThe(rng), rr = uR(rng), ss = uS(rng);
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(ss);
    }
    return s;
}

/* ===================================================================
 * 4. CHRYSANTHEMUM -- many narrow thread-like ray petals.
 * =================================================================== */
FlowerState FlowerBuilder::generateChrysanthemum(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 20);
    const int rayCount = std::max(24, r.petals * 3);
    constexpr int N_PTS = 1000;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    const auto lobes = petalLobes(theta, rayCount, 0.04f);

    std::vector<float> lengthVar(N_PTS, 0.0f);
    for (int rr = 0; rr < rayCount; ++rr) {
        const float center = (static_cast<float>(rr) / static_cast<float>(rayCount)) * TAU;
        for (int i = 0; i < N_PTS; ++i) {
            const float d = wrapAngle(theta[i] - center);
            const float mask = std::exp(-(d * d) / 0.005f);
            lengthVar[i] += mask * noise[rr % noise.size()] * 0.3f;
        }
    }

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        rMain[i] = 0.4f + lobes[i] * (1.6f + r.flare * 0.4f) + lengthVar[i];
        rSec [i] = 0.4f + lobes[i] * 0.5f;
    }
    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.2f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.8f));

    std::mt19937 rng(static_cast<uint32_t>(std::hash<std::string>{}(hex.toStdString())));
    std::uniform_real_distribution<float> uThe(0.0f, TAU);
    std::uniform_real_distribution<float> uR(0.02f, 0.35f);
    std::uniform_real_distribution<float> uS(1.0f, 5.0f);
    const int nSc = static_cast<int>(rayCount * 0.8f);
    for (int i = 0; i < nSc; ++i) {
        const float t = uThe(rng), rr = uR(rng), ss = uS(rng);
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(ss);
    }
    return s;
}

/* ===================================================================
 * 5. TULIPA -- 6 broad cup-shape tepals.
 * =================================================================== */
FlowerState FlowerBuilder::generateTulipa(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 30);
    constexpr int N_PTS = 600;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    const auto lobes = petalLobes(theta, 6, 0.30f);

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        const float cup = 1.0f + smoothstep(0.3f, 0.8f, lobes[i]) * r.flare * 0.2f;
        rMain[i] = 1.0f + lobes[i] * 1.2f * cup;
        rSec [i] = 1.0f + lobes[i] * 0.4f;
    }
    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.5f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.9f));

    /* Central stigma + 6 stamens */
    s.scatterX.push_back(0.15f * std::cos(noise[0] * 0.02f));
    s.scatterY.push_back(0.15f * std::sin(noise[0] * 0.02f));
    s.scatterSize.push_back(30.0f);
    for (int i = 0; i < 6; ++i) {
        const float t = (static_cast<float>(i) / 6.0f) * TAU + noise[i + 1] * 0.08f;
        const float rr = 0.4f + noise[i + 7] * 0.1f;
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(12.0f);
    }
    return s;
}

/* ===================================================================
 * 6. PLUMERIA -- 5 propeller petals with twist.
 * =================================================================== */
FlowerState FlowerBuilder::generatePlumeria(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 40);
    constexpr int N_PTS = 600;
    constexpr int N_PETALS = 5;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    std::vector<float> rBase(N_PTS, 0.0f);
    for (int p = 0; p < N_PETALS; ++p) {
        const float center = (static_cast<float>(p) / static_cast<float>(N_PETALS)) * TAU;
        for (int i = 0; i < N_PTS; ++i) {
            const float d = wrapAngle(theta[i] - center);
            const float skew = 1.0f + r.twist * 2.0f;
            float petal = std::exp(-(d * d) / (0.15f * skew)) * 1.8f;
            petal += std::exp(-((d - 0.15f) * (d - 0.15f)) / 0.08f) * 0.4f;
            rBase[i] += petal;
        }
    }
    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        rMain[i] = 0.3f + rBase[i] * (1.0f + noise[0] * 0.05f);
        rSec [i] = 0.3f + rBase[i] * 0.4f;
    }
    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.4f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.9f));

    const float sizes[3] = {15.0f, 10.0f, 8.0f};
    for (int i = 0; i < 3; ++i) {
        const float t = noise[i] * 0.3f;
        const float rr = 0.15f + noise[i + 3] * 0.05f;
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(sizes[i]);
    }
    return s;
}

/* ===================================================================
 * 7. LILIUM -- 6 tepals (3 petals + 3 sepals), recurved tips.
 * =================================================================== */
FlowerState FlowerBuilder::generateLilium(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 15);
    constexpr int N_PTS = 600;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    const auto lobesMain = petalLobes(theta, 6, 0.22f);
    const auto lobesAlt  = petalLobes(theta, 3, 0.20f, PI_F / 6.0f);

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        const float recurve = lobesMain[i] * r.flare * 0.3f;
        rMain[i] = 0.8f + lobesMain[i] * 1.8f + lobesAlt[i] * 0.3f + recurve;
        rSec [i] = 0.8f + lobesMain[i] * 0.6f + lobesAlt[i] * 0.15f;
    }
    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.5f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.9f));

    for (int i = 0; i < 6; ++i) {
        const float t = (static_cast<float>(i) / 6.0f) * TAU + noise[i] * 0.1f;
        const float rr = 0.6f + noise[i + 6] * 0.15f;
        const float ss = 25.0f + noise[i + 12] * 8.0f;
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(ss);
    }
    /* Central ovary */
    s.scatterX.push_back(0.1f * std::cos(noise[18] * 0.05f));
    s.scatterY.push_back(0.1f * std::sin(noise[18] * 0.05f));
    s.scatterSize.push_back(40.0f);
    return s;
}

/* ===================================================================
 * 8. ORCHID -- bilateral zygomorphic: 3 sepals + 2 petals + labellum.
 * =================================================================== */
FlowerState FlowerBuilder::generateOrchid(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 25);
    constexpr int N_PTS = 800;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    const auto sepals   = petalLobes(theta, 3, 0.20f, 0.0f);
    const auto laterals = petalLobes(theta, 2, 0.18f, (2.0f * PI_F) / 3.0f);

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        const float dLab = wrapAngle(theta[i] - PI_F);
        const float labellum = std::exp(-(dLab * dLab) / (2.0f * 0.35f * 0.35f))
                             * (1.5f + r.flare * 0.5f);
        const float bilateral = 1.0f + std::cos(theta[i] + PI_F) * 0.12f;
        rMain[i] = (0.6f + sepals[i] * 1.2f + laterals[i] * 0.8f + labellum) * bilateral;
        rSec [i] = (0.6f + sepals[i] * 0.4f + laterals[i] * 0.25f) * bilateral;
    }
    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.5f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.9f));

    /* Column + small details */
    s.scatterX.push_back(0.25f * std::cos(0.0f + noise[0] * 0.05f));
    s.scatterY.push_back(0.25f * std::sin(0.0f + noise[0] * 0.05f));
    s.scatterSize.push_back(35.0f);
    for (int i = 0; i < 4; ++i) {
        const float t  = noise[i + 1] * 0.3f;
        const float rr = 0.12f + noise[i + 5] * 0.05f;
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(8.0f);
    }
    return s;
}

/* ===================================================================
 * 9. ASTERACEAE -- daisy: pointed ray florets + small disc + Vogel.
 * =================================================================== */
FlowerState FlowerBuilder::generateAsteraceae(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 35);
    const int rayCount = std::max(13, r.petals + 5);
    constexpr int N_PTS = 800;

    const auto theta = linspace(0.0f, TAU, N_PTS, false);
    const auto lobes = petalLobes(theta, rayCount, 0.06f);
    const float discR = 0.8f;

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        rMain[i] = discR + lobes[i] * (1.4f + r.flare * 0.3f);
        rSec [i] = discR + lobes[i] * 0.3f;
    }
    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.4f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.8f));

    const int nDisc = static_cast<int>(80 + std::fabs(noise[0]) * 40);
    for (int i = 0; i < nDisc; ++i) {
        const float th = static_cast<float>(i) * GOLDEN_ANGLE;
        const float rr = discR * std::sqrt(static_cast<float>(i) / static_cast<float>(nDisc)) * 0.9f;
        const float sz = 2.5f + noise[i % noise.size()] * 1.0f;
        s.scatterX.push_back(rr * std::cos(th));
        s.scatterY.push_back(rr * std::sin(th));
        s.scatterSize.push_back(sz);
    }
    return s;
}

/* ===================================================================
 * 10. PROTEA -- 2 rings of stiff pointed bracts + fuzzy pincushion.
 * =================================================================== */
FlowerState FlowerBuilder::generateProtea(const FlowerRecipe &r) const {
    FlowerState s; s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 45);
    const int bractCount = std::max(16, r.petals * 2);
    constexpr int PTS_PER_RING = 600;

    for (int ring = 0; ring < 2; ++ring) {
        const float ringOffset = static_cast<float>(ring) * PI_F / static_cast<float>(bractCount);
        const int ringBracts = bractCount + ring * 4;
        const float bractWidth = 0.06f - ring * 0.01f;
        const float bractHeight = (1.0f + ring * 0.8f) * (1.0f + r.flare * 0.2f);
        const float baseR = 0.6f + ring * 0.5f;

        const auto theta = linspace(0.0f, TAU, PTS_PER_RING, false);
        auto lobes = petalLobes(theta, ringBracts, bractWidth, ringOffset);
        /* Sharpen bracts */
        for (auto &v : lobes) v = std::pow(std::max(0.0f, v), 0.7f);

        std::vector<float> rMain(PTS_PER_RING), rSec(PTS_PER_RING);
        for (int i = 0; i < PTS_PER_RING; ++i) {
            rMain[i] = baseR + lobes[i] * bractHeight;
            rSec [i] = baseR + lobes[i] * bractHeight * 0.4f;
        }
        s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.3f));
        s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.8f));
    }

    std::mt19937 rng(static_cast<uint32_t>(std::hash<std::string>{}(hex.toStdString())));
    std::uniform_real_distribution<float> uThe(0.0f, TAU);
    std::uniform_real_distribution<float> uR(0.05f, 0.55f);
    std::uniform_real_distribution<float> uS(3.0f, 14.0f);
    const int nFuzz = bractCount * 3;
    for (int i = 0; i < nFuzz; ++i) {
        const float t = uThe(rng), rr = uR(rng), ss = uS(rng);
        s.scatterX.push_back(rr * std::cos(t));
        s.scatterY.push_back(rr * std::sin(t));
        s.scatterSize.push_back(ss);
    }
    return s;
}

/* ===================================================================
 * STAGE C -- EXTENDED GENERA (slots 10-19, synthesis Part IV).
 *
 * Each extended generator is a parameter-overridden variation of an
 * existing Stage-B generator, chosen for closest family-level match.
 * This delivers distinguishable silhouettes per genus within the Stage C
 * scope; Stage D will differentiate further with L-system + RD layers.
 * =================================================================== */

FlowerState FlowerBuilder::generateRanunculus(const FlowerRecipe &r) const {
    /* Buttercup -- primitive polymerous spiral. Like Asteraceae but
       with fewer, broader rays and no disc scatter. */
    FlowerRecipe v = r;
    v.petals = std::max(5, r.petals);
    v.flare  = std::max(0.4f, r.flare);
    FlowerState s = generateAsteraceae(v);
    /* Drop the disc-floret scatter for a cleaner buttercup look. */
    s.scatterX.clear(); s.scatterY.clear(); s.scatterSize.clear();
    /* Tiny central stamens */
    for (int i = 0; i < 8; ++i) {
        const float t = (static_cast<float>(i) / 8.0f) * TAU;
        s.scatterX.push_back(0.10f * std::cos(t));
        s.scatterY.push_back(0.10f * std::sin(t));
        s.scatterSize.push_back(4.0f);
    }
    return s;
}

FlowerState FlowerBuilder::generatePapaver(const FlowerRecipe &r) const {
    /* Poppy -- 4-whorl broad petals, dark center. Tulipa at n=4 with
       dramatic flare and a central dense stigma. */
    FlowerRecipe v = r;
    v.petals = 4;
    v.flare  = 0.6f;
    FlowerState s = generateTulipa(v);
    /* Central dark stigma cluster */
    s.scatterX.clear(); s.scatterY.clear(); s.scatterSize.clear();
    s.scatterX.push_back(0.0f);
    s.scatterY.push_back(0.0f);
    s.scatterSize.push_back(40.0f);
    for (int i = 0; i < 16; ++i) {
        const float t = (static_cast<float>(i) / 16.0f) * TAU;
        s.scatterX.push_back(0.20f * std::cos(t));
        s.scatterY.push_back(0.20f * std::sin(t));
        s.scatterSize.push_back(3.0f);
    }
    return s;
}

FlowerState FlowerBuilder::generateMagnolia(const FlowerRecipe &r) const {
    /* Magnolia -- ancient spiral, indeterminate phyllotaxis.
       Rosa-style multi-wind with large broad tepals (few wide lobes). */
    FlowerRecipe v = r;
    v.petals = 9;     /* Magnolia typically 6-12 tepals */
    v.flare  = 0.5f;
    v.twist  = r.twist * 0.3f;  /* less aggressive twist than Rosa */
    return generateRosa(v);
}

FlowerState FlowerBuilder::generateCampanula(const FlowerRecipe &r) const {
    /* Bellflower -- fused pentamerous corolla. Tulipa at n=5 with
       exaggerated cup shape (higher flare). */
    FlowerRecipe v = r;
    v.petals = 5;
    v.flare  = 0.8f;
    return generateTulipa(v);
}

FlowerState FlowerBuilder::generateViola(const FlowerRecipe &r) const {
    /* Violet -- zygomorphic, spurred. Orchid pattern with subdued
       labellum. */
    FlowerRecipe v = r;
    v.flare = std::min(0.3f, r.flare);  /* smaller labellum than orchid */
    return generateOrchid(v);
}

FlowerState FlowerBuilder::generateHibiscus(const FlowerRecipe &r) const {
    /* Hibiscus -- pentamerous broad with prominent column. Tulipa at
       n=5 and a very long central column stamens. */
    FlowerRecipe v = r;
    v.petals = 5;
    v.flare  = 0.5f;
    FlowerState s = generateTulipa(v);
    /* Long column with many anthers */
    s.scatterX.clear(); s.scatterY.clear(); s.scatterSize.clear();
    for (int i = 0; i < 12; ++i) {
        const float frac = static_cast<float>(i) / 12.0f;
        const float rr = 0.05f + frac * 0.35f;
        const float th = frac * TAU * 2.0f;  /* twisted column */
        s.scatterX.push_back(rr * std::cos(th));
        s.scatterY.push_back(rr * std::sin(th));
        s.scatterSize.push_back(8.0f - frac * 4.0f);
    }
    return s;
}

FlowerState FlowerBuilder::generateDianthus(const FlowerRecipe &r) const {
    /* Pink/Carnation -- 5-whorl with fringed (notched) petals.
       Chrysanthemum at lower ray count with wider lobes. */
    FlowerRecipe v = r;
    v.petals = 5;
    /* Narrow the flare to tighten up the fringing effect */
    v.flare = std::min(0.4f, r.flare);
    FlowerState s = generateChrysanthemum(v);
    /* Smaller disc scatter -- dianthus has minimal disc */
    if (!s.scatterSize.empty()) {
        for (auto &sz : s.scatterSize) sz *= 0.5f;
    }
    return s;
}

FlowerState FlowerBuilder::generateNymphaea(const FlowerRecipe &r) const {
    /* Waterlily -- many-whorled spiral, aquatic. Dahlia with extra
       rings and reduced petal pointiness. */
    FlowerRecipe v = r;
    v.petals = std::max(8, r.petals);
    v.flare  = 0.3f;     /* broader, flatter petals */
    return generateDahlia(v);
}

FlowerState FlowerBuilder::generateIris(const FlowerRecipe &r) const {
    /* Iris -- 3-whorl distichous fan. Lily with 3 instead of 6 tepals. */
    FlowerState s;
    s.recipe = r;
    const QByteArray hex = sha256Hex(QString::fromUtf8(genusName(r.genus))
                                     + QString::number(r.alpha));
    const auto noise = hashNoiseArray(hex, 40, 50);
    constexpr int N_PTS = 600;

    auto theta = linspace(0.0f, TAU, N_PTS, false);
    /* 3 large outer "falls" + 3 small inner "standards" = 6 lobes total
       but with strong size asymmetry between the two whorls. */
    const auto outer = petalLobes(theta, 3, 0.28f, 0.0f);
    const auto inner = petalLobes(theta, 3, 0.20f, PI_F / 3.0f);

    std::vector<float> rMain(N_PTS), rSec(N_PTS);
    for (int i = 0; i < N_PTS; ++i) {
        rMain[i] = 0.7f + outer[i] * 1.7f + inner[i] * 0.8f;
        rSec [i] = 0.7f + outer[i] * 0.5f + inner[i] * 0.3f;
    }
    applyPointAnomalies(r, theta, rMain, rSec, 31);

    s.petals   .push_back(polarToCurve(theta, rMain, r.c1, 1.5f));
    s.secondary.push_back(polarToCurve(theta, rSec,  r.c2, 0.9f));

    /* 3 central signals (the "beard" on Iris germanica) */
    for (int i = 0; i < 3; ++i) {
        const float t = (static_cast<float>(i) / 3.0f) * TAU + noise[i] * 0.08f;
        s.scatterX.push_back(0.18f * std::cos(t));
        s.scatterY.push_back(0.18f * std::sin(t));
        s.scatterSize.push_back(18.0f);
    }
    return s;
}

FlowerState FlowerBuilder::generateSalvia(const FlowerRecipe &r) const {
    /* Sage -- decussate bilateral Lamiaceae rep. Orchid pattern with
       much-reduced labellum, more symmetric appearance. */
    FlowerRecipe v = r;
    v.flare = std::min(0.2f, r.flare);  /* small hood + lower lip  */
    FlowerState s = generateOrchid(v);
    /* Salvia has almost no central column */
    if (!s.scatterSize.empty()) s.scatterSize[0] = 8.0f;
    return s;
}

/* Generic Stage A fallback for genera not yet implemented. */
FlowerState FlowerBuilder::generateGeneric(const FlowerRecipe &r) const {
    return buildRosette(r, 1.0f);
}

} /* namespace flower */
