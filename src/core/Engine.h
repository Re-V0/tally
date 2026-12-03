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
class Wd14Tagger;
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
        bool wd14 = false;       // also run WD14 on a sample, to measure it
    };

    struct LearnReport {
        int fromBlairqt = 0;
        int fromFolders = 0;
        int pictures = 0;        // learnt from, without repeats
        int computed = 0;        // vectors made this time (the rest were cached)
        int unreadable = 0;
        QString blairqtError;
        // WD14's tags of up to 60 tagged pictures of the library (by their
        // index in the model), to measure it against their real tags.
        QVector<QPair<int, QVector<Wd14Tag>>> wd14Samples;
        QString wd14Error;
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
    // Only WD14's part of a scan, for pictures read already: when a scan's
    // WD14 was interrupted by learning. Signals as a scan does.
    void lookWithWd14(const QString &folder, const QStringList &paths);
    // The WD14 add-on: on with these files, or off (empty paths).
    void setWd14(const QString &model, const QString &labels);
    // The CLIP model, downloaded after the start.
    void setClipModel(const QString &model);

signals:
    void progress(const QString &what, int done, int total);
    void learnt(std::shared_ptr<const TagModel> model, const QVector<TagModel::Trial> &trials,
                const Engine::LearnReport &report);
    void scanned(const QVector<Engine::Scanned> &batch);
    // WD14's tags of pictures already scanned, as WD14 gets to them.
    void wd14Ready(const QVector<QPair<QString, QVector<Wd14Tag>>> &tags);
    // Every picture of the folder is read and handed over; WD14 may follow.
    void picturesRead(const QString &folder, int pictures);
    void scanFinished(const QString &folder, int pictures);
    void failed(const QString &message);
    // Something to say that stops nothing (WD14 could not be loaded...).
    void notice(const QString &message);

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

    // WD14's tags of these files, from the cache or found now; *error says why
    // there are none. With `what`, the work shows as progress; with
    // `ready`, the tags are handed over as they come (the cached ones first).
    using Wd14Ready = std::function<void(const QVector<int> &rows, const QVector<QVector<Wd14Tag>> &all)>;
    QVector<QVector<Wd14Tag>> wd14For(const QStringList &paths, QString *error, const QString &what = {},
                                      const Wd14Ready &ready = {});
    bool ensureWd14(QString *error);
    // WD14 on these pictures, handing its tags over as wd14Ready.
    void wd14Pass(const QStringList &paths);

    QString m_databasePath;
    QString m_modelPath;
    std::unique_ptr<TallyDb> m_db;
    std::unique_ptr<ClipEncoder> m_encoder;
    std::atomic_bool m_cancel{false};
    QString m_wd14Model;
    QString m_wd14Labels;
    std::unique_ptr<Wd14Tagger> m_wd14;
};

Q_DECLARE_METATYPE(Engine::LearnOptions)
Q_DECLARE_METATYPE(Engine::LearnReport)
Q_DECLARE_METATYPE(Engine::Scanned)
Q_DECLARE_METATYPE(std::shared_ptr<const TagModel>)
