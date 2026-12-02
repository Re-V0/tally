// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>

#include <memory>
#include <vector>

// The image half of OpenAI's CLIP ViT-B/32, run by ONNX Runtime from the
// file tools/export_clip_onnx.py makes. Turns pictures into 512 numbers
// such that similar-looking pictures get similar numbers.
class ClipEncoder
{
public:
    static constexpr const char *kModelName = "clip-vit-b32";
    static constexpr int kDim = 512;

    // Throws std::runtime_error when the model cannot be loaded.
    explicit ClipEncoder(const QString &modelPath);
    ~ClipEncoder();

    // n pictures, each [3, 224, 224] (Preprocess::toTensor), one after
    // another. Returns n rows of kDim, L2-normalised.
    std::vector<float> encode(const std::vector<float> &pixels, int n);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
