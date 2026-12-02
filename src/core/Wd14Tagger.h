// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "Wd14Labels.h"

#include <QString>

#include <memory>
#include <vector>

// SmilingWolf's WD14 tagger (wd-vit-tagger-v3, Apache-2.0), run by ONNX
// Runtime: Danbooru's tags for a picture, with no library needed. TALLY's
// optional add-on.
class Wd14Tagger
{
public:
    static constexpr const char *kModelName = "wd-vit-tagger-v3";

    // Throws std::runtime_error when the model or its labels cannot be loaded.
    Wd14Tagger(const QString &modelPath, const QString &labelsPath);
    ~Wd14Tagger();

    // The side of the square the model takes (448).
    int side() const;

    // n pictures, each Preprocess::toWd14(side()), one after another. For each,
    // its general and character tags of at least `floor`; ratings are left out.
    QVector<QVector<Wd14Tag>> tag(const std::vector<float> &pixels, int n, float floor = 0.1f);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
