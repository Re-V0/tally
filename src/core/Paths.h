// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>
#include <QVariant>

namespace Paths {

// B.LAIR_QT's library database: this system's, else B.LAIR_QT's Flatpak's -
// the first that exists. Empty when there is none.
QString blairqtLibrary();

// B.LAIR_QT's theme file and settings, next to whichever library is found
// (or where B.LAIR_QT keeps them on this system). On Windows its settings
// are a registry key, as QSettings keeps them there.
QString blairqtTheme();
QString blairqtSettings();
// One of B.LAIR_QT's settings ("downloadDir", "language"...).
QVariant blairqtSetting(const QString &key);
// B.LAIR_QT's download folder (its library's root), from its settings, else
// B.LAIR_QT's default (~/Pictures/blairqt); empty without B.LAIR_QT.
QString blairqtDownloadDir();

// The library TALLY learns from and adds to: the one chosen in the settings
// while that file is there, else blairqtLibrary().
QString blairqtLibraryInUse();

// Paths as the system compares them: without regard to case on Windows.
inline Qt::CaseSensitivity pathCase()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}
// `path` lies inside `folder` (both absolute, with "/").
bool isInside(const QString &path, const QString &folder);
bool samePath(const QString &a, const QString &b);

// TALLY's cache database (vectors, review progress).
QString cacheDatabase();

// The CLIP model file: $XDG_DATA_HOME/tally/models, then the system's data
// folders (/usr/share/tally/models). Empty when it is nowhere.
QString clipModel();

// Where clipModel() looks first, for telling the user where to put it.
QString clipModelHome();

// The WD14 add-on's files, found like the CLIP model; empty when missing.
QString wd14Model();
QString wd14Labels();
inline constexpr const char *kWd14ModelFile = "wd-vit-tagger-v3.onnx";
inline constexpr const char *kWd14LabelsFile = "wd-vit-tagger-v3.csv";

inline constexpr const char *kClipModelFile = "clip-vit-b32-visual.onnx";

} // namespace Paths
