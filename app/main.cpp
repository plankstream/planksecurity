// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "translations.h"

#include <KAboutData>
#include <KLocalizedQmlContext>
#include <KLocalizedString>

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        qputenv("QT_QUICK_CONTROLS_STYLE", "org.kde.desktop");
    }

    QGuiApplication application(argc, argv);

    KLocalizedString::setApplicationDomain("planksecurity");
    // Dropped-in translations and the chosen language, before anything is translated
    Translations::setup("planksecurity");
    KAboutData aboutData(u"planksecurity"_s,
                         i18n("PlankSecurity"),
                         QStringLiteral(PROJECT_VERSION),
                         i18n("Shows the doorbell camera in a corner of the TV when someone rings"),
                         KAboutLicense::GPL_V2,
                         i18n("© 2026 PlankSecurity contributors"),
                         i18n("Not made by KDE, Home Assistant or Frigate."),
                         u"https://github.com/plankstream/planksecurity"_s);
    aboutData.setBugAddress("https://github.com/plankstream/planksecurity/issues");
    aboutData.setLicense(KAboutLicense::GPL_V2, KAboutLicense::OrLaterVersions);
    aboutData.setDesktopFileName(u"io.github.plankstream.PlankSecurity"_s);
    KAboutData::setApplicationData(aboutData);
    QGuiApplication::setWindowIcon(QIcon::fromTheme(u"io.github.plankstream.PlankSecurity"_s, QIcon(u":/io.github.plankstream.PlankSecurity.svg"_s)));

    QCommandLineParser parser;
    aboutData.setupCommandLine(&parser);
    const QCommandLineOption background(u"background"_s, i18n("Run in the background, showing the camera when the doorbell rings"));
    parser.addOption(background);
    parser.process(application);
    aboutData.processCommandLine(&parser);

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    if (parser.isSet(background)) {
        // No window until the doorbell rings, so closing nothing mustn't end it
        application.setQuitOnLastWindowClosed(false);
        engine.loadFromModule("io.github.plankstream.planksecurity", "Doorbell");
    } else {
        engine.loadFromModule("io.github.plankstream.planksecurity", "Main");
    }

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    return application.exec();
}
