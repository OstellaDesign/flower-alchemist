/*
 * ALCHEMIST STUDIO -- Full ARMISTICE chrome + live tick-build + cultivar save.
 *
 * Mirrors weaver_studio.cpp: frameless window, oak-grain title bar,
 * ArmisticeSidebar(320, ALCHYMISTA) with identity header / divider /
 * section labels / palette-sourced widget styling / Normal-Turbo speed
 * toggle / phase label / primary + secondary action buttons / geometry
 * persistence.
 *
 * Live build: FlowerBuilder produces the full FlowerState synchronously
 * (cheap), then a QTimer incrementally advances state.reveal 0.0 -> 1.0
 * over ~1.4 s (NORMAL) or ~0.45 s (TURBO). The canvas paints a partial
 * outline up to `reveal * curve.size()` per PetalCurve, giving the
 * "unfurl" animation characteristic of Aranea's sister-app.
 *
 * Cultivar save: SAVE CULTIVAR writes a recipe JSON (seed + hermetic
 * coords + genus + palette + aging) to ARTIFACTS/CANON/MATERIA/APP/FLOWER/
 * CULTIVARS/ -- the deterministic regeneration key.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 * AUTHOR: Star Seeker
 */

#include "alchemist_studio.h"
#include <QMessageBox>
#include "armistice/armistice_paths.h"

#include "flower_anomalia.h"   /* effectiveTurgor */

#include "armistice/armistice_anim.h"
#include "armistice/armistice_bootstrap.h"
#include "armistice/armistice_chrome.h"
#include "armistice/armistice_persistence.h"
#include "armistice/armistice_theme.h"
#include "armistice/armistice_toast.h"
#include "armistice/armistice_widgets.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QVBoxLayout>

using Armistice::Palette;
using Armistice::toHex;
using Armistice::ArmisticeIdentityHeader;
using Armistice::ArmisticeSectionLabel;

/* Tick intervals and advance-per-tick for the two speed modes. */
static constexpr int   NORMAL_INTERVAL_MS = 16;
static constexpr float NORMAL_STEP        = 0.011f;  /* ~1.4 s to bloom */
static constexpr int   TURBO_INTERVAL_MS  = 10;
static constexpr float TURBO_STEP         = 0.035f;  /* ~0.45 s to bloom */

/* =========================================================================
 * Construction
 * ========================================================================= */

