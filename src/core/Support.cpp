// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Support.h"

#include <QSettings>

namespace Support {

namespace {

const QString kStartsKey = QStringLiteral("support/starts");
const QString kAskAtKey = QStringLiteral("support/askAt");
const QString kAskedAtKey = QStringLiteral("support/askedAt");
const QString kNeverKey = QStringLiteral("support/never");
constexpr int kFirstAsk = 50;
constexpr int kAfterLater = 40;
constexpr int kAfterSure = 100;
constexpr int kDaysBetween = 30;

} // namespace

bool countStartAndAsk(const QDateTime &now)
{
    QSettings s;
    const int starts = s.value(kStartsKey, 0).toInt() + 1;
    s.setValue(kStartsKey, starts);
    if (s.value(kNeverKey, false).toBool() || starts < s.value(kAskAtKey, kFirstAsk).toInt())
        return false;
    const QDateTime asked = s.value(kAskedAtKey).toDateTime();
    return !asked.isValid() || asked.addDays(kDaysBetween) <= now;
}

void answer(Answer answer, const QDateTime &now)
{
    QSettings s;
    const int starts = s.value(kStartsKey, 0).toInt();
    s.setValue(kAskedAtKey, now);
    switch (answer) {
    case Answer::Sure:
        s.setValue(kAskAtKey, starts + kAfterSure);
        break;
    case Answer::Later:
        s.setValue(kAskAtKey, starts + kAfterLater);
        break;
    case Answer::Never:
        s.setValue(kNeverKey, true);
        break;
    }
}

} // namespace Support
