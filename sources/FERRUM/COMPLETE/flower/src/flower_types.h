#pragma once
/*
 * flower_types.h -- Shared data structures for the Flower corpus.
 *
 * Genus enum: 10 slots populated in Stage B (ported from flower.py);
 *             extended to 20 slots in Stage C per research synthesis Part 4.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <QString>
#include <QColor>
#include <cstdint>
#include <vector>

namespace flower {

/* ========================================================================
 * Genus catalogue. Slots 0-9 match the Python flower.py generators
 * (line-by-line port target for Stage B). Slots 10-19 populate in Stage C
 * per the synthesis Part 4 taxonomy table.
 * ======================================================================== */
enum class Genus : uint8_t {
    /* Stage B: Python-parity generators */
    ROSA          =  0,  /* Rose -- nested spiral whorls                */
    HELIANTHUS    =  1,  /* Sunflower -- Vogel disc + ray florets       */
    DAHLIA        =  2,  /* Dahlia -- concentric staggered rings        */
    CHRYSANTHEMUM =  3,  /* Chrysanthemum -- high-count thread-petals   */
    TULIPA        =  4,  /* Tulip -- 6 broad cup-shape tepals           */
    PLUMERIA      =  5,  /* Frangipani -- 5 propeller petals            */
    LILIUM        =  6,  /* Lily -- 6 tepals (3+3)                      */
    ORCHID        =  7,  /* Orchid -- zygomorphic, labellum             */
    ASTERACEAE    =  8,  /* Daisy -- ray + disc florets                 */
    PROTEA        =  9,  /* Protea -- dense bract head                  */

    /* Stage C: extended taxonomy (Ronse De Craene / APG families) */
    RANUNCULUS    = 10,  /* Buttercup -- primitive polymerous spiral    */
    PAPAVER       = 11,  /* Poppy -- 4-whorl                            */
    MAGNOLIA      = 12,  /* Magnolia -- ancient spiral, basal eudicot   */
    CAMPANULA     = 13,  /* Bellflower -- fused pentamerous corolla     */
    VIOLA         = 14,  /* Violet -- zygomorphic spurred                */
    HIBISCUS      = 15,  /* Hibiscus -- pentamerous broad, prominent column */
    DIANTHUS      = 16,  /* Pink/Carnation -- 5-whorl, fringed petals    */
    NYMPHAEA      = 17,  /* Waterlily -- many-whorled, aquatic           */
    IRIS          = 18,  /* Iris -- 3-whorl distichous fan              */
    SALVIA        = 19,  /* Sage -- decussate bilateral, Lamiaceae rep   */

    NUM_GENERA    = 20,
};

/* Convert a genus index (byte) to a Genus enum via 20-bin histogram. */
inline Genus genusFromByte(uint8_t b) {
    const int bin = static_cast<int>(b) * static_cast<int>(Genus::NUM_GENERA) / 256;
    return static_cast<Genus>(bin);
}

inline const char* genusName(Genus g) {
    switch (g) {
        case Genus::ROSA:          return "ROSA";
        case Genus::HELIANTHUS:    return "HELIANTHUS";
        case Genus::DAHLIA:        return "DAHLIA";
        case Genus::CHRYSANTHEMUM: return "CHRYSANTHEMUM";
        case Genus::TULIPA:        return "TULIPA";
        case Genus::PLUMERIA:      return "PLUMERIA";
        case Genus::LILIUM:        return "LILIUM";
        case Genus::ORCHID:        return "ORCHID";
        case Genus::ASTERACEAE:    return "ASTERACEAE";
        case Genus::PROTEA:        return "PROTEA";
        case Genus::RANUNCULUS:    return "RANUNCULUS";
        case Genus::PAPAVER:       return "PAPAVER";
        case Genus::MAGNOLIA:      return "MAGNOLIA";
        case Genus::CAMPANULA:     return "CAMPANULA";
        case Genus::VIOLA:         return "VIOLA";
        case Genus::HIBISCUS:      return "HIBISCUS";
        case Genus::DIANTHUS:      return "DIANTHUS";
        case Genus::NYMPHAEA:      return "NYMPHAEA";
        case Genus::IRIS:          return "IRIS";
        case Genus::SALVIA:        return "SALVIA";
        default:                   return "UNKNOWN";
    }
}

