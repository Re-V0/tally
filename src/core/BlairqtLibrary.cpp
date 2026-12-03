// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "BlairqtLibrary.h"

#include "Paths.h"
#include "Preprocess.h"
#include "Sidecar.h"
#include "Sources.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {

QSqlDatabase databaseOf(const QString &connection)
{
    return QSqlDatabase::database(connection, false);
}

} // namespace

BlairqtLibrary::BlairqtLibrary(const QString &database)
    : m_connection(QStringLiteral("blairqt-write-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    // SQLite would make a new, empty database: only B.LAIR_QT's own is
    // written to.
    if (database.isEmpty() || !QFileInfo(database).isFile()) {
        m_error = QStringLiteral("no library at %1").arg(database);
        return;
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    db.setDatabaseName(database);
    // B.LAIR_QT may be running and writing too: wait for it a while.
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=10000"));
    if (!db.open()) {
        m_error = db.lastError().text();
        return;
    }
    QSqlQuery q(db);
    const int version = q.exec(QStringLiteral("PRAGMA user_version")) && q.next() ? q.value(0).toInt() : -1;
    q.finish();
    if (version != kSchema) {
        m_error = QStringLiteral("B.LAIR_QT's library is of schema %1; TALLY knows schema %2 only").arg(version).arg(kSchema);
        return;
    }
    if (!q.exec(QStringLiteral("SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name IN ('posts', 'post_tags')"))
        || !q.next() || q.value(0).toInt() != 2) {
        m_error = QStringLiteral("B.LAIR_QT's library has no posts and post_tags tables");
        return;
    }
    m_open = true;
}

BlairqtLibrary::~BlairqtLibrary()
{
    {
        QSqlDatabase db = databaseOf(m_connection);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

QString BlairqtLibrary::pathUnder(const QString &root, const QString &file)
{
    const QString cleanFile = QDir::cleanPath(QFileInfo(file).absoluteFilePath());
    if (root.isEmpty())
        return cleanFile;
    const QString cleanRoot = QDir::cleanPath(root);
    // The part below the folder, after the folder as B.LAIR_QT writes it (on
    // Windows also in its case).
    const auto under = [&cleanRoot](const QString &folder, const QString &path) {
        const QString rest = path.mid(folder.size());
        return cleanRoot.endsWith(QLatin1Char('/')) || rest.startsWith(QLatin1Char('/'))
                   ? cleanRoot + rest
                   : cleanRoot + QLatin1Char('/') + rest;
    };
    if (Paths::isInside(cleanFile, cleanRoot))
        return under(cleanRoot, cleanFile);
    const QString canonicalRoot = QFileInfo(cleanRoot).canonicalFilePath();
    const QString canonicalFile = QFileInfo(cleanFile).canonicalFilePath();
    if (canonicalRoot.isEmpty() || !Paths::isInside(canonicalFile, canonicalRoot))
        return cleanFile;
    return under(canonicalRoot, canonicalFile);
}

BlairqtLibrary::Outcome BlairqtLibrary::add(const QString &path, QString *error)
{
    const auto fail = [error](const QString &why) {
        if (error)
            *error = why;
        return Outcome::Failed;
    };
    if (!m_open)
        return fail(m_error);
    const QFileInfo fi(path);
    if (!fi.isFile())
        return fail(QStringLiteral("no such file"));
    // As B.LAIR_QT's import stores it: the absolute path.
    const QString filePath = QDir::cleanPath(fi.absoluteFilePath());
    const QStringList tags = Sources::cleanTags(Sidecar::read(filePath));

    QSqlDatabase db = databaseOf(m_connection);
    if (!db.transaction())
        return fail(db.lastError().text());
    const auto abort = [&](const QString &why) {
        db.rollback();
        return fail(why);
    };

    QSqlQuery insertTag(db);
    // OR IGNORE: post_tags is (tag, post_id), tags without case.
    insertTag.prepare(QStringLiteral("INSERT OR IGNORE INTO post_tags (post_id, tag) VALUES (?, ?)"));
    const auto addTags = [&](qint64 row, const QStringList &list) {
        for (const QString &tag : list) {
            insertTag.bindValue(0, row);
            insertTag.bindValue(1, tag);
            if (!insertTag.exec())
                return false;
        }
        return true;
    };

    // The file has an entry already, however its path was written then (as
    // B.LAIR_QT's hasFile() looks): only its new tags are added.
    const QString canonical = fi.canonicalFilePath();
    QSqlQuery known(db);
    known.prepare(QStringLiteral("SELECT id, tags FROM posts WHERE file_path IN (?, ?, ?)"
                                 " OR replace(file_path, '//', '/') IN (?, ?) LIMIT 1"));
    known.addBindValue(path);
    known.addBindValue(filePath);
    known.addBindValue(canonical);
    known.addBindValue(filePath);
    known.addBindValue(canonical);
    if (!known.exec())
        return abort(known.lastError().text());
    if (known.next()) {
        const qint64 row = known.value(0).toLongLong();
        QStringList all = known.value(1).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        known.finish();
        QSet<QString> have;
        for (const QString &tag : all)
            have.insert(tag.toLower());
        QStringList added;
        for (const QString &tag : tags) {
            if (!have.contains(tag.toLower())) {
                have.insert(tag.toLower());
                added.append(tag);
            }
        }
        if (added.isEmpty()) {
            db.rollback();
            return Outcome::AlreadyThere;
        }
        all += added;
        QSqlQuery update(db);
        update.prepare(QStringLiteral("UPDATE posts SET tags = ? WHERE id = ?"));
        update.addBindValue(all.join(QLatin1Char(' ')));
        update.addBindValue(row);
        if (!update.exec())
            return abort(update.lastError().text());
        if (!addTags(row, added))
            return abort(insertTag.lastError().text());
        return db.commit() ? Outcome::TagsAdded : fail(db.lastError().text());
    }

    // The same bytes imported from disk before, and still there: B.LAIR_QT's
    // import skips such a file too.
    const QString md5 = QString::fromLatin1(Preprocess::md5Of(filePath));
    if (md5.isEmpty())
        return abort(QStringLiteral("cannot read the file"));
    QSqlQuery same(db);
    same.prepare(QStringLiteral("SELECT file_path FROM posts WHERE source = ? AND post_id = ? LIMIT 1"));
    same.addBindValue(QString::fromLatin1(kLocalSource));
    same.addBindValue(md5);
    if (!same.exec())
        return abort(same.lastError().text());
    const QString other = same.next() ? same.value(0).toString() : QString();
    same.finish();
    if (!other.isEmpty() && QFileInfo::exists(other)) {
        db.rollback();
        return Outcome::AlreadyThere;
    }

    // The row B.LAIR_QT's import writes for a file from disk: the columns
    // of a site (URLs, rating, source page) empty, the score 0.
    const QSize size = QImageReader(filePath).size();
    QSqlQuery insert(db);
    insert.prepare(QStringLiteral(
        "INSERT INTO posts (source, post_id, file_path, file_url, preview_url, rating, score, width, height,"
        " source_url, post_page_url, tags, downloaded_at)"
        " VALUES (?, ?, ?, NULL, NULL, NULL, 0, ?, ?, NULL, NULL, ?, ?)"));
    insert.addBindValue(QString::fromLatin1(kLocalSource));
    insert.addBindValue(md5);
    insert.addBindValue(filePath);
    insert.addBindValue(size.isValid() ? size.width() : 0);
    insert.addBindValue(size.isValid() ? size.height() : 0);
    insert.addBindValue(tags.join(QLatin1Char(' ')));
    insert.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    if (!insert.exec())
        return abort(insert.lastError().text());
    const qint64 row = insert.lastInsertId().toLongLong();
    if (row <= 0)
        return abort(QStringLiteral("the new entry has no id"));
    if (!addTags(row, tags))
        return abort(insertTag.lastError().text());
    return db.commit() ? Outcome::Added : fail(db.lastError().text());
}
