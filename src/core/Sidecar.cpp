// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Sidecar.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

#ifdef Q_OS_WIN
#include <QDir>
#include <windows.h>
#endif

namespace Sidecar {

QString pathFor(const QString &imagePath)
{
    const QFileInfo fi(imagePath);
    return fi.absolutePath() + QLatin1Char('/') + QLatin1Char('.') + fi.fileName() + QStringLiteral(".txt");
}

QStringList read(const QString &imagePath)
{
    QFile file(pathFor(imagePath));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    static const QRegularExpression space(QStringLiteral("\\s+"));
    return QString::fromUtf8(file.readAll()).split(space, Qt::SkipEmptyParts);
}

WriteResult merge(const QString &imagePath, const QStringList &tags)
{
    WriteResult result;
    const QString path = pathFor(imagePath);
    result.existed = QFile::exists(path);
    QStringList all = read(imagePath);
    QSet<QString> have(all.begin(), all.end());
    for (const QString &tag : tags) {
        const QString t = tag.trimmed();
        if (t.isEmpty() || t.contains(QLatin1Char(' ')) || have.contains(t))
            continue;
        have.insert(t);
        all.append(t);
        ++result.added;
    }
    if (result.added == 0) {
        result.ok = true;
        return result;
    }
#ifdef Q_OS_WIN
    // Windows will not replace a hidden file in place.
    SetFileAttributesW(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(path).utf16()),
                       FILE_ATTRIBUTE_NORMAL);
#endif
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        result.error = file.errorString();
        return result;
    }
    file.write(all.join(QLatin1Char(' ')).toUtf8());
    if (!file.commit()) {
        result.error = file.errorString();
        return result;
    }
#ifdef Q_OS_WIN
    SetFileAttributesW(reinterpret_cast<const wchar_t *>(QDir::toNativeSeparators(path).utf16()),
                       FILE_ATTRIBUTE_HIDDEN);
#endif
    result.ok = true;
    return result;
}

} // namespace Sidecar
