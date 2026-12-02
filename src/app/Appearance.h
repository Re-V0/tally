// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

// Theme and language: TALLY's own choice, the system's, or B.LAIR_QT's
// (read from its files, never written).
namespace Appearance {

inline const QString kAsBlairqt = QStringLiteral("blairqt");

// "" = the system's, kAsBlairqt, or a theme's name.
QString theme();
void setTheme(const QString &name);
QStringList themeNames();
void applyTheme();

// "" = the system's, kAsBlairqt, or a language code.
QString language();
void setLanguage(const QString &code);
QVector<QPair<QString, QString>> languages();   // code, name in that language
QString effectiveLanguage();

} // namespace Appearance
