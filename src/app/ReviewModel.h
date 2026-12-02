// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include "TagModel.h"
#include "TallyDb.h"

#include <QAbstractListModel>
#include <QPixmap>
#include <QSet>
#include <QStyledItemDelegate>

#include <memory>
#include <vector>

// The pictures of the folder under review, with what TALLY guessed for each
// and what the user made of it.
class ReviewModel : public QAbstractListModel
{
    Q_OBJECT
public:
    struct Item {
        QString path;
        QPixmap thumb;
        QByteArray md5;
        std::vector<float> vector;
        QString error;
        TagModel::Guess guess;          // from the library alone
        QVector<Wd14Tag> wd14;          // from WD14 (the add-on)
        QVector<TagModel::Suggestion> tags;   // both together: what is shown
        int inLibrary = -1;          // this very file is a picture of the library
        int status = TallyDb::Unseen;
        bool started = false;        // accepted/rejected are set (the sure tags ticked)
        bool touched = false;        // ...and the user changed them
        QSet<QString> accepted;
        QSet<QString> rejected;
    };

    enum Roles { StatusRole = Qt::UserRole + 1, AcceptedCountRole };

    explicit ReviewModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;

    void clear();
    void append(QVector<Item> items);
    Item &item(int row) { return m_items[row]; }
    const Item &item(int row) const { return m_items[row]; }
    int size() const { return int(m_items.size()); }
    void changed(int row);
    void remove(int row);
    int rowOf(const QString &path) const { return m_rows.value(path, -1); }
    // WD14's tags arriving after the picture: a picture the user has not
    // touched gets the newly sure ones ticked.
    void setWd14(int row, QVector<Wd14Tag> tags, float confident);

    // Guesses for every picture from this model (none without one).
    void setTagModel(std::shared_ptr<const TagModel> model);
    void guess(Item &item) const;
    const TagModel *tagModel() const { return m_model.get(); }
    // From what share WD14's character tags count (they are names).
    void setCharacterThreshold(float threshold);
    float characterThreshold() const { return m_characterThreshold; }
    // The add-on turned off: WD14's tags are dropped from every picture.
    void dropWd14();

    // Accepts the confident guesses of a picture not looked at yet.
    void start(Item &item, float confident) const;

private:
    QVector<Item> m_items;
    void reindex();

    std::shared_ptr<const TagModel> m_model;
    float m_characterThreshold = 0.85f;
    QHash<QString, int> m_rows;
};

// A thumbnail with its name and a stripe saying how far its review got.
class ReviewDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
