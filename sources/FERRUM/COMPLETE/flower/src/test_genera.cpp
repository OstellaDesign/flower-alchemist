/*
 * TEST GENERA -- Validation batch for all 20 Flower Alchemist generators.
 * Builds each genus, renders to PNG via QPainter + auto-fit-to-bounds.
 *
 * Optional PNG renders are written only when --render-dir <path> is supplied.
 * Usage:  flower_test.exe (no args, runs all 20)
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 */

#include <QApplication>
#include <QCoreApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QDir>
#include <QRadialGradient>
#include <QCryptographicHash>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <memory>

#include "flower_builder.h"
#include "flower_cultivar.h"

#include <QJsonDocument>
#include "flower_types.h"

using namespace flower;

static constexpr int IMG_SIZE = 512;

/* Render a completed FlowerState via auto-fit-to-bounds + outline
   polylines. Simple and clean -- the generator produces the geometry,
   the renderer just stokes the contours with the syndrome-tinted
   colors. */
static QImage renderFlowerToImage(const FlowerState &state, Genus g) {
    QImage img(IMG_SIZE, IMG_SIZE, QImage::Format_ARGB32);
    img.fill(QColor(11, 14, 21));  /* SURFACE, softer than STYGIAN for tests */

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    /* Bounds from all petal + secondary points */
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    auto scan = [&](const std::vector<PetalCurve> &curves) {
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
    scan(state.petals);
    scan(state.secondary);
    if (minX > maxX) { minX = -1; maxX = 1; minY = -1; maxY = 1; }

    const float worldW = std::max(1e-3f, maxX - minX);
    const float worldH = std::max(1e-3f, maxY - minY);
    const float marginPx = IMG_SIZE * 0.08f;
    const float usableW = IMG_SIZE - 2.0f * marginPx;
    const float usableH = IMG_SIZE - 2.0f * marginPx;
    const float scale = std::min(usableW / worldW, usableH / worldH);
    const float wcx = 0.5f * (minX + maxX);
    const float wcy = 0.5f * (minY + maxY);
    const float cx = IMG_SIZE * 0.5f - wcx * scale;
    const float cy = IMG_SIZE * 0.5f + wcy * scale;

    auto toX = [&](float x) { return cx + x * scale; };
    auto toY = [&](float y) { return cy - y * scale; };

    /* Soft halo under flower for depth */
    {
        QRadialGradient halo(IMG_SIZE * 0.5f, IMG_SIZE * 0.5f, IMG_SIZE * 0.6f);
        halo.setColorAt(0.0, QColor(state.recipe.c1.red(),
                                    state.recipe.c1.green(),
                                    state.recipe.c1.blue(), 50));
        halo.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.fillRect(0, 0, IMG_SIZE, IMG_SIZE, halo);
    }

    /* Main petal curves */
    for (const auto &c : state.petals) {
        if (c.xs.empty()) continue;
        QPen pen(c.color);
        pen.setWidthF(std::max(0.75f, c.strokeWidth));
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        QPainterPath path;
        for (size_t i = 0; i < c.xs.size(); ++i) {
            if (i == 0) path.moveTo(toX(c.xs[i]), toY(c.ys[i]));
            else        path.lineTo(toX(c.xs[i]), toY(c.ys[i]));
        }
        p.drawPath(path);
    }

    /* Secondary curves */
    for (const auto &c : state.secondary) {
        if (c.xs.empty()) continue;
        QPen pen(c.color);
        pen.setWidthF(std::max(0.5f, c.strokeWidth * 0.7f));
        p.setPen(pen);
        QPainterPath path;
        for (size_t i = 0; i < c.xs.size(); ++i) {
            if (i == 0) path.moveTo(toX(c.xs[i]), toY(c.ys[i]));
            else        path.lineTo(toX(c.xs[i]), toY(c.ys[i]));
        }
        p.drawPath(path);
    }

    /* Scatter (stamens / disc florets) */
    if (!state.scatterX.empty()) {
        p.setPen(Qt::NoPen);
        p.setBrush(state.recipe.c2);
        for (size_t i = 0; i < state.scatterX.size(); ++i) {
            const float sz = (i < state.scatterSize.size())
                ? state.scatterSize[i] * 0.5f : 2.0f;
            p.drawEllipse(QPointF(toX(state.scatterX[i]), toY(state.scatterY[i])),
                          sz, sz);
        }
    }

    /* Label */
    const int gi = static_cast<int>(g);
    p.setPen(QColor(216, 221, 230));
    p.setFont(QFont("Inter", 11, QFont::Bold));
    p.drawText(12, 22, QString("[%1] %2").arg(gi, 2, 10, QChar('0'))
                                          .arg(genusName(g)));
    p.setFont(QFont(QStringList{QStringLiteral("JetBrains Mono"), QStringLiteral("Consolas")}, 8));
    p.setPen(QColor(140, 140, 140));
    p.drawText(12, 38,
               QString("petals=%1  layers=%2  alpha=%3  mu=%4  eps=%5")
                   .arg(state.recipe.petals)
                   .arg(state.recipe.layers)
                   .arg(state.recipe.alpha, 0, 'f', 2)
                   .arg(state.recipe.mu,    0, 'f', 2)
                   .arg(state.recipe.eps,   0, 'f', 3));

    p.end();
    return img;
}

/* Find a seed whose first hash byte maps to the target genus under the
   20-bin classifier. */
static QString findSeedForGenus(Genus target) {
    for (int i = 0; i < 20000; ++i) {
        const QString seed = QString("TEST_%1_%2").arg(static_cast<int>(target)).arg(i);
        const QByteArray hex = QCryptographicHash::hash(seed.toUtf8(),
                                                        QCryptographicHash::Sha256).toHex();
        const uint8_t b = static_cast<uint8_t>(hex[0] == '0' || hex[0] == '\0'
                                               ? 0
                                               : static_cast<unsigned char>(hex[0]));
        /* Replicate genusFromByte(b) -- use the byte VALUE, not the hex char.
           The real classifier in flower_types.h takes the first raw byte of
           the hex-decoded SHA digest. Reconstruct that here. */
        int nibble0 = 0, nibble1 = 0;
        char c0 = hex[0], c1 = hex[1];
        auto hx = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
            return 0;
        };
        nibble0 = hx(c0);
        nibble1 = hx(c1);
        const uint8_t rawByte = static_cast<uint8_t>((nibble0 << 4) | nibble1);
        if (genusFromByte(rawByte) == target) return seed;
    }
    return QString("FALLBACK_%1").arg(static_cast<int>(target));
}

