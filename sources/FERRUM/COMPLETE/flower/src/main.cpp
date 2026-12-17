/*
 * FLOWER ALCHEMIST C++ EDITION -- Entry Point
 *
 * Cultivar-aware botanical synthesis from text seeds, grounded in the
 * 10-paper phyllotaxis corpus (Church, Prusinkiewicz-Lindenmayer,
 * Douady-Couder, Mitchison, Turing, Ronse De Craene, plus Vogel and
 * Gielis re-derivable from above).
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 * AUTHOR: Star Seeker
 */

#include <QApplication>
#include <QDebug>
#include <QIcon>
#include "armistice/armistice_runtime.h"

#ifdef QT_STATICPLUGIN
#include <QtPlugin>
Q_IMPORT_PLUGIN(QWindowsIntegrationPlugin)
Q_IMPORT_PLUGIN(QModernWindowsStylePlugin)
Q_IMPORT_PLUGIN(QICOPlugin)
#endif

#include "alchemist_studio.h"
#include "armistice/armistice_launcher.h"
#include "armistice/armistice_theme.h"
#include "armistice/armistice_logging.h"

/* Flower launcher -- immediate entry (no boot sequence required). */
class AlchymistaLauncher : public ArmisticeLauncher {
public:
    AlchymistaLauncher() : ArmisticeLauncher(
        "ARMISTICE // FLOWER ALCHEMIST",
        "SACRED BOTANY ENGINE v1.0",
        "ALCHYMISTA",
        "[1] INITIALIZE SEQUENCE"
    ) {}

    void launchAction() override {
        emit launched(QString());
        close();
    }
};

int main(int argc, char *argv[]) {
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName("Flower Alchemist");
    app.setOrganizationName("Armistice");
    if (!Armistice::Runtime::initialize(QStringLiteral("flower"))) {
        qCritical().noquote() << Armistice::Runtime::error();
        return 2;
    }
    app.setWindowIcon(QIcon(QStringLiteral(":/flower/flower.ico")));
    app.setStyleSheet(Armistice::mundaneCss());
    Armistice::Logger::init("FLOWER");

    auto *launcher = new AlchymistaLauncher;

    QObject::connect(launcher, &ArmisticeLauncher::launched,
                     [](const QString &) {
        auto *studio = new AlchemistStudio;
        studio->show();
    });

    launcher->show();
    return app.exec();
}
