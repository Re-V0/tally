// Copyright (c) 2026 re-v0
// Portions: Copyright (c) 2021 OpenAI (MIT, see LICENSES/MIT-OpenAI-CLIP.txt)
// SPDX-License-Identifier: MPL-2.0 AND MIT
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Preprocess.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QFile>
#include <QImageReader>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace Preprocess {

namespace {

// CLIP's normalisation (clip.py's _transform).
constexpr float kMean[3] = {0.48145466f, 0.4578275f, 0.40821073f};
constexpr float kStd[3] = {0.26862954f, 0.26130258f, 0.27577711f};

} // namespace

std::vector<float> toTensor(const QImage &image)
{
    const QImage rgb = image.convertToFormat(QImage::Format_RGB888);
    const int w = rgb.width();
    const int h = rgb.height();
    if (w <= 0 || h <= 0)
        return {};
    // As torchvision's Resize(224) computes it: the longer side truncated.
    const QSize size = w <= h ? QSize(kInput, std::max(kInput, int(double(kInput) * h / w)))
                              : QSize(std::max(kInput, int(double(kInput) * w / h)), kInput);
    const QImage scaled = rgb.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const int left = int(std::round((size.width() - kInput) / 2.0));
    const int top = int(std::round((size.height() - kInput) / 2.0));
    std::vector<float> out(3 * kInput * kInput);
    const int plane = kInput * kInput;
    for (int y = 0; y < kInput; ++y) {
        const uchar *row = scaled.constScanLine(top + y) + 3 * left;
        for (int x = 0; x < kInput; ++x) {
            for (int c = 0; c < 3; ++c)
                out[c * plane + y * kInput + x] = (row[3 * x + c] / 255.0f - kMean[c]) / kStd[c];
        }
    }
    return out;
}

std::vector<float> toWd14(const QImage &image, int side)
{
    if (image.isNull() || side <= 0)
        return {};
    const int w = image.width();
    const int h = image.height();
    const int square = std::max(w, h);
    QImage canvas(square, square, QImage::Format_RGB32);
    canvas.fill(Qt::white);
    {
        QPainter p(&canvas);
        p.drawImage((square - w) / 2, (square - h) / 2, image);
    }
    if (square != side)
        canvas = canvas.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    std::vector<float> out(size_t(side) * size_t(side) * 3);
    for (int y = 0; y < side; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(canvas.constScanLine(y));
        float *o = out.data() + size_t(y) * size_t(side) * 3;
        for (int x = 0; x < side; ++x) {
            o[3 * x + 0] = float(qBlue(row[x]));
            o[3 * x + 1] = float(qGreen(row[x]));
            o[3 * x + 2] = float(qRed(row[x]));
        }
    }
    return out;
}

std::vector<float> loadWd14(const QString &path, int side)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize full = reader.size();
    if (full.isValid() && std::max(full.width(), full.height()) > 2 * side) {
        const double factor = double(2 * side) / std::max(full.width(), full.height());
        reader.setScaledSize(QSize(std::max(1, int(full.width() * factor)), std::max(1, int(full.height() * factor))));
    }
    return toWd14(reader.read(), side);
}

QByteArray md5Of(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Md5);
    if (!hash.addData(&file))
        return {};
    return hash.result().toHex();
}

QImage thumbnail(const QString &path, int side)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize full = reader.size();
    if (full.isValid() && std::max(full.width(), full.height()) > 2 * side) {
        const double factor = double(2 * side) / std::max(full.width(), full.height());
        reader.setScaledSize(QSize(std::max(1, int(full.width() * factor)), std::max(1, int(full.height() * factor))));
    }
    const QImage image = reader.read();
    if (image.isNull())
        return {};
    return image.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

Loaded load(const QString &path, bool wantThumb)
{
    Loaded out;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        out.error = file.errorString();
        return out;
    }
    QByteArray bytes = file.readAll();
    file.close();
    out.md5 = QCryptographicHash::hash(bytes, QCryptographicHash::Md5).toHex();

    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    // Big pictures are decoded small (JPEG does it cheaply), still twice
    // what CLIP needs so the smooth scaling has something to work with.
    const QSize full = reader.size();
    const int wanted = 2 * kInput;
    if (full.isValid() && std::min(full.width(), full.height()) > 2 * wanted) {
        const double factor = double(wanted) / std::min(full.width(), full.height());
        reader.setScaledSize(QSize(std::max(1, int(full.width() * factor)), std::max(1, int(full.height() * factor))));
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        out.error = reader.errorString();
        return out;
    }
    out.pixels = toTensor(image);
    if (out.pixels.empty()) {
        out.error = QStringLiteral("empty picture");
        return out;
    }
    if (wantThumb)
        out.thumb = image.scaled(kThumb, kThumb, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    out.ok = true;
    return out;
}

} // namespace Preprocess
