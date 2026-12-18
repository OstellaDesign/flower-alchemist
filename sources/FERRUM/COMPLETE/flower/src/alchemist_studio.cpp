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
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMimeData>
#include <QRegularExpression>
#include <QShortcut>
#include <QSignalBlocker>
#include <QUrl>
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

    auto *recipeOptions = new QHBoxLayout;
    recipeOptions->setSpacing(columnGap);
    recipeOptions->addWidget(new ArmisticeSectionLabel(tr("ANOMALIES")));
    m_anomalyInput = new QDoubleSpinBox;
    m_anomalyInput->setMinimumHeight(buttonHeight);
    m_anomalyInput->setRange(0.0, 15.0);
    m_anomalyInput->setDecimals(2);
    m_anomalyInput->setSingleStep(1.0);
    m_anomalyInput->setSpecialValueText(tr("Off"));
    m_anomalyInput->setSuffix(tr(" %"));
    m_anomalyInput->setAccessibleName(tr("Synthesis anomaly rate"));
    m_anomalyInput->setToolTip(tr("Seeded changes to bloom geometry on the next synthesis."));
    if (!highContrast) {
        m_anomalyInput->setStyleSheet(QStringLiteral(
            "QDoubleSpinBox { font-family:'Inter','Segoe UI'; font-size:12px; font-weight:600;"
            " color:%1; background:%2; border:1px solid %3; border-radius:3px; padding:3px 21px 3px 8px; }"
            "QDoubleSpinBox:focus { border-color:%4; }"
            "QDoubleSpinBox QLineEdit { color:%1; background:transparent; border:none; padding:0; }"
            "QDoubleSpinBox::up-button, QDoubleSpinBox::down-button { width:19px; height:15px;"
            " subcontrol-origin:border; background:%2; border-left:1px solid %3; }"
            "QDoubleSpinBox::up-button { subcontrol-position:top right; top:1px; right:1px; }"
            "QDoubleSpinBox::down-button { subcontrol-position:bottom right; bottom:1px; right:1px; }"
            "QDoubleSpinBox::up-button:hover, QDoubleSpinBox::down-button:hover { background:%5; }"
            "QDoubleSpinBox::up-arrow { image:url(:/flower/step-up.png); width:9px; height:6px; }"
            "QDoubleSpinBox::down-arrow { image:url(:/flower/step-down.png); width:9px; height:6px; }")
            .arg(toHex(Palette::PRUINA), toHex(Palette::SERAPH), toHex(Palette::EIGENGRAU),
                 focus, toHex(Armistice::blend(Palette::SERAPH, identityC1, 0.15))));
    }
    recipeOptions->addWidget(m_anomalyInput, 1);
    sideLayout->addLayout(recipeOptions);

    m_btnSynth = makeButton(tr("Synthesize bloom"), tr("Grow the cultivar from this seed (Enter)."), true);
    connect(m_btnSynth, &QPushButton::clicked, this, &AlchemistStudio::synthesizeBloom);
    m_clusterButton = makeButton(tr("Cluster"), tr("Grow a branched cluster of this cultivar on the next synthesis."));
    m_clusterButton->setCheckable(true);
    auto *synthesisOptions = new QHBoxLayout;
    synthesisOptions->setSpacing(columnGap);
    synthesisOptions->addWidget(m_btnSynth, 1);
    synthesisOptions->addWidget(m_clusterButton);
    sideLayout->addLayout(synthesisOptions);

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
    ageLayout->setSpacing(columnGap);

    m_agingSlider = new QSlider(Qt::Horizontal);
    m_agingSlider->setRange(0, 100);
    m_agingSlider->setValue(0);
    m_agingSlider->setAccessibleName("Flower aging");
    m_agingSlider->setToolTip("Age the current bloom without rebuilding its geometry.");
    m_agingSlider->setStyleSheet(Armistice::sliderCss(Palette::VENENUM));
    connect(m_agingSlider, &QSlider::valueChanged, this, &AlchemistStudio::onAgingChanged);

    m_agingValue = new QLabel("YOUNG");
    m_agingValue->setStyleSheet(QString(
        "font-family: 'Inter', 'Segoe UI'; font-size: 11px; font-weight: 600;"
        "letter-spacing: 1px; color: %1; background: transparent;"
    ).arg(toHex(Palette::VENENUM)));
    m_agingValue->ensurePolished();
    m_agingValue->setMinimumWidth(m_agingValue->fontMetrics().horizontalAdvance(QStringLiteral("OVERWROUGHT")));
    m_agingValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    ageLayout->addWidget(m_agingSlider, 1);
    ageLayout->addWidget(m_agingValue);
    sideLayout->addWidget(ageRow);

    /* Separate the genus and status so their longest labels fit with the scrollbar. */
    {
        QWidget *headerRow = new QWidget;
        headerRow->setStyleSheet("background: transparent;");
        auto *rowLay = new QVBoxLayout(headerRow);
        rowLay->setContentsMargins(0, 6, 0, 0);
        rowLay->setSpacing(2);

        m_genusLabel = new QLabel("--");
        m_genusLabel->setStyleSheet(QString(
            "font-family: 'Cinzel', 'Georgia', serif; font-size: 17px; font-weight: 700;"
            "letter-spacing: 2px; color: %1; background: transparent;"
        ).arg(identityC1.name()));

        m_phaseLabel = new QLabel("IDLE");
        m_phaseLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_phaseLabel->setStyleSheet(QString(
            "font-family: 'Inter', 'Segoe UI'; font-size: 11px; font-weight: 600;"
            "letter-spacing: 0.5px; color: %1; background: transparent;"
        ).arg(toHex(Palette::VENENUM)));

        rowLay->addWidget(m_genusLabel);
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
    auto *openRecipe = makeButton(tr("Open recipe"), tr("Restore a cultivar (Ctrl+O), or drop its JSON onto the canvas."));
    connect(openRecipe, &QPushButton::clicked, this, [this]() {
        const QString directory = Armistice::Paths::exportPath(QStringLiteral("CANON/MATERIA/APP/FLOWER/CULTIVARS"));
        const QString path = QFileDialog::getOpenFileName(this, tr("Open cultivar recipe"), directory,
                                                        tr("Cultivar recipes (*.json)"));
        if (!path.isEmpty()) openCultivar(path);
    });
    sideLayout->addWidget(openRecipe);
    auto *openShortcut = new QShortcut(QKeySequence::Open, this);
    connect(openShortcut, &QShortcut::activated, openRecipe, &QPushButton::click);

    /* ---- Canvas ---- */
    m_canvas = new FlowerCanvas;
    setAcceptDrops(true);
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
    showCultivar({QStringLiteral("ARMISTICE")}, false);
}

