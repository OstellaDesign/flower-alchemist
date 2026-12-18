#pragma once
/*
 * flower_builder.h -- Recipe -> FlowerState generator dispatcher.
 *
 * Consumes a seed string, produces a FlowerRecipe via Hash Diviner,
 * dispatches to the per-genus generator, and emits a FlowerState ready
 * for FlowerCanvas to render.
 *
 * Stage B populates the 10 Python-parity generators; Stage C extends
 * to the 20-family taxonomy with Method 2 derivation.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include "flower_math.h"
#include "flower_types.h"

#include <QString>

namespace flower {

class FlowerBuilder {
public:
    FlowerBuilder();

    /* Build a flower from a text seed (user input). Uses the canonical
       Hash Diviner to derive genus byte and Hermetic coordinates, then
       dispatches to the per-genus generator. */
    FlowerState build(const QString &seed,
                      BloomLayout layout = BloomLayout::Single,
                      PigmentStyle pigment = PigmentStyle::Spatial);

    /* Build a flower with an explicit recipe (for batch smoke tests). */
    FlowerState buildFromRecipe(const FlowerRecipe &recipe);

    /* Set the seeded anomaly rate for the next build, independently of wilt. */
    void setAnomalyRate(float rate) { m_anomalyRate = rate; }
    float anomalyRate() const       { return m_anomalyRate; }

private:
    FlowerRecipe populateRecipe(const QByteArray &hex) const;

    /* Per-genus generators. Stage A provides stubs that return a simple
       radial rosette so the skeleton builds; Stage B replaces each with
       the ported Python algorithm using Gielis superformula. */
    FlowerState generateRosa         (const FlowerRecipe &r) const;
    FlowerState generateHelianthus   (const FlowerRecipe &r) const;
    FlowerState generateDahlia       (const FlowerRecipe &r) const;
    FlowerState generateChrysanthemum(const FlowerRecipe &r) const;
    FlowerState generateTulipa       (const FlowerRecipe &r) const;
    FlowerState generatePlumeria     (const FlowerRecipe &r) const;
    FlowerState generateLilium       (const FlowerRecipe &r) const;
    FlowerState generateOrchid       (const FlowerRecipe &r) const;
    FlowerState generateAsteraceae   (const FlowerRecipe &r) const;
    FlowerState generateProtea       (const FlowerRecipe &r) const;

    /* Stage C extended generators */
    FlowerState generateRanunculus   (const FlowerRecipe &r) const;
    FlowerState generatePapaver      (const FlowerRecipe &r) const;
    FlowerState generateMagnolia     (const FlowerRecipe &r) const;
    FlowerState generateCampanula    (const FlowerRecipe &r) const;
    FlowerState generateViola        (const FlowerRecipe &r) const;
    FlowerState generateHibiscus     (const FlowerRecipe &r) const;
    FlowerState generateDianthus     (const FlowerRecipe &r) const;
    FlowerState generateNymphaea     (const FlowerRecipe &r) const;
    FlowerState generateIris         (const FlowerRecipe &r) const;
    FlowerState generateSalvia       (const FlowerRecipe &r) const;

    FlowerState generateGeneric      (const FlowerRecipe &r) const;

    /* Shared helpers */
    FlowerState buildRosette(const FlowerRecipe &r, float baseRadius) const;

    /* Per-point stochastic anomaly application -- called from each
       generator's inner loop on the computed rMain/rSec arrays. */
    void applyPointAnomalies(const FlowerRecipe &r,
                             std::vector<float> &theta,
                             std::vector<float> &rMain,
                             std::vector<float> &rSec,
                             int seedOffset) const;

    HashNoise m_hash;
    float     m_anomalyRate = 0.03f;
    float     m_aging       = 0.0f;

public:
    /* Aging slider coupling: 0.0 (young) -> 1.0 (over-mature). Drives
       both anomaly rate and turgor in subsequent build() calls. */
    void  setAging(float a);
    float aging() const { return m_aging; }
};

FlowerState wiltBloom(const FlowerState &pristine, float aging);

} /* namespace flower */
