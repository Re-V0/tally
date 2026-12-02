// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Wd14Tagger.h"

#include <onnxruntime_cxx_api.h>

#include <algorithm>
#include <array>
#include <stdexcept>

struct Wd14Tagger::Impl {
    Ort::Env env{ORT_LOGGING_LEVEL_WARNING, "tally-wd14"};
    Ort::SessionOptions options;
    std::unique_ptr<Ort::Session> session;
    std::string input;
    std::string output;
    int side = 448;
    Wd14Labels labels;
};

Wd14Tagger::Wd14Tagger(const QString &modelPath, const QString &labelsPath)
    : d(std::make_unique<Impl>())
{
    QString error;
    if (!d->labels.load(labelsPath, &error))
        throw std::runtime_error(QStringLiteral("%1: %2").arg(labelsPath, error).toStdString());
    try {
        d->options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
#ifdef _WIN32
        const std::wstring path = modelPath.toStdWString();
#else
        const std::string path = modelPath.toStdString();
#endif
        d->session = std::make_unique<Ort::Session>(d->env, path.c_str(), d->options);
        Ort::AllocatorWithDefaultOptions allocator;
        d->input = d->session->GetInputNameAllocated(0, allocator).get();
        d->output = d->session->GetOutputNameAllocated(0, allocator).get();
        // [batch, side, side, 3]
        const auto in = d->session->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        if (in.size() != 4 || in[1] <= 0 || in[1] != in[2] || in[3] != 3)
            throw std::runtime_error("the model does not take [n, side, side, 3] pictures");
        d->side = int(in[1]);
        const auto out = d->session->GetOutputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        if (out.size() != 2 || out[1] != d->labels.size())
            throw std::runtime_error("the model's outputs do not match its labels");
    } catch (const Ort::Exception &e) {
        throw std::runtime_error(e.what());
    }
}

Wd14Tagger::~Wd14Tagger() = default;

int Wd14Tagger::side() const
{
    return d->side;
}

QVector<QVector<Wd14Tag>> Wd14Tagger::tag(const std::vector<float> &pixels, int n, float floor)
{
    const size_t each = size_t(d->side) * size_t(d->side) * 3;
    if (n <= 0 || pixels.size() != size_t(n) * each)
        return {};
    const std::array<int64_t, 4> shape{n, d->side, d->side, 3};
    Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::Value input = Ort::Value::CreateTensor<float>(memory, const_cast<float *>(pixels.data()), pixels.size(),
                                                      shape.data(), shape.size());
    const char *inputs[] = {d->input.c_str()};
    const char *outputs[] = {d->output.c_str()};
    std::vector<Ort::Value> result;
    try {
        result = d->session->Run(Ort::RunOptions{nullptr}, inputs, &input, 1, outputs, 1);
    } catch (const Ort::Exception &e) {
        throw std::runtime_error(e.what());
    }
    const float *probabilities = result.front().GetTensorData<float>();
    const int count = d->labels.size();
    QVector<QVector<Wd14Tag>> out(n);
    for (int i = 0; i < n; ++i) {
        const float *row = probabilities + size_t(i) * size_t(count);
        for (int j = 0; j < count; ++j) {
            const int category = d->labels.categories[j];
            if (row[j] < floor || (category != Wd14Labels::General && category != Wd14Labels::Character))
                continue;
            out[i].append({d->labels.names[j], row[j], category == Wd14Labels::Character});
        }
        std::sort(out[i].begin(), out[i].end(),
                  [](const Wd14Tag &a, const Wd14Tag &b) { return a.probability > b.probability; });
    }
    return out;
}