/* The seed belongs to built geometry, not mutable input or the builder's next
 * result. The display copies the pristine state before changing aging/reveal. */
static bool seedProvenanceRegression() {
    FlowerBuilder builder;
    const FlowerState defaultState = builder.build(QStringLiteral("ARMISTICE"));
    QString input = QStringLiteral("  \u96EA LILY \u03BB  ");
    const QString origin = input;
    const FlowerState pristine = builder.build(input);
    FlowerState displayed = pristine;
    input = QStringLiteral("EDITED BUT NOT SYNTHESIZED");
    const FlowerState next = builder.build(input);
    displayed.recipe.aging = 0.85f;
    displayed.recipe.turgor = 0.4f;
    displayed.reveal = 0.5f;

    const bool ok = defaultState.seed == QStringLiteral("ARMISTICE")
        && !defaultState.petals.empty() && !pristine.petals.empty()
        && !next.petals.empty() && pristine.seed == origin
        && displayed.seed == origin && next.seed == input
        && defaultState.seed != next.seed && pristine.recipe.aging == 0.0f;
    std::printf("SEED_PROVENANCE: %s\n", ok ? "PASS" : "FAIL");
    return ok;
}

static bool cultivarRoundTrip() {
    auto sameCurves = [](const auto &before, const auto &after) {
        if (before.size() != after.size()) return false;
        for (size_t i = 0; i < before.size(); ++i) {
            if (before[i].xs != after[i].xs || before[i].ys != after[i].ys
                || before[i].color != after[i].color || before[i].segmentColors != after[i].segmentColors
                || before[i].strokeWidth != after[i].strokeWidth) return false;
        }
        return true;
    };
    FlowerBuilder builder;
    for (const auto genus : {Genus::ASTERACEAE, Genus::SALVIA}) {
        CultivarSettings settings{findSeedForGenus(genus), 87, 0.03f, BloomLayout::Cluster};
        const auto pristine = synthesizeCultivar(builder, settings);
        const auto shown = wiltBloom(pristine, 0.87f);
        settings.layout = BloomLayout::Single;
        const auto single = synthesizeCultivar(builder, settings);
        if (pristine.stems.size() != 3 || pristine.petals.size() != 4 * single.petals.size()
            || sameCurves(pristine.stems, shown.stems) || shown.scatterX.size() != shown.scatterSize.size())
            return false;

        const auto serialized = QJsonDocument(cultivarJson(shown)).toJson();
        const auto restoredSettings = readCultivar(QJsonDocument::fromJson(serialized).object());
        if (!restoredSettings) return false;
        const auto restored = wiltBloom(synthesizeCultivar(builder, *restoredSettings),
                                      static_cast<float>(restoredSettings->agingPercent) / 100.0f);
        if (cultivarJson(restored) != cultivarJson(shown) || !sameCurves(shown.petals, restored.petals)
            || !sameCurves(shown.secondary, restored.secondary) || !sameCurves(shown.stems, restored.stems)
            || shown.scatterX != restored.scatterX || shown.scatterY != restored.scatterY
            || shown.scatterSize != restored.scatterSize) return false;
    }

    CultivarSettings iris{findSeedForGenus(Genus::IRIS)};
    const auto original = synthesizeCultivar(builder, iris);
    iris.anomalyRate = 0.15f;
    const auto anomalous = synthesizeCultivar(builder, iris);
    if (sameCurves(original.petals, anomalous.petals)
        || !sameCurves(anomalous.petals, synthesizeCultivar(builder, iris).petals)) return false;
    const auto &ink = original.petals.front().segmentColors;
    if (ink.size() + 1 != original.petals.front().xs.size()
        || std::all_of(ink.begin(), ink.end(), [&](const QColor &color) { return color == ink.front(); })) return false;
    if (wiltBloom(original, 0.87f).petals.front().segmentColors != ink) return false;

    auto legacyJson = cultivarJson(wiltBloom(original, 0.87f));
    legacyJson["version"] = 1;
    legacyJson.remove("layout");
    legacyJson.remove("pigment");
    const auto legacy = readCultivar(legacyJson);
    if (!legacy || legacy->layout != BloomLayout::Single || legacy->pigment != PigmentStyle::Uniform
        || legacy->agingPercent != 87 || !synthesizeCultivar(builder, *legacy).petals.front().segmentColors.empty())
        return false;
    legacyJson["version"] = 3;
    return !readCultivar(legacyJson);
}

