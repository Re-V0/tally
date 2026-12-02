// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>
#include <QStringList>

// Moves a picture into another folder (B.LAIR_QT's, as a rule) together
// with its tags file. B.LAIR_QT's import indexes a file inside its own
// folder where it lies, so the picture ends up there once, with its tags.
namespace Mover {

enum class Mode {
    Move,   // the original leaves its folder
    Copy,   // the original stays where it is, its tags file too
};

struct Result {
    bool ok = false;         // the picture and its tags are in the folder
    QString newPath;
    bool originalLeft = false;   // copied, but the original could not go to the trash
    QString error;
};

// "name.png" if free, else "name (2).png", "name (3).png"... (as B.LAIR_QT
// names an import). A name whose tags file is there already is not free.
QString freeName(const QString &folder, const QString &fileName);

// Moves `path` into `folder`: renamed where the folder is on the same
// filesystem; otherwise copied, checked byte for byte (MD5), and the
// original put in the trash. The tags file next to the moved picture holds
// the original's tags and then `tags`. When the folder holds the very same
// file under the same name, the tags go to that one and the original to the
// trash. On failure nothing is left half done.
// With Mode::Copy the picture is copied and checked, and the original and
// its tags file stay as they are.
Result move(const QString &path, const QString &folder, const QStringList &tags, Mode mode = Mode::Move);

// How an original goes to the trash (QFile::moveToTrash). The tests put
// their own here, so as not to fill the user's trash.
void setTrash(bool (*trash)(const QString &path));

} // namespace Mover
