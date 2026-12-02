// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "TallyDb.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

#include <cstring>

namespace {

QByteArray toBlob(const std::vector<float> &v)
{
    return QByteArray(reinterpret_cast<const char *>(v.data()), qsizetype(v.size() * sizeof(float)));
}

std::vector<float> fromBlob(const QByteArray &blob)
{
    std::vector<float> v(size_t(blob.size()) / sizeof(float));
    std::memcpy(v.data(), blob.constData(), v.size() * sizeof(float));
    return v;
}

const QChar kSep = QLatin1Char(' ');

// An empty list joins to a null QString, which SQLite gets as NULL: the
// NOT NULL columns refuse it, and the row is lost.
QString text(const QString &s)
{
    return s.isNull() ? QStringLiteral("") : s;
}

} // namespace

TallyDb::TallyDb(const QString &path)
    : m_connection(QStringLiteral("tally-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    db.setDatabaseName(path);
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=10000"));
    if (!db.open()) {
        m_error = db.lastError().text();
        return;
    }
    QSqlQuery q(db);
    const char *statements[] = {
        "PRAGMA journal_mode = WAL",
        "CREATE TABLE IF NOT EXISTS vectors ("
        "  path TEXT NOT NULL, model TEXT NOT NULL, size INTEGER NOT NULL, mtime INTEGER NOT NULL,"
        "  md5 TEXT NOT NULL, vector BLOB NOT NULL, PRIMARY KEY (path, model))",
        "CREATE TABLE IF NOT EXISTS review ("
        "  path TEXT PRIMARY KEY, status INTEGER NOT NULL, accepted TEXT NOT NULL,"
        "  rejected TEXT NOT NULL, at TEXT NOT NULL)",
    };
    for (const char *s : statements) {
        if (!q.exec(QString::fromLatin1(s))) {
            m_error = q.lastError().text();
            return;
        }
    }
    m_open = true;
}

TallyDb::~TallyDb()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

QHash<QString, TallyDb::Vector> TallyDb::vectors(const QString &model) const
{
    QHash<QString, Vector> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT path, size, mtime, md5, vector FROM vectors WHERE model = ?"));
    q.addBindValue(model);
    if (!q.exec())
        return out;
    while (q.next()) {
        Vector v;
        v.size = q.value(1).toLongLong();
        v.mtime = q.value(2).toLongLong();
        v.md5 = q.value(3).toString().toLatin1();
        v.values = fromBlob(q.value(4).toByteArray());
        out.insert(q.value(0).toString(), std::move(v));
    }
    return out;
}

void TallyDb::putVector(const QString &path, const QString &model, const Vector &vector)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO vectors (path, model, size, mtime, md5, vector)"
                             " VALUES (?, ?, ?, ?, ?, ?)"));
    q.addBindValue(path);
    q.addBindValue(model);
    q.addBindValue(vector.size);
    q.addBindValue(vector.mtime);
    q.addBindValue(text(QString::fromLatin1(vector.md5)));
    q.addBindValue(toBlob(vector.values));
    if (!q.exec())
        qWarning("TALLY: cannot keep the vector of %s: %s", qPrintable(path), qPrintable(q.lastError().text()));
}

QHash<QString, TallyDb::Review> TallyDb::reviews(const QStringList &paths) const
{
    QHash<QString, Review> out;
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("SELECT status, accepted, rejected FROM review WHERE path = ?"));
    for (const QString &path : paths) {
        // The one placeholder, bound anew for each picture.
        q.bindValue(0, path);
        if (q.exec() && q.next()) {
            Review r;
            r.status = q.value(0).toInt();
            r.accepted = q.value(1).toString().split(kSep, Qt::SkipEmptyParts);
            r.rejected = q.value(2).toString().split(kSep, Qt::SkipEmptyParts);
            out.insert(path, r);
        }
        q.finish();
    }
    return out;
}

void TallyDb::putReview(const QString &path, const Review &review)
{
    QSqlQuery q(QSqlDatabase::database(m_connection));
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO review (path, status, accepted, rejected, at)"
                             " VALUES (?, ?, ?, ?, ?)"));
    q.addBindValue(path);
    q.addBindValue(review.status);
    q.addBindValue(text(review.accepted.join(kSep)));
    q.addBindValue(text(review.rejected.join(kSep)));
    q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    if (!q.exec())
        qWarning("TALLY: cannot keep the review of %s: %s", qPrintable(path), qPrintable(q.lastError().text()));
}

void TallyDb::moved(const QString &from, const QString &to, qint64 size, qint64 mtime)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE OR REPLACE vectors SET path = ?, size = ?, mtime = ? WHERE path = ?"));
    q.addBindValue(to);
    q.addBindValue(size);
    q.addBindValue(mtime);
    q.addBindValue(from);
    if (!q.exec())
        qWarning("TALLY: cannot move the vector of %s: %s", qPrintable(from), qPrintable(q.lastError().text()));
    QSqlQuery d(db);
    d.prepare(QStringLiteral("DELETE FROM review WHERE path = ?"));
    d.addBindValue(from);
    d.exec();
}

void TallyDb::begin()
{
    QSqlDatabase::database(m_connection).transaction();
}

void TallyDb::commit()
{
    QSqlDatabase::database(m_connection).commit();
}
