// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Engine.h"

#include "ClipEncoder.h"
#include "Preprocess.h"
#include "Sources.h"
#include "TallyDb.h"

#include <QDateTime>
#include <QFileInfo>
#include <QtConcurrent/QtConcurrentMap>

#include <stdexcept>

namespace {

constexpr int kChunk = 64;   // pictures read at once
constexpr int kBatch = 32;   // pictures CLIP takes at once

} // namespace

Engine::Engine(QString databasePath, QString modelPath, QObject *parent)
    : QObject(parent)
    , m_databasePath(std::move(databasePath))
    , m_modelPath(std::move(modelPath))
{
    qRegisterMetaType<Engine::LearnOptions>();
    qRegisterMetaType<Engine::LearnReport>();
    qRegisterMetaType<Engine::Scanned>();
    qRegisterMetaType<QVector<Engine::Scanned>>();
    qRegisterMetaType<std::shared_ptr<const TagModel>>();
    qRegisterMetaType<QVector<TagModel::Trial>>();
}

Engine::~Engine() = default;

bool Engine::ensureEncoder()
{
    if (!m_db) {
        m_db = std::make_unique<TallyDb>(m_databasePath);
        if (!m_db->isOpen()) {
            emit failed(tr("Cannot open TALLY's database %1: %2").arg(m_databasePath, m_db->error()));
            m_db.reset();
            return false;
        }
    }
    if (m_encoder)
        return true;
    if (m_modelPath.isEmpty()) {
        emit failed(tr("The CLIP model is missing."));
        return false;
    }
    try {
        m_encoder = std::make_unique<ClipEncoder>(m_modelPath);
    } catch (const std::exception &e) {
        emit failed(tr("Cannot load the CLIP model %1: %2").arg(m_modelPath, QString::fromUtf8(e.what())));
        return false;
    }
    return true;
}

Engine::Made Engine::vectorsFor(const QStringList &paths, bool wantThumbs, const QString &what,
                                const std::function<void(int, const Made &)> &chunkDone)
{
    const QString model = QString::fromLatin1(ClipEncoder::kModelName);
    const QHash<QString, TallyDb::Vector> cache = m_db->vectors(model);
    Made all;
    const int n = int(paths.size());
    all.vectors.resize(size_t(n));
    all.md5.resize(n);
    if (wantThumbs)
        all.thumbs.resize(n);

    emit progress(what, 0, n);
    for (int from = 0; from < n && !m_cancel; from += kChunk) {
        const int to = std::min(n, from + kChunk);
        Made chunk;
        chunk.vectors.resize(size_t(to - from));
        chunk.md5.resize(to - from);
        if (wantThumbs)
            chunk.thumbs.resize(to - from);

        struct Job {
            int row;
            QString path;
            qint64 size;
            qint64 mtime;
            bool cached;
        };
        QVector<Job> jobs;
        for (int i = from; i < to; ++i) {
            const QFileInfo fi(paths[i]);
            const qint64 size = fi.size();
            const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
            const auto hit = cache.constFind(paths[i]);
            const bool cached = hit != cache.cend() && hit->size == size && hit->mtime == mtime
                                && int(hit->values.size()) == ClipEncoder::kDim;
            if (cached) {
                chunk.vectors[size_t(i - from)] = hit->values;
                chunk.md5[i - from] = hit->md5;
            }
            jobs.append({i - from, paths[i], size, mtime, cached});
        }

        // Read what is not cached (and thumbnails) on every core at once.
        const QVector<Preprocess::Loaded> loaded = QtConcurrent::blockingMapped(jobs, [wantThumbs](const Job &job) {
            if (job.cached) {
                Preprocess::Loaded l;
                l.ok = true;
                if (wantThumbs)
                    l.thumb = Preprocess::thumbnail(job.path);
                return l;
            }
            return Preprocess::load(job.path, wantThumbs);
        });

        QVector<int> todo;
        for (int j = 0; j < jobs.size(); ++j) {
            if (wantThumbs)
                chunk.thumbs[jobs[j].row] = loaded[j].thumb;
            if (jobs[j].cached)
                continue;
            if (!loaded[j].ok) {
                chunk.errors.append(QStringLiteral("%1: %2").arg(jobs[j].path, loaded[j].error));
                continue;
            }
            chunk.md5[jobs[j].row] = loaded[j].md5;
            todo.append(j);
        }

        m_db->begin();
        for (int b = 0; b < todo.size(); b += kBatch) {
            const int count = std::min<int>(kBatch, int(todo.size()) - b);
            std::vector<float> pixels;
            pixels.reserve(size_t(count) * loaded[todo[b]].pixels.size());
            for (int k = 0; k < count; ++k) {
                const auto &p = loaded[todo[b + k]].pixels;
                pixels.insert(pixels.end(), p.begin(), p.end());
            }
            std::vector<float> rows;
            try {
                rows = m_encoder->encode(pixels, count);
            } catch (const std::exception &e) {
                chunk.errors.append(QString::fromUtf8(e.what()));
                continue;
            }
            for (int k = 0; k < count; ++k) {
                const Job &job = jobs[todo[b + k]];
                TallyDb::Vector v;
                v.size = job.size;
                v.mtime = job.mtime;
                v.md5 = chunk.md5[job.row];
                v.values.assign(rows.begin() + size_t(k) * ClipEncoder::kDim,
                                rows.begin() + size_t(k + 1) * ClipEncoder::kDim);
                m_db->putVector(job.path, model, v);
                chunk.vectors[size_t(job.row)] = std::move(v.values);
                ++chunk.computed;
            }
        }
        m_db->commit();

        for (int i = from; i < to; ++i) {
            all.vectors[size_t(i)] = chunk.vectors[size_t(i - from)];
            all.md5[i] = chunk.md5[i - from];
            if (wantThumbs)
                all.thumbs[i] = chunk.thumbs[i - from];
        }
        all.errors += chunk.errors;
        all.computed += chunk.computed;
        if (chunkDone)
            chunkDone(from, chunk);
        emit progress(what, to, n);
    }
    return all;
}