/* ========================================================================
 * FlowerRecipe -- the full parameter bundle computed from the input seed.
 *
 *   genus       : which family to render
 *   alpha/mu/eps: Cosmopoiesis engine coordinates (hash-diviner or Method 2)
 *   petals      : base petal count (may drift via merosity anomaly)
 *   layers      : number of concentric whorls (layered species)
 *   twist       : spiral twist parameter (0.0 = straight, > 0 = spiral in)
 *   flare       : petal flare amplitude (0.0 = tight, > 0 = open)
 *   strain      : per-petal shape variance
 *   c1 / c2     : gradient endpoint colors
 *   anomalyRate : per-primordium anomaly probability (default 0.03)
 *   aging       : developmental maturity 0.0 (young) -> 1.0 (over-mature)
 *   turgor      : hydration state 0.0 (wilted) -> 1.0 (fully deployed)
 * ======================================================================== */
enum class BloomLayout { Single, Cluster };
enum class PigmentStyle { Uniform, Spatial };

struct FlowerRecipe {
    Genus genus     = Genus::ROSA;
    float alpha     = 0.0f;
    float mu        = 1.0f;
    float eps       = 0.01f;
    int   petals    = 5;
    int   layers    = 1;
    float twist     = 0.0f;
    float flare     = 0.3f;
    float strain    = 0.1f;
    QColor c1       = QColor(0xE6, 0x5A, 0x7E);    /* VISCERA magenta */
    QColor c2       = QColor(0xFF, 0xE6, 0xC2);    /* sulfur-cream   */
    float anomalyRate = 0.03f;
    float aging     = 0.0f;
    float turgor    = 1.0f;
    BloomLayout layout = BloomLayout::Single;
    PigmentStyle pigment = PigmentStyle::Spatial;

    /* Gielis parameters (Stage B onward): per-family defaults set by the
       generator. Leaving as universal defaults here. */
    float gielis_m  = 5.0f;
    float gielis_n1 = 1.0f;
    float gielis_n2 = 1.0f;
    float gielis_n3 = 1.0f;
    float gielis_a  = 1.0f;
    float gielis_b  = 1.0f;
};

/* ========================================================================
 * PetalCurve -- a single rendered petal or bract polyline.
 * ======================================================================== */
struct PetalCurve {
    std::vector<float> xs;
    std::vector<float> ys;
    float strokeWidth = 1.0f;
    float alpha       = 1.0f;
    QColor color;
    std::vector<QColor> segmentColors;
};

/* ========================================================================
 * FlowerState -- the rendered specimen.
 * ======================================================================== */
struct FlowerState {
    FlowerRecipe recipe;
    QString seed;                       /* seed that produced this specimen */
    std::vector<PetalCurve> stems;        /* branches behind a bloom cluster */
    std::vector<PetalCurve> petals;       /* primary petal curves           */
    std::vector<PetalCurve> secondary;    /* stamens, inner details, etc.   */
    std::vector<float>      scatterX;     /* disc floret positions (Vogel)  */
    std::vector<float>      scatterY;
    std::vector<float>      scatterSize;
    float hubX = 0.0f;
    float hubY = 0.0f;

    /* Progressive-reveal fraction for live-build animation.
       0.0 = hub-only, 0.5 = half-bloomed, 1.0 = fully opened. The
       canvas truncates each PetalCurve at floor(reveal * curve.size())
       and displays scatter points proportionally. */
    float reveal = 1.0f;
};

/* Build-phase enum for live-animation status labels. */
enum class BuildPhase : uint8_t {
    IDLE       = 0,
    SEEDING    = 1,   /* primordium initiation (0   -> 10%) */
    OPENING    = 2,   /* petal unfurl             (10  -> 45%) */
    BLOOMING   = 3,   /* inner structure + scatter (45 -> 90%) */
    FINISHING  = 4,   /* last details             (90  -> 99%) */
    COMPLETE   = 5,
};
inline const char* buildPhaseName(BuildPhase p) {
    switch (p) {
        case BuildPhase::IDLE:      return "IDLE";
        case BuildPhase::SEEDING:   return "SEEDING";
        case BuildPhase::OPENING:   return "OPENING";
        case BuildPhase::BLOOMING:  return "BLOOMING";
        case BuildPhase::FINISHING: return "FINISHING";
        case BuildPhase::COMPLETE:  return "COMPLETE";
        default:                    return "?";
    }
}

enum class SpeedMode : uint8_t {
    NORMAL = 0,
    TURBO  = 1,
};

} /* namespace flower */
