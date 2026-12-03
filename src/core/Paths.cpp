// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace Paths {

namespace {

QString genericData()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
}

// Where B.LAIR_QT keeps its library and theme.json: its AppDataLocation
// (organisation and program both "blairqt").
QString blairqtDataDir()
{
#ifdef Q_OS_WIN
    // %APPDATA%\blairqt\blairqt, the roaming profile; TALLY's own
    // GenericDataLocation is the local one.
    return QDir::fromNativeSeparators(qEnvironmentVariable("APPDATA")) + QStringLiteral("/blairqt/blairqt");
#else
    return genericData() + QStringLiteral("/blairqt/blairqt");
#endif
}

} // namespace

QString blairqtLibrary()
{
    QStringList candidates = {blairqtDataDir() + QStringLiteral("/library.sqlite3")};
#ifndef Q_OS_WIN
    candidates.append(QDir::homePath()
                      + QStringLiteral("/.var/app/io.gitlab.re_v0.blairqt/data/blairqt/blairqt/library.sqlite3"));
#endif
    for (const QString &path : candidates) {
        if (QFile::exists(path))
            return path;
    }
    return {};
}

QString blairqtTheme()
{
    const QString library = blairqtLibrary();
    const QString dir = library.isEmpty() ? blairqtDataDir() : QFileInfo(library).absolutePath();
    return dir + QStringLiteral("/theme.json");
}

QString blairqtSettings()
{
#ifdef Q_OS_WIN
    // QSettings' native format on Windows: the registry.
    return QStringLiteral("HKEY_CURRENT_USER\\Software\\blairqt\\blairqt");
#else
    const QString own = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                        + QStringLiteral("/blairqt/blairqt.conf");
    const QString flatpak = QDir::homePath() + QStringLiteral("/.var/app/io.gitlab.re_v0.blairqt/config/blairqt/blairqt.conf");
    return !QFile::exists(own) && QFile::exists(flatpak) ? flatpak : own;
#endif
}

QVariant blairqtSetting(const QString &key)
{
#ifdef Q_OS_WIN
    return QSettings(blairqtSettings(), QSettings::NativeFormat).value(key);
#else
    return QSettings(blairqtSettings(), QSettings::IniFormat).value(key);
#endif
}

QString blairqtDownloadDir()
{
    const QString dir = blairqtSetting(QStringLiteral("downloadDir")).toString();
    if (!dir.isEmpty())
        return QDir::cleanPath(dir);   // as B.LAIR_QT cleans it
    // Never changed in B.LAIR_QT: its default, when B.LAIR_QT is there at all.
    if (blairqtLibrary().isEmpty())
        return {};
    return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + QStringLiteral("/blairqt"));
}

bool isInside(const QString &path, const QString &folder)
{
    if (path.isEmpty() || folder.isEmpty())
        return false;
    const QString base = folder.endsWith(QLatin1Char('/')) ? folder : folder + QLatin1Char('/');
    return path.startsWith(base, pathCase());
}

bool samePath(const QString &a, const QString &b)
{
    return a.compare(b, pathCase()) == 0;
}

QString blairqtLibraryInUse()
{
    // A library chosen in the settings while it is there; else where
    // B.LAIR_QT keeps it now (it may have moved: installed as a Flatpak...).
    const QString chosen = QSettings().value(QStringLiteral("learn/blairqtDatabase")).toString();
    return !chosen.isEmpty() && QFileInfo(chosen).isFile() ? chosen : blairqtLibrary();
}

QString cacheDatabase()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/tally");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/tally.sqlite3");
}

QString clipModelHome()
{
    return genericData() + QStringLiteral("/tally/models");
}

namespace {

QString findModel(const QString &file)
{
    QStringList dirs{clipModelHome()};
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        dirs.append(dir + QStringLiteral("/tally/models"));
    for (const QString &dir : dirs) {
        const QString path = dir + QLatin1Char('/') + file;
        if (QFile::exists(path))
            return path;
    }
    return {};
}

} // namespace

QString clipModel()
{
    return findModel(QString::fromLatin1(kClipModelFile));
}

QString wd14Model()
{
    return findModel(QString::fromLatin1(kWd14ModelFile));
}

QString wd14Labels()
{
    return findModel(QString::fromLatin1(kWd14LabelsFile));
}

} // namespace Paths
