// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Sources.h"

#include "Sidecar.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>

namespace Sources {

bool isPicture(const QString &path)
{
    static const QSet<QString> formats = [] {
        QSet<QString> out;
        for (const QByteArray &f : QImageReader::supportedImageFormats())
            out.insert(QString::fromLatin1(f).toLower());
        // Formats Qt reads but names differently, and none it cannot.
        out.insert(QStringLiteral("jpeg"));
        out.insert(QStringLiteral("jpg"));
        out.remove(QStringLiteral("svg"));
        out.remove(QStringLiteral("svgz"));
        out.remove(QStringLiteral("pdf"));
        return out;
    }();
    return formats.contains(QFileInfo(path).suffix().toLower());
}

QStringList picturesIn(const QString &folder)
{
    QStringList out;
    QSet<QString> seen;
    QDirIterator it(folder, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories
                                                                   | QDirIterator::FollowSymlinks);
    while (it.hasNext()) {
        const QFileInfo fi(it.next());
        if (fi.fileName().startsWith(QLatin1Char('.')) || !isPicture(fi.fileName()))
            continue;
        const QString canonical = fi.canonicalFilePath();
        if (!canonical.isEmpty() && !seen.contains(canonical)) {
            seen.insert(canonical);
            out.append(canonical);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

QString unescapeTag(const QString &tag)
{
    if (!tag.contains(QLatin1Char('&')))
        return tag;
    static const QRegularExpression entity(QStringLiteral("&(#[0-9]{1,7}|#[xX][0-9a-fA-F]{1,6}|amp|quot|apos|lt|gt);"));
    QString out;
    qsizetype last = 0;
    auto it = entity.globalMatch(tag);
    while (it.hasNext()) {
        const auto m = it.next();
        out += QStringView(tag).mid(last, m.capturedStart() - last);
        const QString name = m.captured(1);
        QString text;
        if (name.startsWith(QLatin1Char('#'))) {
            bool ok = false;
            const bool hex = name.size() > 1 && (name[1] == QLatin1Char('x') || name[1] == QLatin1Char('X'));
            const uint code = hex ? name.mid(2).toUInt(&ok, 16) : name.mid(1).toUInt(&ok, 10);
            if (ok && code > 0 && code <= 0x10FFFF && !(code >= 0xD800 && code <= 0xDFFF)) {
                const char32_t c = code;
                text = QString::fromUcs4(&c, 1);
            }
        } else {
            static const QHash<QString, QString> named{{QStringLiteral("amp"), QStringLiteral("&")},
                                                       {QStringLiteral("quot"), QStringLiteral("\"")},
                                                       {QStringLiteral("apos"), QStringLiteral("'")},
                                                       {QStringLiteral("lt"), QStringLiteral("<")},
                                                       {QStringLiteral("gt"), QStringLiteral(">")}};
            text = named.value(name);
        }
        out += text.isEmpty() || text.at(0).isSpace() ? m.captured(0) : text;
        last = m.capturedEnd();
    }
    out += QStringView(tag).mid(last);
    return out;
}

QStringList cleanTags(const QStringList &tags)
{
    QStringList out;
    QSet<QString> seen;
    for (const QString &tag : tags) {
        const QString t = unescapeTag(tag);
        if (!t.isEmpty() && !seen.contains(t)) {
            seen.insert(t);
            out.append(t);
        }
    }
    return out;
}

QVector<TaggedPicture> fromBlairqt(const QString &database, QString *error)
{
    QVector<TaggedPicture> out;
    const QString name = QStringLiteral("blairqt-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        db.setDatabaseName(database);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=5000"));
        if (!db.open()) {
            if (error)
                *error = db.lastError().text();
        } else {
            QSqlQuery q(db);
            if (!q.exec(QStringLiteral("SELECT source, file_path, tags FROM posts ORDER BY id"))) {
                if (error)
                    *error = q.lastError().text();
            }
            static const QRegularExpression space(QStringLiteral("\\s+"));
            QSet<QString> seen;
            while (q.next()) {
                const QStringList tags = cleanTags(q.value(2).toString().split(space, Qt::SkipEmptyParts));
                if (tags.isEmpty())
                    continue;
                const QFileInfo fi(q.value(1).toString());
                if (!isPicture(fi.fileName()))
                    continue;
                const QString canonical = fi.canonicalFilePath();   // empty when the file is gone
                if (canonical.isEmpty() || seen.contains(canonical))
                    continue;
                seen.insert(canonical);
                out.append({canonical, q.value(0).toString(), tags});
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    return out;
}

QVector<TaggedPicture> fromFolder(const QString &folder)
{
    QVector<TaggedPicture> out;
    for (const QString &path : picturesIn(folder)) {
        const QStringList tags = cleanTags(Sidecar::read(path));
        if (!tags.isEmpty())
            out.append({path, QStringLiteral("folder"), tags});
    }
    return out;
}

QVector<TaggedPicture> combine(const QVector<QVector<TaggedPicture>> &lists)
{
    QVector<TaggedPicture> out;
    QSet<QString> seen;
    for (const auto &list : lists) {
        for (const TaggedPicture &p : list) {
            if (!seen.contains(p.path)) {
                seen.insert(p.path);
                out.append(p);
            }
        }
    }
    return out;
}

} // namespace Sources
