// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Appearance.h"
#include "MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("tally"));
    QApplication::setApplicationName(QStringLiteral("tally"));
    QApplication::setApplicationDisplayName(QStringLiteral("TALLY"));
    QApplication::setApplicationVersion(QStringLiteral(TALLY_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("io.github.re_v0.Tally"));
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("io.github.re_v0.Tally"),
                                                 QIcon(QStringLiteral(":/io.github.re_v0.Tally.svg"))));

    // The language chosen (or the system's, or B.LAIR_QT's): Qt's own texts
    // and TALLY's: installed (Linux), in the translations folder next to the program
    // (the Windows zip), else built next to the program.
    const QLocale locale(Appearance::effectiveLanguage());
    QLocale::setDefault(locale);
    QTranslator qt, own;
    if (qt.load(locale, QStringLiteral("qtbase"), QStringLiteral("_"), QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QApplication::installTranslator(&qt);
    for (const QString &dir : {QApplication::applicationDirPath() + QStringLiteral("/../share/tally/translations"),
                               QApplication::applicationDirPath() + QStringLiteral("/translations"),
                               QApplication::applicationDirPath()}) {
        if (own.load(locale, QStringLiteral("tally"), QStringLiteral("_"), dir)) {
            QApplication::installTranslator(&own);
            break;
        }
    }
    Appearance::applyTheme();

    MainWindow window;
    window.show();
    window.offerSupportSoon();
    return app.exec();
}