AlchemistStudio::AlchemistStudio(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("FLOWER ALCHEMIST // The Alchymista");
    applyWindowPreset(this, WindowPreset::Canvas);
    armisticeFramelessSetup(this);
    setStatusBar(nullptr);
    setAttribute(Qt::WA_TranslucentBackground, false);

    QWidget *container = new QWidget;
    setCentralWidget(container);
    QVBoxLayout *rootLayout = new QVBoxLayout(container);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    /* ---- Title bar ---- */
    m_titleBar = new ArmisticeTitleBar(this, "FLOWER ALCHEMIST", IDENTITY_LAT);
    rootLayout->addWidget(m_titleBar);

    connect(m_titleBar, &ArmisticeTitleBar::minimizeClicked, this, [this]() {
        ArmisticeAnim::minimize(this);
    });
    connect(m_titleBar, &ArmisticeTitleBar::maximizeClicked, this, [this]() {
        if (isMaximized()) ArmisticeAnim::unmaximize(this);
        else               ArmisticeAnim::maximize(this);
    });
    connect(m_titleBar, &ArmisticeTitleBar::closeClicked, this, [this]() {
        ArmisticeAnim::closeFade(this);   // fade-to-void, mirror of minimize
    });

    /* ---- Content row: sidebar + canvas ---- */
    QWidget *content = new QWidget;
    QHBoxLayout *contentLayout = new QHBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    rootLayout->addWidget(content, 1);

    const QString LAT = IDENTITY_LAT;
    const auto [identityC1, identityC2] = Armistice::identityColors(LAT);
    const bool highContrast = Armistice::prefersHighContrast();
    const QColor rail(0x07, 0x06, 0x0a);
    const QString focus = Armistice::ensureContrast(identityC2, Palette::SERAPH, 3.0);

    auto *sidebar = new ArmisticeSidebar(LAT, 304);
    if (!highContrast) {
        sidebar->setStyleSheet(QStringLiteral(
            "ArmisticeSidebar { background: qradialgradient(cx:0.50,cy:0.08,radius:0.52,"
            "fx:0.50,fy:0.08,stop:0 %1,stop:0.44 %2,stop:0.90 %3,stop:1 %3);"
            "border:none; border-right:1px solid %4; }")
            .arg(toHex(Armistice::blend(rail, identityC1, 0.12)),
                 toHex(Armistice::blend(rail, identityC2, 0.045)), toHex(rail),
                 toHex(Armistice::blend(rail, identityC1, 0.35))));
    }
    auto *sideLayout = sidebar->contentLayout();
    contentLayout->addWidget(sidebar);

    /* Centered identity sigil -- hash-derived procedural glyph for ALCHYMISTA */
    sideLayout->addWidget(new Armistice::ArmisticeIdentityHeader("FLOWER ALCHEMIST", LAT));

    constexpr int buttonHeight = 34;
    constexpr int columnGap = 8;
    const QColor primarySurface = Armistice::blend(Palette::SERAPH, identityC1, 0.14);
    const QString selectionEdge = toHex(Armistice::blend(Palette::SERAPH, identityC1, 0.44));
    const auto makeButton = [&](const QString& label, const QString& hint, bool primary = false) {
        auto* button = new QPushButton(label);
        button->setMinimumHeight(buttonHeight);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(hint);
        if (!highContrast) {
            const QColor surface = primary ? primarySurface : Palette::SERAPH;
            button->setStyleSheet(QStringLiteral(
                "QPushButton { font-family:'Inter','Segoe UI'; font-size:12px; font-weight:%1; letter-spacing:0.25px;"
                " color:%2; background:%3; border:1px solid %4; border-radius:3px; padding:5px 10px; }"
                "QPushButton:hover { background:%5; }"
                "QPushButton:checked { color:%6; border-color:%7; }"
                "QPushButton:pressed { background:%8; }"
                "QPushButton:focus { border-color:%9; }")
                .arg(primary ? QStringLiteral("700") : QStringLiteral("600"),
                     toHex(Palette::PRUINA), toHex(surface),
                     primary ? selectionEdge : toHex(Palette::EIGENGRAU),
                     toHex(Armistice::blend(surface, identityC1, 0.10)),
                     toHex(identityC1), selectionEdge,
                     toHex(Armistice::blend(surface, identityC1, 0.19)), focus));
        }
        return button;
    };

    /* ----- Section: CULTIVAR SEED ----- */
    sideLayout->addWidget(new ArmisticeSectionLabel("CULTIVAR SEED"));

    m_seedInput = new QLineEdit;
    m_seedInput->setAccessibleName("Cultivar seed");
    m_seedInput->setPlaceholderText("e.g. ARMISTICE");
    if (!highContrast) m_seedInput->setStyleSheet(QString(
        "QLineEdit {"
        "  font-family: 'JetBrains Mono', 'Consolas', monospace; font-size: 13px;"
        "  color: %1; background-color: %2;"
        "  border: 1px solid %3; border-radius: 4px;"
        "  padding: 10px 14px;"
        "}"
        "QLineEdit:focus { border-color: %4; }"
    ).arg(toHex(Palette::PRUINA))
     .arg(toHex(Palette::SERAPH))
     .arg(toHex(Palette::EIGENGRAU))
     .arg(focus));
    {
        auto *shadow = new QGraphicsDropShadowEffect;
        shadow->setBlurRadius(15);
        shadow->setColor(QColor(0, 0, 0, 180));
        shadow->setOffset(0, 3);
        m_seedInput->setGraphicsEffect(shadow);
    }
    connect(m_seedInput, &QLineEdit::returnPressed, this, &AlchemistStudio::synthesizeBloom);
    sideLayout->addWidget(m_seedInput);

    m_btnSynth = makeButton(tr("Synthesize bloom"), tr("Grow the cultivar from this seed (Enter)."), true);
    connect(m_btnSynth, &QPushButton::clicked, this, &AlchemistStudio::synthesizeBloom);
    sideLayout->addWidget(m_btnSynth);

    /* Speed toggle (NORMAL / TURBO) -- mirrors weaver_studio */
    {
        QWidget *speedRow = new QWidget;
        speedRow->setStyleSheet("background: transparent;");
        auto *speedLayout = new QHBoxLayout(speedRow);
        speedLayout->setContentsMargins(0, 4, 0, 0);
        speedLayout->setSpacing(columnGap);

        m_btnNormal = makeButton(tr("NORMAL"), tr("Animate synthesis at normal speed."));
        m_btnNormal->setCheckable(true);
        m_btnNormal->setChecked(true);

        m_btnTurbo = makeButton(tr("TURBO"), tr("Animate synthesis at a faster speed."));
        m_btnTurbo->setCheckable(true);

        connect(m_btnNormal, &QPushButton::clicked, this, &AlchemistStudio::onSpeedNormal);
        connect(m_btnTurbo,  &QPushButton::clicked, this, &AlchemistStudio::onSpeedTurbo);

        speedLayout->addWidget(m_btnNormal, 1);
        speedLayout->addWidget(m_btnTurbo, 1);
        sideLayout->addWidget(speedRow);
    }

    /* ----- Section: AGING ----- */
    sideLayout->addWidget(new ArmisticeSectionLabel("AGING"));

    QWidget *ageRow = new QWidget;
    ageRow->setStyleSheet("background: transparent;");
    auto *ageLayout = new QHBoxLayout(ageRow);
    ageLayout->setContentsMargins(0, 0, 0, 0);
    ageLayout->setSpacing(12);

    m_agingSlider = new QSlider(Qt::Horizontal);
    m_agingSlider->setRange(0, 100);
    m_agingSlider->setValue(0);
    m_agingSlider->setAccessibleName("Flower aging");
    m_agingSlider->setToolTip("Age the current bloom without rebuilding its geometry.");
    if (!highContrast) {
        m_agingSlider->setStyleSheet(Armistice::sliderCss(Palette::VENENUM)
            + QStringLiteral("QSlider::handle:horizontal:focus { border-color:%1; }").arg(focus));
    }
    connect(m_agingSlider, &QSlider::valueChanged, this, &AlchemistStudio::onAgingChanged);

    m_agingValue = new QLabel("YOUNG");
    m_agingValue->setStyleSheet(QString(
        "font-family: 'Inter', 'Segoe UI'; font-size: 11px; font-weight: 600;"
        "letter-spacing: 1px; color: %1; background: transparent;"
    ).arg(toHex(Palette::VENENUM)));
    /* Longest state label is OVERWROUGHT (11 chars) at 10px + 2px letter-spacing -- ~112px */
    m_agingValue->setMinimumWidth(96);
    m_agingValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    ageLayout->addWidget(m_agingSlider, 1);
    ageLayout->addWidget(m_agingValue);
    sideLayout->addWidget(ageRow);

    /* ----- Genus (big) + Phase (small) on one row ----- */
    {
        QWidget *headerRow = new QWidget;
        headerRow->setStyleSheet("background: transparent;");
        auto *rowLay = new QHBoxLayout(headerRow);
        rowLay->setContentsMargins(0, 6, 0, 0);
        rowLay->setSpacing(8);

        m_genusLabel = new QLabel("--");
        m_genusLabel->setStyleSheet(QString(
            "font-family: 'Cinzel', 'Georgia', serif; font-size: 17px; font-weight: 700;"
            "letter-spacing: 3px; color: %1; background: transparent;"
        ).arg(identityC1.name()));

        m_phaseLabel = new QLabel("IDLE");
        m_phaseLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_phaseLabel->setStyleSheet(QString(
            "font-family: 'Inter', 'Segoe UI'; font-size: 11px; font-weight: 600;"
            "letter-spacing: 0.5px; color: %1; background: transparent;"
        ).arg(toHex(Palette::VENENUM)));

        rowLay->addWidget(m_genusLabel, 1);
        rowLay->addWidget(m_phaseLabel);
        sideLayout->addWidget(headerRow);
    }

    /* ----- Metadata readout (7 rows, plain-text, fixed height) ----- */
    m_metaLabel = new QLabel("");
    m_metaLabel->setTextFormat(Qt::PlainText);
    m_metaLabel->setWordWrap(true);
    m_metaLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_metaLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_metaLabel->setMinimumHeight(126);
    m_metaLabel->setStyleSheet(QString(
        "font-family: 'JetBrains Mono', 'Consolas', monospace; font-size: 11px;"
        "color: %1; background: transparent;"
    ).arg(toHex(Palette::PRUINA)));
    auto* cultivarDetails = new Armistice::ArmisticeDisclosure("Cultivar details", QString(), identityC1);
    cultivarDetails->setObjectName("flower/cultivarDetails");
    cultivarDetails->setBody(m_metaLabel);
    sideLayout->addWidget(cultivarDetails);

    sideLayout->addStretch(1);

    /* Keep recipe export and image export paired at the foot of the rail. */
    m_btnSave = makeButton(tr("Save recipe"), tr("Save the recipe for regenerating this cultivar (Ctrl+S)."));
    connect(m_btnSave, &QPushButton::clicked, this, &AlchemistStudio::saveCultivar);
    m_btnExport = makeButton(tr("Export PNG"), tr("Export an image of this bloom (Ctrl+E)."));
    connect(m_btnExport, &QPushButton::clicked, this, &AlchemistStudio::exportPng);
    auto* exports = new QHBoxLayout;
    exports->setSpacing(columnGap);
    exports->addWidget(m_btnSave, 1);
    exports->addWidget(m_btnExport, 1);
    sideLayout->addLayout(exports);

    /* ---- Canvas ---- */
    m_canvas = new FlowerCanvas;
    m_canvas->setBackgroundColor(Palette::STYGIAN);
    contentLayout->addWidget(m_canvas, 1);

    container->setStyleSheet(QString("background-color: %1;").arg(toHex(Palette::STYGIAN)));

    /* Live-build timer */
    m_tickTimer.setTimerType(Qt::PreciseTimer);
    m_tickTimer.setInterval(NORMAL_INTERVAL_MS);
    connect(&m_tickTimer, &QTimer::timeout, this, &AlchemistStudio::tick);

    ArmisticeGeometry::restore(this);

    /* Prefill the default seed and present a fully-bloomed ARMISTICE on
       the canvas -- but DO NOT animate on launch. The user triggers the
       build animation manually via SYNTHESIZE / Return.
       Build pristine at aging=0, then let applySliderWilt honor whatever
       slider value is currently set. */
    m_seedInput->setText("ARMISTICE");
    m_builder.setAging(0.0f);
    m_pristineState = m_builder.build("ARMISTICE");
    m_pristineReady = true;
    applySliderWilt();
    m_state.reveal = 1.0f;  /* show finished, no animation */
    m_canvas->setFlowerState(&m_state);
    m_genusLabel->setText(flower::genusName(m_state.recipe.genus));
    setPhase(flower::BuildPhase::COMPLETE);
}

