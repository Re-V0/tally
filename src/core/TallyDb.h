// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include "Wd14Labels.h"

#include <vector>

// TALLY's own database: CLIP vectors of pictures (so a picture is read only
// once while it does not change) and how far the review of each got.
// One object per thread: each holds its own connection.
class TallyDb
{
public:
    explicit TallyDb(const QString &path);
    ~TallyDb();
    TallyDb(const TallyDb &) = delete;
    TallyDb &operator=(const TallyDb &) = delete;

    bool isOpen() const { return m_open; }
    QString error() const { return m_error; }

    struct Vector {
        qint64 size = 0;
        qint64 mtime = 0;            // ms since the epoch
        QByteArray md5;
        std::vector<float> values;   // L2-normalised
    };
    // Every vector made by this model, by path.
    QHash<QString, Vector> vectors(const QString &model) const;
    void putVector(const QString &path, const QString &model, const Vector &vector);

    // WD14's tags of pictures (those above a low floor), by path.
    struct Wd14Row {
        qint64 size = 0;
        qint64 mtime = 0;
        QVector<Wd14Tag> tags;
    };
    QHash<QString, Wd14Row> wd14(const QString &model) const;
    void putWd14(const QString &path, const QString &model, const Wd14Row &row);

    enum Status { Unseen = 0, Reviewed = 1, Written = 2, Skipped = 3 };
    struct Review {
        int status = Unseen;
        QStringList accepted;
        QStringList rejected;
    };
    QHash<QString, Review> reviews(const QStringList &paths) const;
    void putReview(const QString &path, const Review &review);

    // A picture moved: its vectors follow it, its review is over.
    void moved(const QString &from, const QString &to, qint64 size, qint64 mtime);
    // A picture copied: the copy gets the original's vectors and WD14's tags.
    void copied(const QString &from, const QString &to, qint64 size, qint64 mtime);

    enum : int { Copied = 4 };   // a Status: copied into B.LAIR_QT's folder, the original kept

    void begin();
    void commit();

private:
    QString m_connection;
    bool m_open = false;
    QString m_error;
};
