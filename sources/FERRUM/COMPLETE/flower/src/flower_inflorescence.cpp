/*
 * flower_inflorescence.cpp -- L-system turtle implementation.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include "flower_inflorescence.h"

#include "flower_math.h"

#include <QStack>

namespace flower {

QString lsystemDerive(const QString &axiom, const QString &production, int depth) {
    QString current = axiom;
    for (int d = 0; d < depth; ++d) {
        QString next;
        next.reserve(current.size() * 2);
        for (QChar c : current) {
            if (c == QLatin1Char('F')) next += production;
            else                       next += c;
        }
        current = next;
    }
    return current;
}

std::vector<TurtleMark> turtleWalk(const QString &cmds, float angle,
                                   const TurtleState &start)
{
    std::vector<TurtleMark> marks;
    QStack<TurtleState> stack;
    TurtleState s = start;

    for (QChar c : cmds) {
        if (c == QLatin1Char('F')) {
            s.x += s.step * s.scale * std::cos(s.heading);
            s.y += s.step * s.scale * std::sin(s.heading);
            marks.push_back({ s.x, s.y, s.scale, s.heading });
        } else if (c == QLatin1Char('+')) {
            s.heading += angle;
        } else if (c == QLatin1Char('-')) {
            s.heading -= angle;
        } else if (c == QLatin1Char('[')) {
            stack.push(s);
            s.scale *= 0.75f;          /* children shrink */
        } else if (c == QLatin1Char(']')) {
            if (!stack.isEmpty()) { s = stack.pop(); }
        }
    }
    return marks;
}

std::vector<TurtleMark> goldenAngleScatter(int n, float baseRadius,
                                           float maxScale, float minScale)
{
    std::vector<TurtleMark> out;
    if (n <= 0) return out;
    out.reserve(static_cast<size_t>(n));
    const float ga = GOLDEN_ANGLE;
    for (int i = 0; i < n; ++i) {
        const float r  = baseRadius
                       * std::sqrt(static_cast<float>(i) / static_cast<float>(n));
        const float th = static_cast<float>(i) * ga;
        const float t  = static_cast<float>(i) / static_cast<float>(n);
        const float sc = maxScale + (minScale - maxScale) * t;
        out.push_back({ r * std::cos(th), r * std::sin(th), sc, th });
    }
    return out;
}

std::vector<TurtleMark> cymoseScatter(int centralOrder, int radialCount,
                                      float baseRadius)
{
    std::vector<TurtleMark> out;
    /* One central mark */
    out.push_back({ 0.0f, 0.0f, 1.0f, 0.0f });

    if (radialCount <= 0 || centralOrder <= 0) return out;
    const float angleStep = TAU / static_cast<float>(radialCount);
    for (int i = 0; i < radialCount; ++i) {
        const float th = static_cast<float>(i) * angleStep;
        /* First-order radial */
        out.push_back({ baseRadius * std::cos(th),
                        baseRadius * std::sin(th),
                        0.65f, th });
        /* Sub-order sub-branches spaced along the radial */
        for (int k = 1; k < centralOrder; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(centralOrder + 1);
            out.push_back({ baseRadius * t * std::cos(th),
                            baseRadius * t * std::sin(th),
                            0.45f, th });
        }
    }
    return out;
}

} /* namespace flower */