/* =========================================================================
 * Slots
 * ========================================================================= */

void AlchemistStudio::synthesizeBloom() {
    QString seed = m_seedInput->text().trimmed();
    if (seed.isEmpty()) seed = "ARMISTICE";

    /* Always build the pristine at aging=0 so the live wilt slider has
       an undamaged baseline to transform. Anomalies/turgor are then
       applied as a post-pass via applySliderWilt. */
    m_builder.setAging(0.0f);
    m_pristineState = m_builder.build(seed);
    m_pristineReady = true;

    /* Apply the current slider's wilt onto a fresh copy, then reset
       reveal to 0 so the bloom animation fires. */
    applySliderWilt();
    m_state.reveal = 0.0f;
    m_canvas->setFlowerState(&m_state);

    m_genusLabel->setText(flower::genusName(m_state.recipe.genus));
    updateMetaPanel();
    setPhase(flower::BuildPhase::SEEDING);
    m_tickTimer.start();
}

/* -------------------------------------------------------------------------
 * applySliderWilt -- LIVE effect.
 *
 * Copies the pristine state, then applies turgor-driven wilt geometry
 * based on the slider's current value. No rebuild, no animation: points
 * farther from the hub droop progressively as turgor falls, plus a
 * radial shrink that mirrors real-world wilting (flower contracts as
 * it loses water pressure).
 *
 * Mapping: slider 0..1 -> aging 0..1 -> turgor 1..0.15 via
 * flower::effectiveTurgor (flower_anomalia.h).
 * ------------------------------------------------------------------------- */
