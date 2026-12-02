// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Paths.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace Paths {

namespace {

QString genericData()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
}

} // namespace

QString blairqtLibrary()
{
    const QStringList candidates = {
        genericData() + QStringLiteral("/blairqt/blairqt/library.sqlite3"),
        QDir::homePath() + QStringLiteral("/.var/app/io.gitlab.re_v0.blairqt/data/blairqt/blairqt/library.sqlite3"),
    };
    for (const QString &path : candidates) {
        if (QFile::exists(path))
            return path;
    }
    return {};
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

QString clipModel()
{
    const QString file = QString::fromLatin1(kClipModelFile);
    QStringList dirs{clipModelHome()};
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        dirs.append(dir + QStringLiteral("/tally/models"));
    // Next to the program, for a build that is not installed.
    dirs.append(QStringLiteral(TALLY_SOURCE_DIR "/models"));
    for (const QString &dir : dirs) {
        const QString path = dir + QLatin1Char('/') + file;
        if (QFile::exists(path))
            return path;
    }
    return {};
}

} // namespace Paths
