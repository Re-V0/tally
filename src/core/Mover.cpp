// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Mover.h"

#include "Paths.h"
#include "Preprocess.h"
#include "Sidecar.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <filesystem>
#include <system_error>

namespace Mover {

namespace {

bool systemTrash(const QString &path)
{
    return QFile::moveToTrash(path);
}

bool (*g_trash)(const QString &) = systemTrash;

std::filesystem::path native(const QString &path)
{
#ifdef Q_OS_WIN
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(QFile::encodeName(path).toStdString());
#endif
}

// A rename and nothing else. QFile::rename, where a rename cannot be done
// (another filesystem), copies the file itself and deletes the original
// outright: no check, no trash. This one just fails there.
bool renameOnly(const QString &from, const QString &to)
{
    if (QFileInfo::exists(to))
        return false;
    std::error_code error;
    std::filesystem::rename(native(from), native(to), error);
    return !error;
}

} // namespace

void setTrash(bool (*trash)(const QString &path))
{
    g_trash = trash ? trash : systemTrash;
}

QString freeName(const QString &folder, const QString &fileName)
{
    const QDir dir(folder);
    auto taken = [&](const QString &name) {
        const QString path = dir.filePath(name);
        return QFileInfo::exists(path) || QFileInfo::exists(Sidecar::pathFor(path));
    };
    if (!taken(fileName))
        return dir.filePath(fileName);
    const QFileInfo info(fileName);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix();
    for (int n = 2;; ++n) {
        const QString candidate = QStringLiteral("%1 (%2)%3").arg(base).arg(n).arg(suffix);
        if (!taken(candidate))
            return dir.filePath(candidate);
    }
}

Result move(const QString &path, const QString &folder, const QStringList &tags, Mode mode)
{
    const bool keep = mode == Mode::Copy;
    Result r;
    const QFileInfo source(path);
    if (!source.isFile()) {
        r.error = QStringLiteral("no such file");
        return r;
    }
    if (!QDir().mkpath(folder)) {
        r.error = QStringLiteral("cannot make the folder %1").arg(folder);
        return r;
    }
    if (Paths::samePath(QFileInfo(folder).canonicalFilePath(), source.canonicalPath())) {
        r.error = QStringLiteral("the picture is in that folder already");
        return r;
    }
    const QStringList oldTags = Sidecar::read(path);
    const QString oldSidecar = Sidecar::pathFor(path);

    // The same bytes under the same name there already: no second copy, the
    // tags go to that one and this one to the trash.
    const QString same = QDir(folder).filePath(source.fileName());
    if (QFileInfo(same).isFile() && Preprocess::md5Of(same) == Preprocess::md5Of(path)) {
        const Sidecar::WriteResult written = Sidecar::merge(same, oldTags + tags);
        if (!written.ok) {
            r.error = QStringLiteral("cannot write the tags file: %1").arg(written.error);
            return r;
        }
        r.ok = true;
        r.newPath = QFileInfo(same).canonicalFilePath();
        if (keep)
            return r;
        if (!g_trash(path)) {
            r.originalLeft = true;
            return r;
        }
        QFile::remove(oldSidecar);
        return r;
    }

    const QString target = freeName(folder, source.fileName());

    bool renamed = !keep && renameOnly(path, target);
    if (!renamed) {
        // Another filesystem: a copy, checked, before anything is removed.
        const QByteArray md5 = Preprocess::md5Of(path);
        if (md5.isEmpty() || !QFile::copy(path, target) || Preprocess::md5Of(target) != md5) {
            QFile::remove(target);
            r.error = QStringLiteral("cannot copy to %1").arg(target);
            return r;
        }
    }
    const Sidecar::WriteResult written = Sidecar::merge(target, oldTags + tags);
    if (!written.ok) {
        if (renamed)
            renameOnly(target, path);
        else
            QFile::remove(target);
        QFile::remove(Sidecar::pathFor(target));
        r.error = QStringLiteral("cannot write the tags file: %1").arg(written.error);
        return r;
    }
    r.ok = true;
    r.newPath = QFileInfo(target).canonicalFilePath();
    if (keep)
        return r;
    if (!renamed && !g_trash(path)) {
        r.originalLeft = true;
        return r;   // the old tags file stays with the original
    }
    // Its tags are in the new tags file now.
    QFile::remove(oldSidecar);
    return r;
}

} // namespace Mover