void AlchemistStudio::applySliderWilt() {
    if (!m_pristineReady) return;
    m_state = m_pristineState;

    const float aging = static_cast<float>(m_agingSlider->value()) / 100.0f;
    const float turgor = flower::effectiveTurgor(aging);
    m_state.recipe.aging  = aging;
    m_state.recipe.turgor = turgor;

    if (turgor < 0.99f) {
        const float wilt          = 1.0f - turgor;
        const float droopStrength = wilt * wilt * 0.55f;   /* quadratic wilt */
        const float radialScale   = 1.0f - wilt * 0.22f;   /* shrink toward hub */

        auto droop = [&](std::vector<flower::PetalCurve> &curves) {
            for (auto &c : curves) {
                for (size_t i = 0; i < c.xs.size(); ++i) {
                    c.xs[i] *= radialScale;
                    c.ys[i] *= radialScale;
                    const float rFromHub = std::sqrt(c.xs[i] * c.xs[i]
                                                   + c.ys[i] * c.ys[i]);
                    /* Tips droop more than bases: nonlinear in r.
                       rFromHub^1.35 gives subtle but natural acceleration. */
                    const float tipGain = std::pow(rFromHub, 1.35f);
                    c.ys[i] -= droopStrength * tipGain;
                }
            }
        };
        droop(m_state.petals);
        droop(m_state.secondary);

        for (size_t i = 0; i < m_state.scatterX.size(); ++i) {
            m_state.scatterX[i] *= radialScale;
            m_state.scatterY[i] *= radialScale;
            const float rFromHub = std::sqrt(m_state.scatterX[i] * m_state.scatterX[i]
                                            + m_state.scatterY[i] * m_state.scatterY[i]);
            const float tipGain = std::pow(rFromHub, 1.35f);
            m_state.scatterY[i] -= droopStrength * tipGain;
        }
    }

    updateMetaPanel();
}