/* =========================================================================
 * Slots
 * ========================================================================= */

void AlchemistStudio::synthesizeBloom() {
    QString seed = m_seedInput->text().trimmed();
    if (seed.isEmpty()) seed = "ARMISTICE";
    flower::CultivarSettings settings;
    settings.seed = seed;
    settings.agingPercent = m_agingSlider->value();
    settings.anomalyRate = static_cast<float>(m_anomalyInput->value() / 100.0);
    settings.layout = m_clusterButton->isChecked() ? flower::BloomLayout::Cluster : flower::BloomLayout::Single;
    showCultivar(settings, true);
}

void AlchemistStudio::showCultivar(const flower::CultivarSettings &settings, bool animate) {
    m_tickTimer.stop();
    m_pristineState = flower::synthesizeCultivar(m_builder, settings);
    m_pristineReady = true;

    const QSignalBlocker blockSlider(m_agingSlider);
    m_seedInput->setText(settings.seed);
    m_agingSlider->setValue(settings.agingPercent);
    m_anomalyInput->setValue(settings.anomalyRate * 100.0);
    m_clusterButton->setChecked(settings.layout == flower::BloomLayout::Cluster);
    applySliderWilt();
    m_state.reveal = animate ? 0.0f : 1.0f;
    m_canvas->setFlowerState(&m_state);
    m_genusLabel->setText(flower::genusName(m_state.recipe.genus));
    setPhase(animate ? flower::BuildPhase::SEEDING : flower::BuildPhase::COMPLETE);
    if (animate) m_tickTimer.start();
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
    const int value = m_agingSlider->value();
    QString label;
    if      (value <  15) label = "YOUNG";
    else if (value <  40) label = "FRESH";
    else if (value <  65) label = "MATURE";
    else if (value <  85) label = "WILTING";
    else                 label = "OVERWROUGHT";
    m_agingValue->setText(label);
    const float aging = static_cast<float>(value) / 100.0f;
    m_state = flower::wiltBloom(m_pristineState, aging);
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

void AlchemistStudio::onAgingChanged(int) {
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

    QJsonObject obj = flower::cultivarJson(m_state);
    obj["timestamp"] = stamp;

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

static QString droppedRecipe(const QMimeData &mime) {
    const auto urls = mime.urls();
    if (urls.size() != 1 || !urls.front().isLocalFile()) return {};
    const QString file = urls.front().toLocalFile();
    return file.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive) ? file : QString();
}

void AlchemistStudio::dragEnterEvent(QDragEnterEvent *event) {
    if (!droppedRecipe(*event->mimeData()).isEmpty()) event->acceptProposedAction();
}

void AlchemistStudio::dropEvent(QDropEvent *event) {
    const QString path = droppedRecipe(*event->mimeData());
    if (!path.isEmpty() && openCultivar(path)) event->acceptProposedAction();
}

bool AlchemistStudio::openCultivar(const QString &path) {
    QFile file(path);
    constexpr qint64 maxRecipeBytes = 64 * 1024;
    if (QFileInfo(file).isFile() && file.open(QIODevice::ReadOnly)) {
        const QByteArray bytes = file.read(maxRecipeBytes + 1);
        if (bytes.size() <= maxRecipeBytes) {
            const auto settings = flower::readCultivar(QJsonDocument::fromJson(bytes).object());
            if (settings) {
                showCultivar(*settings, false);
                return true;
            }
        }
    }
    m_phaseLabel->setText(tr("RECIPE INVALID"));
    QTimer::singleShot(1800, this, [this]() { setPhase(m_phase); });
    return false;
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
