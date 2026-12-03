// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>

// Adds pictures lying in B.LAIR_QT's folder to B.LAIR_QT's library, the way
// its own "Import files..." indexes a file inside its folder: one row in
// `posts` (source "Local", the file's MD5 as its id, its tags) and one row a
// tag in `post_tags`. The only place TALLY writes to that library, and only
// when the user asks for it when moving pictures there.
class BlairqtLibrary
{
public:
    // The schema of B.LAIR_QT's library this follows (its PRAGMA
    // user_version); any other is not written to.
    static constexpr int kSchema = 2;
    // The source B.LAIR_QT gives the files it imports from disk.
    static constexpr const char *kLocalSource = "Local";

    enum class Outcome {
        Added,         // a new entry, with the file's tags
        TagsAdded,     // the file had an entry: its new tags were added to it
        AlreadyThere,  // the file, or the very same bytes as a file from disk, is there already
        Failed,
    };

    explicit BlairqtLibrary(const QString &database);
    ~BlairqtLibrary();
    BlairqtLibrary(const BlairqtLibrary &) = delete;
    BlairqtLibrary &operator=(const BlairqtLibrary &) = delete;

    // Open, and of the schema TALLY knows.
    bool isOpen() const { return m_open; }
    QString error() const { return m_error; }

    // A file inside B.LAIR_QT's download folder `root`, its path written
    // from `root` as B.LAIR_QT has it in its settings (cleaned), whatever
    // symbolic links `file` was reached through: B.LAIR_QT finds a folder's
    // files by that prefix (its folder tree, moving its download folder).
    // `file` itself (cleaned) when it is not inside `root`.
    static QString pathUnder(const QString &root, const QString &file);

    // Indexes the picture at `path` with the tags of its tags file (which
    // the move has just written). *error says why, on Failed.
    Outcome add(const QString &path, QString *error = nullptr);

private:
    QString m_connection;
    bool m_open = false;
    QString m_error;
};