void AlchemistStudio::tick() {
    const float step = (m_speedMode == flower::SpeedMode::TURBO)
                       ? TURBO_STEP : NORMAL_STEP;
    m_state.reveal += step;
    if (m_state.reveal >= 1.0f) {
        m_state.reveal = 1.0f;
        m_tickTimer.stop();
        setPhase(flower::BuildPhase::COMPLETE);
    } else if (m_state.reveal >= 0.90f) {
        setPhase(flower::BuildPhase::FINISHING);
    } else if (m_state.reveal >= 0.45f) {
        setPhase(flower::BuildPhase::BLOOMING);
    } else if (m_state.reveal >= 0.10f) {
        setPhase(flower::BuildPhase::OPENING);
    }
    m_canvas->setFlowerState(&m_state);
}

void AlchemistStudio::setPhase(flower::BuildPhase phase) {
    m_phase = phase;
    m_phaseLabel->setText(flower::buildPhaseName(phase));

    /* COMPLETE glows gold; working phases stay green */
    const QColor color = (phase == flower::BuildPhase::COMPLETE)
                         ? Palette::OPHANIM
                         : Palette::VENENUM;
    m_phaseLabel->setStyleSheet(QString(
        "font-family: 'Inter', 'Segoe UI'; font-size: 11px; font-weight: 700;"
        "letter-spacing: 2px; color: %1; background: transparent;"
    ).arg(toHex(color)));
}

