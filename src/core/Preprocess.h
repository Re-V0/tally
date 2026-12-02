// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>

#include <vector>

// A picture as CLIP takes it, from one read of the file.
namespace Preprocess {

inline constexpr int kInput = 224;
inline constexpr int kThumb = 200;

struct Loaded {
    bool ok = false;
    QString error;
    QByteArray md5;              // hex, of the file's bytes: B.LAIR_QT's id for a local import
    std::vector<float> pixels;   // [3, 224, 224], CLIP-normalised
    QImage thumb;                // longer side kThumb, when asked for
};

// Reads the file (the first frame of an animation, turned as its EXIF says).
Loaded load(const QString &path, bool wantThumb);

// CLIP's preprocessing: the shorter side scaled to 224, the middle 224x224
// cut out, RGB normalised by CLIP's mean and deviation, channels first.
std::vector<float> toTensor(const QImage &image);

// WD14's preprocessing (SmilingWolf's wd-tagger demo): transparency over
// white, padded to a square with white, scaled to side x side, BGR, values
// 0-255, channels last.
std::vector<float> toWd14(const QImage &image, int side);
// The file read for WD14: empty when it cannot be read.
std::vector<float> loadWd14(const QString &path, int side);

QByteArray md5Of(const QString &path);

// Only a thumbnail (longer side `side`), decoded as small as the format allows.
QImage thumbnail(const QString &path, int side = kThumb);

} // namespace Preprocess
