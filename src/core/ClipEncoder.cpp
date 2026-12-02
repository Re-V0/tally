// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "ClipEncoder.h"

#include "Preprocess.h"

#include <onnxruntime_cxx_api.h>

#include <array>
#include <cmath>
#include <stdexcept>

struct ClipEncoder::Impl {
    Ort::Env env{ORT_LOGGING_LEVEL_WARNING, "tally"};
    Ort::SessionOptions options;
    std::unique_ptr<Ort::Session> session;
};

ClipEncoder::ClipEncoder(const QString &modelPath)
    : d(std::make_unique<Impl>())
{
    try {
        d->options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
#ifdef _WIN32
        const std::wstring path = modelPath.toStdWString();
#else
        const std::string path = modelPath.toStdString();
#endif
        d->session = std::make_unique<Ort::Session>(d->env, path.c_str(), d->options);
    } catch (const Ort::Exception &e) {
        throw std::runtime_error(e.what());
    }
}

ClipEncoder::~ClipEncoder() = default;

std::vector<float> ClipEncoder::encode(const std::vector<float> &pixels, int n)
{
    constexpr int side = Preprocess::kInput;
    if (n <= 0 || pixels.size() != size_t(n) * 3 * side * side)
        return {};
    const std::array<int64_t, 4> shape{n, 3, side, side};
    Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::Value input = Ort::Value::CreateTensor<float>(memory, const_cast<float *>(pixels.data()), pixels.size(),
                                                      shape.data(), shape.size());
    const char *inputs[] = {"pixels"};
    const char *outputs[] = {"embedding"};
    std::vector<Ort::Value> result;
    try {
        result = d->session->Run(Ort::RunOptions{nullptr}, inputs, &input, 1, outputs, 1);
    } catch (const Ort::Exception &e) {
        throw std::runtime_error(e.what());
    }
    const float *data = result.front().GetTensorData<float>();
    std::vector<float> out(data, data + size_t(n) * kDim);
    for (int i = 0; i < n; ++i) {
        float *row = out.data() + size_t(i) * kDim;
        float norm = 0;
        for (int j = 0; j < kDim; ++j)
            norm += row[j] * row[j];
        norm = std::max(std::sqrt(norm), 1e-12f);
        for (int j = 0; j < kDim; ++j)
            row[j] /= norm;
    }
    return out;
}
