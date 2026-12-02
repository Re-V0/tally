// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// Where TALLY learns tags from: pictures that have them.
struct TaggedPicture {
    QString path;        // canonical
    QString source;      // B.LAIR_QT's source ("Danbooru", "Local"...), or "folder"
    QStringList tags;
};

namespace Sources {

// Whether a file is a picture TALLY can read (by its name).
bool isPicture(const QString &path);

// A tag with HTML entities undone: some sites hand tags out escaped
// ("baldur&#039;s_gate"), and B.LAIR_QT keeps some of them that way.
QString unescapeTag(const QString &tag);
// Unescaped, without repeats or empty ones, in order.
QStringList cleanTags(const QStringList &tags);

// Every picture of a folder and its subfolders, canonical paths, sorted.
// Hidden files (tags files among them) are left out.
QStringList picturesIn(const QString &folder);

// The pictures of B.LAIR_QT's library that still exist and have tags. The
// database is opened read-only; it is never written. *error says why it
// could not be read.
QVector<TaggedPicture> fromBlairqt(const QString &database, QString *error = nullptr);

// The pictures of a folder that have a tags file with any tags.
QVector<TaggedPicture> fromFolder(const QString &folder);

// One list without repeats: the first source to name a file wins.
QVector<TaggedPicture> combine(const QVector<QVector<TaggedPicture>> &lists);

} // namespace Sources
