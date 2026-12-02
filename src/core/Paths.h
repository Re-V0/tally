// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>

namespace Paths {

// B.LAIR_QT's library database: this system's, else B.LAIR_QT's Flatpak's -
// the first that exists. Empty when there is none.
QString blairqtLibrary();

// B.LAIR_QT's theme file and settings, next to whichever library is found
// (or where B.LAIR_QT keeps them on this system).
QString blairqtTheme();
QString blairqtSettings();
// B.LAIR_QT's download folder (its library's root), from its settings; empty
// when it has none.
QString blairqtDownloadDir();

// TALLY's cache database (vectors, review progress).
QString cacheDatabase();

// The CLIP model file: $XDG_DATA_HOME/tally/models, then the system's data
// folders (/usr/share/tally/models). Empty when it is nowhere.
QString clipModel();

// Where clipModel() looks first, for telling the user where to put it.
QString clipModelHome();

inline constexpr const char *kClipModelFile = "clip-vit-b32-visual.onnx";

} // namespace Paths
