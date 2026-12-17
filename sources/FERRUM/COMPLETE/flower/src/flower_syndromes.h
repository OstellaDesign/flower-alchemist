#pragma once
/*
 * flower_syndromes.h -- Pollination-syndrome palette presets.
 *
 * Each syndrome is a selected-for visual signature. Evolutionary
 * pressure from the pollinator shapes corolla color, UV pattern,
 * opening time, saturation. This module supplies the palette side of
 * that signature -- a pair of colors (C1, C2) that read as "flower
 * adapted to pollinator X" without any other geometric change.
 *
 * The 8 syndromes cover the dominant biotic + abiotic modes from
 * FLOWER_GEOMETRY_MATHEMATICS.md Section V.5.4 (and the taxonomy
 * Axis 5). Byte-selected from the cultivar hash in populateRecipe.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <QColor>
#include <cstdint>

namespace flower {

enum class Syndrome : uint8_t {
    MELITTOPHILY      = 0,  /* bees: UV + blue/yellow              */
    PSYCHOPHILY       = 1,  /* butterflies: red/orange, platform    */
    PHALAENOPHILY     = 2,  /* moths: pale white, nocturnal         */
    CHIROPTEROPHILY   = 3,  /* bats: drab, bell reflector           */
    ORNITHOPHILY      = 4,  /* birds: red, tubular, no scent        */
    ANEMOPHILY        = 5,  /* wind: reduced, feathery              */
    HYDROPHILY        = 6,  /* water: muted, submerged              */
    AUTOGAMY          = 7,  /* self: reduced display, cleistogamous */
    NUM_SYNDROMES     = 8,
};

struct SyndromePalette {
    QColor c1;         /* dominant petal hue                */
    QColor c2;         /* accent / stamen / inner detail    */
    float  saturation; /* 0.0 = muted; 1.0 = full saturation */
    bool   nectarGuide;/* whether to overlay a radial UV guide */
};

/* Canonical presets. Not strict -- families override via their own
   Method-2 composition when desired. These are defaults for cultivar-
   derived blooms when no family override fires. */
inline const SyndromePalette& syndromePalette(Syndrome s) {
    static const SyndromePalette presets[static_cast<int>(Syndrome::NUM_SYNDROMES)] = {
        /* MELITTOPHILY (bees)     */ { QColor(0x5A, 0x7E, 0xE6),   /* FULMEN blue    */
                                        QColor(0xE6, 0xC2, 0x5A),   /* OPHANIM gold   */
                                        1.0f, true },
        /* PSYCHOPHILY (butterfly) */ { QColor(0xE6, 0x7E, 0x5A),   /* FORNAX orange  */
                                        QColor(0xE6, 0x5A, 0x7E),   /* VISCERA rose   */
                                        1.0f, false },
        /* PHALAENOPHILY (moth)    */ { QColor(0xE0, 0xDC, 0xD6),   /* pale argent    */
                                        QColor(0x90, 0x8C, 0x88),   /* cool grey      */
                                        0.35f, false },
        /* CHIROPTEROPHILY (bat)   */ { QColor(0x5A, 0x4A, 0x3F),   /* drab umber     */
                                        QColor(0x7E, 0x5A, 0x3F),   /* chthonic tan   */
                                        0.20f, false },
        /* ORNITHOPHILY (bird)     */ { QColor(0xFF, 0x11, 0x06),   /* RUBEDO red     */
                                        QColor(0xE6, 0xC2, 0x5A),   /* OPHANIM gold   */
                                        1.0f, false },
        /* ANEMOPHILY (wind)       */ { QColor(0x96, 0x88, 0x70),   /* chaff          */
                                        QColor(0x76, 0x68, 0x50),   /* deeper chaff   */
                                        0.15f, false },
        /* HYDROPHILY (water)      */ { QColor(0x7E, 0xE6, 0xC2),   /* pale aqua      */
                                        QColor(0x5A, 0xA0, 0xB8),   /* deeper aqua    */
                                        0.50f, false },
        /* AUTOGAMY (self)         */ { QColor(0xA0, 0x96, 0xA8),   /* muted violet   */
                                        QColor(0x7E, 0x5A, 0xE6),   /* ARCANUM accent */
                                        0.60f, false },
    };
    const int i = std::max(0,
                    std::min(static_cast<int>(Syndrome::NUM_SYNDROMES) - 1,
                             static_cast<int>(s)));
    return presets[i];
}

/* Family affinity -- some genera prefer specific syndromes. Returns
   -1 (no affinity, use hash-byte) or a specific syndrome index. This
   lets us encode the biological reality that, e.g., most Fabaceae are
   bee-pollinated, most Asteraceae are butterfly/bee, most Hibiscus
   are bird-pollinated. */
inline int defaultSyndromeForGenus(int genusIdx) {
    /* Minimal affinity table; extend as needed. Most entries left to
       per-cultivar hash selection (returns -1). */
    switch (genusIdx) {
        case 1:  /* HELIANTHUS */ return static_cast<int>(Syndrome::MELITTOPHILY);
        case 5:  /* PLUMERIA   */ return static_cast<int>(Syndrome::PSYCHOPHILY);
        case 6:  /* LILIUM     */ return static_cast<int>(Syndrome::PHALAENOPHILY);
        case 7:  /* ORCHID     */ return static_cast<int>(Syndrome::PSYCHOPHILY);
        case 8:  /* ASTERACEAE */ return static_cast<int>(Syndrome::MELITTOPHILY);
        case 15: /* HIBISCUS   */ return static_cast<int>(Syndrome::ORNITHOPHILY);
        case 14: /* VIOLA      */ return static_cast<int>(Syndrome::MELITTOPHILY);
        case 13: /* CAMPANULA  */ return static_cast<int>(Syndrome::MELITTOPHILY);
        default: return -1;
    }
}

} /* namespace flower */
