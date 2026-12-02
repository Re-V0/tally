// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "TagFilter.h"

QStringList TagFilter::defaultPatterns()
{
    return {
        QStringLiteral("highres"), QStringLiteral("absurdres"), QStringLiteral("incredibly_absurdres"),
        QStringLiteral("lowres"), QStringLiteral("tagme"), QStringLiteral("md5_mismatch"),
        QStringLiteral("translated"), QStringLiteral("revision"), QStringLiteral("duplicate"),
        QStringLiteral("jpeg_artifacts"), QStringLiteral("artist_name"), QStringLiteral("signature"),
        QStringLiteral("watermark"), QStringLiteral("web_address"), QStringLiteral("dated"),
        QStringLiteral("commentary"), QStringLiteral("official_art"), QStringLiteral("bad_.*"),
        QStringLiteral(".*_commentary"), QStringLiteral(".*_request"), QStringLiteral("check_.*"),
        QStringLiteral(".*_id"), QStringLiteral("rating:.*"), QStringLiteral("commission"),
        QStringLiteral("commissioner_upload"), QStringLiteral("paid_reward.*"), QStringLiteral("patreon_reward"),
    };
}

TagFilter::TagFilter(const QStringList &patterns)
    : m_patterns(patterns)
{
    QStringList valid;
    for (const QString &p : patterns) {
        if (!p.trimmed().isEmpty() && QRegularExpression(p).isValid())
            valid.append(QStringLiteral("(?:%1)").arg(p.trimmed()));
    }
    m_meta = QRegularExpression(valid.isEmpty() ? QStringLiteral("(?!)")
                                                : QStringLiteral("^(?:%1)$").arg(valid.join(QLatin1Char('|'))),
                                QRegularExpression::CaseInsensitiveOption);
}

bool TagFilter::usable(const QString &tag) const
{
    return !tag.isEmpty() && !m_meta.match(tag).hasMatch();
}