int main(int argc, char *argv[]) {
    /* The canonical CTest is geometry-only. Constructing QApplication in
     * that path can block behind a platform-plugin error dialog on a clean
     * headless machine, even though no window or painter is used. Keep GUI
     * initialization only for the explicit render mode. */
    bool needsGui = false;
    for (int i = 1; i < argc; ++i)
        if (QString::fromLocal8Bit(argv[i]) == "--render-dir") needsGui = true;
    std::unique_ptr<QCoreApplication> app;
    if (needsGui) app = std::make_unique<QApplication>(argc, argv);
    else          app = std::make_unique<QCoreApplication>(argc, argv);

    QString outDir;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == "--render-dir" && i + 1 < argc)
            outDir = QString::fromLocal8Bit(argv[++i]);
        else if (arg != "--no-render") {
            std::fprintf(stderr, "Unknown argument: %s\n", arg.toUtf8().constData());
            return 2;
        }
    }
    if (!outDir.isEmpty() && !QDir().mkpath(outDir)) {
        std::fprintf(stderr, "Cannot create render directory: %s\n",
                     outDir.toUtf8().constData());
        return 2;
    }

    int passed = 0, failed = 0;
    const int N = static_cast<int>(Genus::NUM_GENERA);

    FlowerBuilder builder;

    for (int i = 0; i < N; ++i) {
        const Genus g = static_cast<Genus>(i);
        const QString seed = findSeedForGenus(g);

        /* Build */
        const FlowerState st = builder.build(seed);

        /* Sanity */
        const bool hasCurves = !st.petals.empty();
        bool validCoords = true;
        size_t pointCount = 0;
        for (const auto &c : st.petals) {
            pointCount += c.xs.size();
            for (size_t k = 0; k < c.xs.size(); ++k) {
                if (std::isnan(c.xs[k]) || std::isinf(c.xs[k]) ||
                    std::isnan(c.ys[k]) || std::isinf(c.ys[k])) {
                    validCoords = false;
                    break;
                }
            }
            if (!validCoords) break;
        }
        const bool correctGenus = (st.recipe.genus == g);
        const bool ok = hasCurves && validCoords && correctGenus;

        printf("[%02d] %-15s seed=%-22s petals=%3d layers=%d pts=%5zu scat=%3zu %s%s%s %s\n",
               i, genusName(g), seed.toUtf8().constData(),
               st.recipe.petals, st.recipe.layers, pointCount, st.scatterX.size(),
               hasCurves ? "" : "NO_CURVES ",
               validCoords ? "" : "NAN ",
               correctGenus ? "" : "WRONG_GENUS ",
               ok ? "[PASS]" : "[FAIL]");

        if (ok) passed++; else failed++;

        if (!outDir.isEmpty()) {
            QImage img = renderFlowerToImage(st, g);
            const QString filename = QString("%1/%2_%3.png")
                .arg(outDir)
                .arg(i, 2, 10, QChar('0'))
                .arg(QString(genusName(g)));
            if (!img.save(filename, "PNG")) {
                std::fprintf(stderr, "Failed to save render: %s\n",
                             filename.toUtf8().constData());
                ++failed;
            }
        }
    }

    if (seedProvenanceRegression()) ++passed; else ++failed;
    const bool replayOk = cultivarRoundTrip();
    std::printf("CULTIVAR_REPLAY: %s\n", replayOk ? "PASS" : "FAIL");
    if (replayOk) ++passed; else ++failed;

    printf("\n=== RESULTS: %d / %d PASSED ===\n", passed, N + 2);
    if (failed > 0) printf("    %d FAILED\n", failed);

    return (failed > 0) ? 1 : 0;
}