void Engine::learn(const Engine::LearnOptions &options)
{
    m_cancel = false;
    if (!ensureEncoder())
        return;
    LearnReport report;
    QVector<QVector<TaggedPicture>> lists;
    if (options.useBlairqt && !options.blairqtDatabase.isEmpty()) {
        lists.append(Sources::fromBlairqt(options.blairqtDatabase, &report.blairqtError));
        report.fromBlairqt = int(lists.last().size());
    }
    for (const QString &folder : options.folders) {
        emit progress(tr("Looking through %1").arg(folder), 0, 0);
        lists.append(Sources::fromFolder(folder));
        report.fromFolders += int(lists.last().size());
    }
    const QVector<TaggedPicture> pictures = Sources::combine(lists);
    QStringList paths;
    for (const TaggedPicture &p : pictures)
        paths.append(p.path);

    const Made made = vectorsFor(paths, false, tr("Learning from the library"));
    if (m_cancel) {
        emit failed(tr("Stopped."));
        return;
    }
    QVector<TaggedPicture> kept;
    QVector<QByteArray> md5;
    std::vector<float> flat;
    for (int i = 0; i < pictures.size(); ++i) {
        const auto &v = made.vectors[size_t(i)];
        if (v.empty()) {
            ++report.unreadable;
            continue;
        }
        kept.append(pictures[i]);
        md5.append(made.md5[i]);
        flat.insert(flat.end(), v.begin(), v.end());
    }
    report.pictures = int(kept.size());
    report.computed = made.computed;
    const TagFilter filter = options.metaPatterns.isEmpty() ? TagFilter() : TagFilter(options.metaPatterns);
    TagModel built(kept, std::move(flat), ClipEncoder::kDim, md5, filter);
    TagModel::Params params;
    params.neighbours = options.neighbours;
    built.setParams(params);
    auto model = std::make_shared<const TagModel>(std::move(built));
    emit progress(tr("Measuring the guesses"), 0, 0);
    const QVector<TagModel::Trial> trials = model->trials();
    emit learnt(model, trials, report);
}

void Engine::scan(const QString &folder)
{
    m_cancel = false;
    if (!ensureEncoder())
        return;
    emit progress(tr("Looking through %1").arg(folder), 0, 0);
    const QStringList paths = Sources::picturesIn(folder);
    vectorsFor(paths, true, tr("Reading the pictures"), [&](int from, const Made &chunk) {
        QVector<Scanned> batch;
        for (int i = 0; i < int(chunk.md5.size()); ++i) {
            Scanned s;
            s.path = paths[from + i];
            s.thumb = chunk.thumbs.value(i);
            s.md5 = chunk.md5[i];
            s.vector = chunk.vectors[size_t(i)];
            if (s.vector.empty())
                s.error = tr("Cannot read this picture.");
            batch.append(std::move(s));
        }
        emit scanned(batch);
    });
    emit scanFinished(folder, m_cancel ? -1 : int(paths.size()));
}
