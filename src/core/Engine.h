// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "TagModel.h"

#include <QImage>
#include <QObject>
#include <QStringList>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class ClipEncoder;
class TallyDb;

// The slow work, on a thread of its own: reading pictures, running CLIP,
// learning. Every call is a queued slot; results come back as signals.
class Engine : public QObject
{
    Q_OBJECT
public:
    struct LearnOptions {
        bool useBlairqt = true;
        QString blairqtDatabase;
        QStringList folders;
        QStringList metaPatterns;
        int neighbours = 10;
    };

    struct LearnReport {
        int fromBlairqt = 0;
        int fromFolders = 0;
        int pictures = 0;        // learnt from, without repeats
        int computed = 0;        // vectors made this time (the rest were cached)
        int unreadable = 0;
        QString blairqtError;
    };

    struct Scanned {
        QString path;
        QImage thumb;
        QByteArray md5;
        std::vector<float> vector;   // empty when the picture could not be read
        QString error;
    };

    Engine(QString databasePath, QString modelPath, QObject *parent = nullptr);
    ~Engine() override;

    // Safe from any thread: the work in progress stops at the next picture.
    void cancel() { m_cancel = true; }

public slots:
    void learn(const Engine::LearnOptions &options);
    void scan(const QString &folder);

signals:
    void progress(const QString &what, int done, int total);
    void learnt(std::shared_ptr<const TagModel> model, const QVector<TagModel::Trial> &trials,
                const Engine::LearnReport &report);
    void scanned(const QVector<Engine::Scanned> &batch);
    void scanFinished(const QString &folder, int pictures);
    void failed(const QString &message);

private:
    bool ensureEncoder();
    // Vectors (and md5) for these files, from the cache or made now.
    // Rows of a picture that cannot be read stay empty.
    struct Made {
        std::vector<std::vector<float>> vectors;
        QVector<QByteArray> md5;
        QVector<QImage> thumbs;
        QStringList errors;
        int computed = 0;
    };
    Made vectorsFor(const QStringList &paths, bool wantThumbs, const QString &what,
                    const std::function<void(int from, const Made &)> &chunkDone = {});

    QString m_databasePath;
    QString m_modelPath;
    std::unique_ptr<TallyDb> m_db;
    std::unique_ptr<ClipEncoder> m_encoder;
    std::atomic_bool m_cancel{false};
};

Q_DECLARE_METATYPE(Engine::LearnOptions)
Q_DECLARE_METATYPE(Engine::LearnReport)
Q_DECLARE_METATYPE(Engine::Scanned)
Q_DECLARE_METATYPE(std::shared_ptr<const TagModel>)
