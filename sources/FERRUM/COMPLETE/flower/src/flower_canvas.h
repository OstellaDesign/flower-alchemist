#pragma once
/*
 * flower_canvas.h -- QPainter-backed canvas for FlowerState rendering.
 *
 * Stage A: simple 2D QPainter rendering. The flower geometry is vectors
 *          of polylines, so QPainter is sufficient and keeps the skeleton
 *          lean. Upgrade to QOpenGLWidget + shaders is a later stage
 *          choice once we need glow passes or large floret counts.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <QWidget>
#include <QColor>

#include "flower_types.h"

class FlowerCanvas : public QWidget {
    Q_OBJECT
public:
    explicit FlowerCanvas(QWidget *parent = nullptr);

    void setFlowerState(const flower::FlowerState *state);
    void setBackgroundColor(const QColor &c) { m_bg = c; update(); }

    bool exportPng(const QString &path) const;

protected:
    void paintEvent(QPaintEvent *ev) override;

private:
    const flower::FlowerState *m_state = nullptr;
    QColor m_bg{0x05, 0x04, 0x04};  /* STYGIAN */
};
