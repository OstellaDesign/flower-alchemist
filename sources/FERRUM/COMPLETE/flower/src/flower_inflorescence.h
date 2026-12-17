#pragma once
/*
 * flower_inflorescence.h -- Minimal L-system turtle for inflorescence layout.
 *
 * Reference: Prusinkiewicz & Lindenmayer (1990), "The Algorithmic Beauty
 * of Plants", Chapter 4 on parametric L-systems. This is a small 2D
 * implementation -- enough to render compound heads (Asteraceae
 * capitulum, Protea bract head, umbelliferous composites) as a pre-
 * stage scatter pattern overlaid on the within-flower geometry.
 *
 * Alphabet: F (forward), [ (push), ] (pop), + (left), - (right)
 *
 * Usage: generate a set of (x, y, scale) points and pass them to the
 * FlowerBuilder; each becomes an anchor for a recursive sub-flower.
 * Stage D uses this for HELIANTHUS disc subdivision and ASTERACEAE
 * umbel-of-umbels patterning.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <QString>
#include <cmath>
#include <vector>

namespace flower {

struct TurtleState {
    float x = 0.0f, y = 0.0f;
    float heading = 0.0f;   /* radians; 0 = east, pi/2 = north */
    float step    = 0.05f;  /* distance per F */
    float scale   = 1.0f;   /* scale multiplier for sub-figures */
};

struct TurtleMark {
    float x, y;             /* end-of-step position */
    float scale;            /* accumulated scale at this point */
    float heading;          /* heading at placement */
};

/* Expand an L-system axiom through N derivation steps using a fixed
   production rule. Returns the derived string for turtle interpretation. */
QString lsystemDerive(const QString &axiom, const QString &production, int depth);

/* Interpret a string as turtle commands and emit position marks at each
   F step. `angle` is the turning angle in radians (137.5 deg = golden
   angle for spiral inflorescences, 60 deg / 90 deg for whorled). */
std::vector<TurtleMark> turtleWalk(const QString &cmds, float angle,
                                   const TurtleState &start);

/* Convenience: golden-angle inflorescence scatter -- Vogel-like spiral
   with n anchor points, each decreasing slightly in scale. Canonical
   use: HELIANTHUS disc inflorescence pre-stage. */
std::vector<TurtleMark> goldenAngleScatter(int n, float baseRadius,
                                           float maxScale, float minScale);

/* Convenience: cymose inflorescence -- one central + N radial
   branches, each with sub-branches. Canonical use: umbels (Apiaceae)
   and some Asteraceae. */
std::vector<TurtleMark> cymoseScatter(int centralOrder, int radialCount,
                                      float baseRadius);

} /* namespace flower */
