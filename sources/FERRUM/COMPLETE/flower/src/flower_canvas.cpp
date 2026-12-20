#include <QSaveFile>
/*
 * flower_canvas.cpp -- QPainter rendering for FlowerState.
 *
 * Clean outline polyline rendering with auto-fit-to-bounds centering.
 * Stygian-void background. Identity-tinted halo.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include "flower_canvas.h"
#include "armistice/armistice_theme.h"

#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

FlowerCanvas::FlowerCanvas(QWidget *parent)
    : QWidget(parent)
{
    setAutoFillBackground(false);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_bg = Armistice::Palette::STYGIAN;
}

void FlowerCanvas::setFlowerState(const flower::FlowerState *state) {
    m_state = state;
    update();
}

static void paintState(QPainter &p, const flower::FlowerState *state, int w, int h, const QColor &bg) {
    if (!state) return;

    /* Auto-fit-to-bounds */
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    auto scan = [&](const std::vector<flower::PetalCurve> &curves) {
        for (const auto &c : curves) {
            for (size_t i = 0; i < c.xs.size(); ++i) {
                if (std::isnan(c.xs[i]) || std::isnan(c.ys[i])) continue;
                minX = std::min(minX, c.xs[i]);
                maxX = std::max(maxX, c.xs[i]);
                minY = std::min(minY, c.ys[i]);
                maxY = std::max(maxY, c.ys[i]);
            }
        }
    };
    scan(state->stems);
    scan(state->petals);
    scan(state->secondary);
    if (minX > maxX) { minX = -1; maxX = 1; minY = -1; maxY = 1; }

    const float worldW = std::max(1e-3f, maxX - minX);
    const float worldH = std::max(1e-3f, maxY - minY);
    const float margin = std::min(w, h) * 0.08f;
    const float usableW = w - 2.0f * margin;
    const float usableH = h - 2.0f * margin;
    const float scale = std::min(usableW / worldW, usableH / worldH);
    const float wcx = 0.5f * (minX + maxX);
    const float wcy = 0.5f * (minY + maxY);
    const float cx = w * 0.5f - wcx * scale;
    const float cy = h * 0.5f + wcy * scale;

    auto toX = [&](float x) { return cx + x * scale; };
    auto toY = [&](float y) { return cy - y * scale; };

    /* Identity-tinted halo */
    {
        QRadialGradient halo(w * 0.5f, h * 0.5f, std::min(w, h) * 0.5f);
        halo.setColorAt(0.0, QColor(state->recipe.c1.red(),
                                    state->recipe.c1.green(),
                                    state->recipe.c1.blue(), 36));
        halo.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.fillRect(0, 0, w, h, halo);
    }

    /* Progressive-reveal support.
       Petals unfurl first (reveal 0.0 -> 0.7 draws up to full petal).
       Secondary curves come in during 0.3 -> 0.9.
       Scatter (stamens / disc florets) emerges during 0.6 -> 1.0.
       Ease the mapping so each phase has a clear visual handoff. */
    const float reveal = std::min(1.0f, std::max(0.0f, state->reveal));
    auto subrange = [](float r, float start, float end) {
        if (r <= start) return 0.0f;
        if (r >= end)   return 1.0f;
        const float t = (r - start) / (end - start);
        /* Smoothstep ease */
        return t * t * (3.0f - 2.0f * t);
    };
    const float petalReveal = subrange(reveal, 0.00f, 0.70f);
    const float secReveal   = subrange(reveal, 0.30f, 0.90f);
    const float scatReveal  = subrange(reveal, 0.60f, 1.00f);

    auto drawCurves = [&](const auto &curves, float fraction, const QColor &fallback, float widthFactor) {
        for (const auto &curve : curves) {
            const size_t n = static_cast<size_t>(fraction * static_cast<float>(curve.xs.size()));
            if (n < 2) continue;
            QPen pen(curve.color.isValid() ? curve.color : fallback);
            pen.setWidthF(std::max(0.75f, curve.strokeWidth * widthFactor));
            pen.setCapStyle(Qt::RoundCap);
            pen.setJoinStyle(Qt::RoundJoin);
            const bool patterned = curve.segmentColors.size() == curve.xs.size() - 1;
            auto point = [&](size_t i) { return QPointF(toX(curve.xs[i]), toY(curve.ys[i])); };
            QPainterPath path(point(0));
            for (size_t i = 1; i < n; ++i) {
                if (patterned && curve.segmentColors[i - 1] != pen.color()) {
                    if (i > 1) {
                        p.setPen(pen);
                        p.drawPath(path);
                        path = QPainterPath(point(i - 1));
                    }
                    pen.setColor(curve.segmentColors[i - 1]);
                }
                path.lineTo(point(i));
            }
            p.setPen(pen);
            p.drawPath(path);
        }
    };

    p.setBrush(Qt::NoBrush);
    drawCurves(state->stems, subrange(reveal, 0.0f, 0.38f), state->recipe.c1, 1.0f);
    drawCurves(state->petals, petalReveal, state->recipe.c1, 1.0f);
    drawCurves(state->secondary, secReveal, state->recipe.c2, 0.7f);

    /* Scatter */
    if (!state->scatterX.empty() && scatReveal > 0.0f) {
        const size_t n = static_cast<size_t>(scatReveal * static_cast<float>(state->scatterX.size()));
        p.setPen(Qt::NoPen);
        p.setBrush(state->recipe.c2);
        for (size_t i = 0; i < n; ++i) {
            const float sz = (i < state->scatterSize.size())
                ? state->scatterSize[i] * 0.5f : 2.0f;
            p.drawEllipse(QPointF(toX(state->scatterX[i]), toY(state->scatterY[i])),
                          sz, sz);
        }
    }
    (void)bg;
}

void FlowerCanvas::paintEvent(QPaintEvent *ev) {
    Q_UNUSED(ev);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), m_bg);
    paintState(p, m_state, width(), height(), m_bg);
}

bool FlowerCanvas::exportPng(const QString &path) const {
    if (!m_state) return false;
    // Use a fixed logical canvas so strokes and scatter scale with the bloom.
    QImage image(3072, 3072, QImage::Format_RGB32);
    if (image.isNull()) return false;
    image.fill(m_bg);
    QPainter p(&image);
    p.scale(3, 3);
    p.setRenderHint(QPainter::Antialiasing, true);
    paintState(p, m_state, 1024, 1024, m_bg);
    p.end();
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit();
}
