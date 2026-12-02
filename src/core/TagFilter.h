// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>

// Tags about the file or the post rather than what is in the picture
// (highres, *_commentary, translated...): never suggested, since nothing
// in a picture's look says them.
class TagFilter
{
public:
    // Patterns as in QRegularExpression, each matched against a whole tag.
    static QStringList defaultPatterns();

    explicit TagFilter(const QStringList &patterns = defaultPatterns());

    bool usable(const QString &tag) const;
    QStringList patterns() const { return m_patterns; }

private:
    QStringList m_patterns;
    QRegularExpression m_meta;
};
