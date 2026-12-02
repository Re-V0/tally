// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "Sources.h"
#include "TagFilter.h"
#include "Wd14Labels.h"

#include <QByteArray>
#include <QHash>
#include <QPair>
#include <QSet>
#include <QVector>

#include <vector>

// What TALLY has learnt: the tagged pictures of the library with their CLIP
// vectors. A picture's tags are guessed from its nearest neighbours there.
class TagModel
{
public:
    struct Params {
        int neighbours = 10;     // how many of the nearest pictures vote
        float sharpness = 20.f;  // how much more a nearer one counts
        int most = 30;           // at most this many tags per picture
        float keep = 0.1f;       // tags below this share are not returned at all
    };

    struct Suggestion {
        QString tag;
        float confidence = 0;    // the higher of the two below
        QVector<int> support;    // the library's neighbours that have it
        float fromLibrary = 0;   // the share of the (weighted) neighbours that have it
        float fromWd14 = 0;      // WD14's probability, when the add-on is on
    };

    struct Guess {
        QVector<Suggestion> tags;   // most confident first
        QVector<int> neighbours;    // nearest first
        QVector<float> similarity;  // of each neighbour, cosine
        int duplicateOf = -1;       // a library picture with the same bytes
    };

    // A guess for a picture whose tags are known, without itself: to see
    // how good the guesses are.
    struct Trial {
        QSet<QString> truth;
        QVector<Suggestion> guess;
    };

    struct Quality {
        int pictures = 0;
        double precision = 0;    // of the tags guessed, the share that is right
        double recall = 0;       // of the real tags, the share guessed
        double perPicture = 0;   // tags guessed per picture
    };

    TagModel() = default;
    // vectors: pictures.size() rows of dim floats, L2-normalised.
    TagModel(QVector<TaggedPicture> pictures, std::vector<float> vectors, int dim,
             QVector<QByteArray> md5, const TagFilter &filter = TagFilter());

    void setParams(const Params &params) { m_params = params; }
    const Params &params() const { return m_params; }

    int size() const { return int(m_pictures.size()); }
    const float *vector(int i) const { return m_vectors.data() + size_t(i) * size_t(m_dim); }
    const TagFilter &filter() const { return m_filter; }
    int dim() const { return m_dim; }
    const TaggedPicture &picture(int i) const { return m_pictures[i]; }
    const QStringList &usableTags(int i) const { return m_usable[i]; }
    int indexOf(const QString &path) const { return m_byPath.value(path, -1); }

    // Every usable tag with the number of pictures carrying it, most used first.
    const QVector<QPair<QString, int>> &vocabulary() const { return m_vocabulary; }

    // exclude: a picture of the library not to learn from (the query itself).
    // Without params, those of setParams().
    Guess guess(const float *query, const QByteArray &md5 = {}, int exclude = -1) const;
    Guess guess(const float *query, const QByteArray &md5, int exclude, const Params &params) const;

    // Guesses for up to `sample` tagged pictures, each without itself.
    QVector<Trial> trials(int sample = 200, quint32 seed = 1) const;
    static Quality quality(const QVector<Trial> &trials, float threshold);

    // The library's guesses and WD14's together: a tag both give is at the
    // higher of its two confidences. WD14's characters count only from
    // characterThreshold (they are names: a near miss is a wrong one); tags
    // the filter refuses are dropped. A duplicate keeps the library's tags.
    static QVector<Suggestion> mix(const Guess &library, const QVector<Wd14Tag> &wd14, const TagFilter &filter,
                                   float characterThreshold);

private:
    QVector<TaggedPicture> m_pictures;
    QVector<QStringList> m_usable;
    std::vector<float> m_vectors;
    int m_dim = 0;
    QHash<QByteArray, int> m_byMd5;
    QHash<QString, int> m_byPath;
    QVector<QPair<QString, int>> m_vocabulary;
    Params m_params;
    TagFilter m_filter;
};
