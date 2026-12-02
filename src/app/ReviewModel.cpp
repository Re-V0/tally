// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "ReviewModel.h"

#include "Preprocess.h"

#include <QApplication>
#include <QFileInfo>
#include <QPainter>

ReviewModel::ReviewModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int ReviewModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_items.size());
}

QVariant ReviewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return {};
    const Item &it = m_items[index.row()];
    switch (role) {
    case Qt::DisplayRole:
        return QFileInfo(it.path).fileName();
    case Qt::DecorationRole:
        return it.thumb;
    case Qt::ToolTipRole:
        return it.error.isEmpty() ? it.path : it.path + QStringLiteral("\n") + it.error;
    case StatusRole:
        return it.status;
    case AcceptedCountRole:
        return int(it.accepted.size());
    default:
        return {};
    }
}

void ReviewModel::clear()
{
    beginResetModel();
    m_items.clear();
    m_rows.clear();
    endResetModel();
}

void ReviewModel::append(QVector<Item> items)
{
    if (items.isEmpty())
        return;
    for (Item &it : items)
        guess(it);
    beginInsertRows({}, int(m_items.size()), int(m_items.size() + items.size()) - 1);
    m_items += std::move(items);
    reindex();
    endInsertRows();
}

void ReviewModel::changed(int row)
{
    const QModelIndex i = index(row);
    emit dataChanged(i, i);
}

void ReviewModel::remove(int row)
{
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    reindex();
    endRemoveRows();
}

void ReviewModel::reindex()
{
    m_rows.clear();
    for (int i = 0; i < m_items.size(); ++i)
        m_rows.insert(m_items[i].path, i);
}

void ReviewModel::setWd14(int row, QVector<Wd14Tag> tags, float confident)
{
    Item &it = m_items[row];
    it.wd14 = std::move(tags);
    guess(it);
    if (it.started && !it.touched && it.status == TallyDb::Unseen) {
        for (const TagModel::Suggestion &s : it.tags) {
            if (s.confidence >= confident && !it.rejected.contains(s.tag))
                it.accepted.insert(s.tag);
        }
    }
    changed(row);
}

void ReviewModel::setTagModel(std::shared_ptr<const TagModel> model)
{
    m_model = std::move(model);
    for (Item &it : m_items)
        guess(it);
    if (!m_items.isEmpty())
        emit dataChanged(index(0), index(int(m_items.size()) - 1));
}

void ReviewModel::guess(Item &item) const
{
    item.guess = {};
    item.inLibrary = -1;
    if (m_model && !item.vector.empty() && int(item.vector.size()) == m_model->dim()) {
        item.inLibrary = m_model->indexOf(item.path);
        item.guess = m_model->guess(item.vector.data(), item.md5, item.inLibrary);
    }
    item.tags = TagModel::mix(item.guess, item.wd14, m_model ? m_model->filter() : TagFilter(), m_characterThreshold);
}

void ReviewModel::setCharacterThreshold(float threshold)
{
    m_characterThreshold = threshold;
    for (Item &it : m_items)
        guess(it);
}

void ReviewModel::dropWd14()
{
    for (Item &it : m_items) {
        it.wd14.clear();
        guess(it);
    }
}

void ReviewModel::start(Item &item, float confident) const
{
    if (item.started)
        return;
    item.started = true;
    for (const TagModel::Suggestion &s : item.tags) {
        if (s.confidence >= confident && !item.rejected.contains(s.tag))
            item.accepted.insert(s.tag);
    }
}

void ReviewDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    painter->save();
    const QPalette &pal = opt.palette;
    if (opt.state & QStyle::State_Selected)
        painter->fillRect(opt.rect, pal.highlight());

    const QRect area = opt.rect.adjusted(4, 4, -4, -4);
    const int textHeight = opt.fontMetrics.height() + 2;
    const QRect imageRect(area.left(), area.top(), area.width(), area.height() - textHeight - 6);
    const QPixmap pix = index.data(Qt::DecorationRole).value<QPixmap>();
    if (!pix.isNull()) {
        const QPixmap scaled = pix.size().width() > imageRect.width() || pix.size().height() > imageRect.height()
                                   ? pix.scaled(imageRect.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                   : pix;
        const QPoint at(imageRect.center().x() - scaled.width() / 2 + 1, imageRect.center().y() - scaled.height() / 2 + 1);
        painter->drawPixmap(at, scaled);
    }

    // The stripe: how far the review of this picture got.
    QColor stripe;
    switch (index.data(ReviewModel::StatusRole).toInt()) {
    case TallyDb::Reviewed: stripe = QColor(0x3d, 0xa8, 0x5a); break;
    case TallyDb::Written:  stripe = QColor(0x3a, 0x7b, 0xd5); break;
    case TallyDb::Skipped:  stripe = pal.color(QPalette::Mid); break;
    case TallyDb::Copied:   stripe = QColor(0x9b, 0x59, 0xb6); break;
    default: break;
    }
    if (stripe.isValid())
        painter->fillRect(QRect(area.left(), imageRect.bottom() + 2, area.width(), 4), stripe);

    const QRect textRect(area.left(), area.bottom() - textHeight + 1, area.width(), textHeight);
    painter->setPen(opt.state & QStyle::State_Selected ? pal.color(QPalette::HighlightedText)
                                                        : pal.color(QPalette::Text));
    const int count = index.data(ReviewModel::AcceptedCountRole).toInt();
    const QString name = index.data(Qt::DisplayRole).toString();
    const QString text = count > 0 ? QStringLiteral("%1 · %2").arg(count).arg(name) : name;
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignVCenter,
                      opt.fontMetrics.elidedText(text, Qt::ElideMiddle, textRect.width()));
    painter->restore();
}

QSize ReviewDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
    return QSize(Preprocess::kThumb * 3 / 4 + 8, Preprocess::kThumb * 3 / 4 + option.fontMetrics.height() + 18);
}