void AlchemistStudio::onAgingChanged(int value) {
    QString label;
    if      (value <  15) label = "YOUNG";
    else if (value <  40) label = "FRESH";
    else if (value <  65) label = "MATURE";
    else if (value <  85) label = "WILTING";
    else                  label = "OVERWROUGHT";
    m_agingValue->setText(label);

    /* Live wilt effect: no rebuild, no animation. The flower droops as
       the slider drags -- the geometry is transformed directly from the
       pristine cached state. */
    if (!m_pristineReady) return;
    applySliderWilt();
    m_state.reveal = 1.0f;    /* already visible, stay visible */
    m_tickTimer.stop();       /* cancel any in-flight bloom animation */
    setPhase(flower::BuildPhase::COMPLETE);
    m_canvas->setFlowerState(&m_state);
}

void AlchemistStudio::onSpeedNormal() {
    m_speedMode = flower::SpeedMode::NORMAL;
    m_btnNormal->setChecked(true);
    m_btnTurbo->setChecked(false);
    m_tickTimer.setInterval(NORMAL_INTERVAL_MS);
}

void AlchemistStudio::onSpeedTurbo() {
    m_speedMode = flower::SpeedMode::TURBO;
    m_btnTurbo->setChecked(true);
    m_btnNormal->setChecked(false);
    m_tickTimer.setInterval(TURBO_INTERVAL_MS);
}

void AlchemistStudio::updateMetaPanel() {
    const QString meta = QString(
        "ALPHA  : %1\n"
        "MU     : %2\n"
        "EPS    : %3\n"
        "PETALS : %4\n"
        "LAYERS : %5\n"
        "TURGOR : %6\n"
        "ANOMALY: %7"
    ).arg(m_state.recipe.alpha, 0, 'f', 3)
     .arg(m_state.recipe.mu,    0, 'f', 3)
     .arg(m_state.recipe.eps,   0, 'f', 3)
     .arg(m_state.recipe.petals)
     .arg(m_state.recipe.layers)
     .arg(m_state.recipe.turgor,      0, 'f', 3)
     .arg(m_state.recipe.anomalyRate, 0, 'f', 3);
    m_metaLabel->setText(meta);
}

void AlchemistStudio::exportPng() {
    const QString seed = m_state.seed;  // Name the displayed specimen, not pending input.
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    const QString defaultName = QString("FLOWER_%1_%2.png").arg(seed.toUpper()).arg(stamp);
    const QString outDir = Armistice::Paths::exportPath(QStringLiteral("CANON/MATERIA/APP/FLOWER"));
    if (outDir.isEmpty()) { QMessageBox::warning(this, "Export unavailable", "No writable export directory is available. Check user-profile permissions."); return; }
    QDir().mkpath(outDir);

    QString path = QFileDialog::getSaveFileName(this,
        "Secure PNG", outDir + "/" + defaultName, "PNG Image (*.png)");
    if (path.isEmpty()) return;

    /* Temporarily force reveal=1.0 for export so the exported PNG is fully
       bloomed regardless of animation state. */
    const float priorReveal = m_state.reveal;
    m_state.reveal = 1.0f;
    /* QA-swarm fix: honor exportPng's bool result so an unwritable path or a
       null (un-laid-out) canvas surfaces as a failure flash instead of silently
       doing nothing while the user assumes the PNG was secured. */
    const bool ok = m_canvas->exportPng(path);
    m_state.reveal = priorReveal;
    m_canvas->setFlowerState(&m_state);

    if (!ok) {
        m_phaseLabel->setText("EXPORT FAILED");
        QTimer::singleShot(1800, this, [this]() {
            setPhase(m_phase);  /* restore last phase label text */
        });
    }
}

