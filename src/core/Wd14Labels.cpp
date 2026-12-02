// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Wd14Labels.h"

#include <QFile>

namespace {

// One CSV line: fields separated by commas, a field in double quotes may
// hold commas and doubled quotes.
QStringList splitCsv(const QString &line)
{
    QStringList out;
    QString field;
    bool quoted = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line[i];
        if (quoted) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < line.size() && line[i + 1] == QLatin1Char('"')) {
                    field += c;
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
        } else if (c == QLatin1Char('"')) {
            quoted = true;
        } else if (c == QLatin1Char(',')) {
            out.append(field);
            field.clear();
        } else {
            field += c;
        }
    }
    out.append(field);
    return out;
}

} // namespace

bool Wd14Labels::load(const QString &path, QString *error)
{
    names.clear();
    categories.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    const QStringList header = splitCsv(QString::fromUtf8(file.readLine()).trimmed());
    const qsizetype nameAt = header.indexOf(QStringLiteral("name"));
    const qsizetype categoryAt = header.indexOf(QStringLiteral("category"));
    if (nameAt < 0 || categoryAt < 0) {
        if (error)
            *error = QStringLiteral("no name and category columns");
        return false;
    }
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.isEmpty())
            continue;
        const QStringList fields = splitCsv(line);
        if (fields.size() <= std::max(nameAt, categoryAt)) {
            if (error)
                *error = QStringLiteral("a broken line: %1").arg(line);
            names.clear();
            categories.clear();
            return false;
        }
        names.append(fields[nameAt]);
        categories.append(fields[categoryAt].toInt());
    }
    if (names.isEmpty() && error)
        *error = QStringLiteral("no tags");
    return !names.isEmpty();
}
