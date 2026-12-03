// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "TagModel.h"

#include <QRandomGenerator>

#include <algorithm>
#include <cmath>
#include <numeric>

TagModel::TagModel(QVector<TaggedPicture> pictures, std::vector<float> vectors, int dim,
                   QVector<QByteArray> md5, const TagFilter &filter)
    : m_pictures(std::move(pictures))
    , m_vectors(std::move(vectors))
    , m_dim(dim)
    , m_filter(filter)
{
    Q_ASSERT(size_t(m_pictures.size()) * size_t(dim) == m_vectors.size());
    QHash<QString, int> counts;
    m_usable.reserve(m_pictures.size());
    for (int i = 0; i < m_pictures.size(); ++i) {
        QStringList usable;
        QSet<QString> seen;
        for (const QString &tag : m_pictures[i].tags) {
            if (filter.usable(tag) && !seen.contains(tag)) {
                seen.insert(tag);
                usable.append(tag);
                ++counts[tag];
            }
        }
        m_usable.append(usable);
        m_byPath.insert(m_pictures[i].path, i);
        if (i < md5.size() && !md5[i].isEmpty())
            m_byMd5.insert(md5[i], i);
    }
    for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        m_vocabulary.append({it.key(), it.value()});
    std::sort(m_vocabulary.begin(), m_vocabulary.end(), [](const auto &a, const auto &b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
}

TagModel::Guess TagModel::guess(const float *query, const QByteArray &md5, int exclude) const
{
    return guess(query, md5, exclude, m_params);
}

TagModel::Guess TagModel::guess(const float *query, const QByteArray &md5, int exclude, const Params &params) const
{
    Guess out;
    const int n = size();
    if (n == 0 || (n == 1 && exclude == 0))
        return out;

    // Cosine similarity to every picture: the vectors are unit length.
    std::vector<float> similarity(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const float *row = m_vectors.data() + size_t(i) * size_t(m_dim);
        float dot = 0;
        for (int d = 0; d < m_dim; ++d)
            dot += row[d] * query[d];
        similarity[size_t(i)] = dot;
    }
    std::vector<int> order(static_cast<size_t>(n));
    std::iota(order.begin(), order.end(), 0);
    if (exclude >= 0 && exclude < n)
        order.erase(order.begin() + exclude);
    const int k = std::min<int>(params.neighbours, int(order.size()));
    if (k <= 0)
        return out;
    std::partial_sort(order.begin(), order.begin() + k, order.end(),
                      [&](int a, int b) { return similarity[size_t(a)] > similarity[size_t(b)]; });
    order.resize(size_t(k));

    const float best = similarity[size_t(order.front())];
    std::vector<float> weights(static_cast<size_t>(k));
    float total = 0;
    for (int j = 0; j < k; ++j) {
        weights[size_t(j)] = std::exp(params.sharpness * (similarity[size_t(order[size_t(j)])] - best));
        total += weights[size_t(j)];
    }
    for (float &w : weights)
        w /= total;

    for (int j = 0; j < k; ++j) {
        out.neighbours.append(order[size_t(j)]);
        out.similarity.append(similarity[size_t(order[size_t(j)])]);
    }

    const int dupe = md5.isEmpty() ? -1 : m_byMd5.value(md5, -1);
    if (dupe >= 0 && dupe != exclude) {
        // The same file: its tags are the answer.
        out.duplicateOf = dupe;
        for (const QString &tag : m_usable[dupe])
            out.tags.append({tag, 1.0f, {dupe}, 1.0f, 0});
        return out;
    }

    QHash<QString, Suggestion> score;
    for (int j = 0; j < k; ++j) {
        const int i = order[size_t(j)];
        for (const QString &tag : m_usable[i]) {
            Suggestion &s = score[tag];
            s.tag = tag;
            s.confidence += weights[size_t(j)];
            s.fromLibrary = s.confidence;
            s.support.append(i);
        }
    }
    for (auto it = score.begin(); it != score.end(); ++it) {
        if (it->confidence >= params.keep)
            out.tags.append(*it);
    }
    std::sort(out.tags.begin(), out.tags.end(), [](const Suggestion &a, const Suggestion &b) {
        return a.confidence != b.confidence ? a.confidence > b.confidence : a.tag < b.tag;
    });
    if (out.tags.size() > params.most)
        out.tags.resize(params.most);
    return out;
}

QVector<TagModel::Trial> TagModel::trials(int sample, quint32 seed) const
{
    QVector<int> rows;
    for (int i = 0; i < size(); ++i) {
        if (!m_usable[i].isEmpty())
            rows.append(i);
    }
    QVector<Trial> out;
    if (rows.size() < 5)
        return out;
    QRandomGenerator rng(seed);
    for (int i = rows.size() - 1; i > 0; --i)
        std::swap(rows[i], rows[int(rng.bounded(quint32(i + 1)))]);
    if (rows.size() > sample)
        rows.resize(sample);
    for (int i : rows) {
        Trial t;
        t.truth = QSet<QString>(m_usable[i].begin(), m_usable[i].end());
        // Without its md5: a copy of itself elsewhere would give it away.
        t.guess = guess(m_vectors.data() + size_t(i) * size_t(m_dim), {}, i).tags;
        out.append(t);
    }
    return out;
}

TagModel::Quality TagModel::quality(const QVector<Trial> &trials, float threshold)
{
    Quality q;
    long right = 0, guessed = 0, real = 0;
    for (const Trial &t : trials) {
        for (const Suggestion &s : t.guess) {
            if (s.confidence >= threshold) {
                ++guessed;
                if (t.truth.contains(s.tag))
                    ++right;
            }
        }
        real += t.truth.size();
    }
    q.pictures = int(trials.size());
    q.precision = guessed ? double(right) / guessed : 0;
    q.recall = real ? double(right) / real : 0;
    q.perPicture = trials.isEmpty() ? 0 : double(guessed) / trials.size();
    return q;
}

QVector<TagModel::Suggestion> TagModel::mix(const Guess &library, const QVector<Wd14Tag> &wd14, const TagFilter &filter,
                                            float characterThreshold)
{
    QVector<Suggestion> out = library.tags;
    if (library.duplicateOf >= 0)
        return out;
    QHash<QString, int> at;
    for (int i = 0; i < out.size(); ++i)
        at.insert(out[i].tag, i);
    for (const Wd14Tag &w : wd14) {
        if (!filter.usable(w.tag) || (w.character && w.probability < characterThreshold))
            continue;
        const int i = at.value(w.tag, -1);
        if (i >= 0) {
            out[i].fromWd14 = w.probability;
            out[i].confidence = std::max(out[i].fromLibrary, w.probability);
        } else {
            Suggestion s;
            s.tag = w.tag;
            s.confidence = w.probability;
            s.fromWd14 = w.probability;
            at.insert(s.tag, int(out.size()));
            out.append(s);
        }
    }
    std::sort(out.begin(), out.end(), [](const Suggestion &a, const Suggestion &b) {
        return a.confidence != b.confidence ? a.confidence > b.confidence : a.tag < b.tag;
    });
    return out;
}