void AlchemistStudio::saveCultivar() {
    const QString seed = m_state.seed;  // Name the displayed specimen, not pending input.
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    const QString outDir = Armistice::Paths::exportPath(QStringLiteral("CANON/MATERIA/APP/FLOWER/CULTIVARS"));
    if (outDir.isEmpty()) { QMessageBox::warning(this, "Export unavailable", "No writable export directory is available. Check user-profile permissions."); return; }
    QDir().mkpath(outDir);

    /* Recipe JSON -- everything required to regenerate the exact flower. */
    QJsonObject obj;
    obj["seed"]        = seed;
    obj["genus"]       = flower::genusName(m_state.recipe.genus);
    obj["genus_index"] = static_cast<int>(m_state.recipe.genus);
    obj["alpha"]       = m_state.recipe.alpha;
    obj["mu"]          = m_state.recipe.mu;
    obj["eps"]         = m_state.recipe.eps;
    obj["petals"]      = m_state.recipe.petals;
    obj["layers"]      = m_state.recipe.layers;
    obj["twist"]       = m_state.recipe.twist;
    obj["flare"]       = m_state.recipe.flare;
    obj["strain"]      = m_state.recipe.strain;
    obj["aging"]       = m_state.recipe.aging;
    obj["turgor"]      = m_state.recipe.turgor;
    obj["anomalyRate"] = m_state.recipe.anomalyRate;
    obj["c1_hex"]      = m_state.recipe.c1.name();
    obj["c2_hex"]      = m_state.recipe.c2.name();
    obj["timestamp"]   = stamp;
    obj["identity"]    = IDENTITY_LAT;
    obj["version"]     = 1;

    const QString filename = QString("CULTIVAR_%1_%2_%3.json")
        .arg(seed.toUpper().replace(QRegularExpression("[^A-Z0-9_-]"), "_"))
        .arg(flower::genusName(m_state.recipe.genus))
        .arg(stamp);
    const QString path = outDir + "/" + filename;

    /* QA-swarm fix: don't report SEALED unless the open AND the full write
       actually succeeded -- the cultivar JSON is the deterministic regeneration
       key, so a silent open/short-write failure would lose an unreproducible
       specimen the user believes is saved. */
    const Armistice::AtomicWriteResult result = Armistice::writeJsonAtomically(
        path, QJsonDocument(obj), QJsonDocument::Indented);
    const bool ok = result.ok;

    /* Briefly flash the phase label to confirm (or report failure of) the save */
    m_phaseLabel->setText(ok ? tr("RECIPE SAVED") : tr("SAVE FAILED"));
    m_phaseLabel->setToolTip(ok ? filename : QString());
    QTimer::singleShot(1800, this, [this]() {
        m_phaseLabel->setToolTip(QString());
        setPhase(m_phase);  /* restore last phase label text */
    });
}

/* =========================================================================
 * Key handling
 * ========================================================================= */

void AlchemistStudio::keyPressEvent(QKeyEvent *event) {
    const int k = event->key();

    if (k == Qt::Key_Escape) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastEscTime < 500) { close(); return; }
        m_lastEscTime = now;
        return;
    }
    if (k == Qt::Key_X && !(event->modifiers() & Qt::ControlModifier)
                       && !m_seedInput->hasFocus()) {
        close(); return;
    }
    if (k == Qt::Key_F || k == Qt::Key_F11) {
        handleStandardKeys(this, event);  // Shared frameless maximize/restore behavior.
        return;
    }
    if ((k == Qt::Key_Return || k == Qt::Key_Enter) && !m_seedInput->hasFocus()) {
        synthesizeBloom(); return;
    }
    /* Ctrl+S = save cultivar, Ctrl+E = export png (Aranea-canonical shortcuts) */
    if (k == Qt::Key_S && (event->modifiers() & Qt::ControlModifier)) {
        saveCultivar(); return;
    }
    if (k == Qt::Key_E && (event->modifiers() & Qt::ControlModifier)) {
        exportPng(); return;
    }

    QMainWindow::keyPressEvent(event);
}

#ifdef _WIN32
bool AlchemistStudio::nativeEvent(const QByteArray &eventType, void *message, qintptr *result) {
    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif
