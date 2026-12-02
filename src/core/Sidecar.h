// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>
#include <QStringList>

// B.LAIR_QT's tags file: a hidden ".<file name>.txt" next to the picture,
// tags separated by spaces, UTF-8 (B.LAIR_QT's DownloadManager::sidecarPathFor
// and writeSidecar). Its local import reads it; TALLY writes it.
namespace Sidecar {

QString pathFor(const QString &imagePath);

// The tags of the picture's tags file; none when there is no file.
QStringList read(const QString &imagePath);

struct WriteResult {
    bool ok = false;
    bool existed = false;   // there was a tags file before
    int added = 0;          // tags that were not in it
    QString error;
};

// Adds tags to the picture's tags file: what is there stays, in its
// order, and the new tags follow without repeats. Written atomically.
WriteResult merge(const QString &imagePath, const QStringList &tags);

} // namespace Sidecar
