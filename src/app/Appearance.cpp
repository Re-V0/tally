// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Appearance.h"

#include "Paths.h"

#include <QApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPalette>
#include <QSettings>

namespace Appearance {

namespace {

const QString kThemeKey = QStringLiteral("appearance/theme");
const QString kLanguageKey = QStringLiteral("appearance/language");

struct RoleEntry {
    const char *key;
    QPalette::ColorRole role;
};

// The colour roles of a theme, named as in B.LAIR_QT's theme files.
constexpr RoleEntry kRoles[] = {
    {"window", QPalette::Window},
    {"windowText", QPalette::WindowText},
    {"base", QPalette::Base},
    {"alternateBase", QPalette::AlternateBase},
    {"text", QPalette::Text},
    {"button", QPalette::Button},
    {"buttonText", QPalette::ButtonText},
    {"brightText", QPalette::BrightText},
    {"highlight", QPalette::Highlight},
    {"highlightedText", QPalette::HighlightedText},
    {"link", QPalette::Link},
    {"linkVisited", QPalette::LinkVisited},
    {"placeholderText", QPalette::PlaceholderText},
    {"toolTipBase", QPalette::ToolTipBase},
    {"toolTipText", QPalette::ToolTipText},
    {"light", QPalette::Light},
    {"midlight", QPalette::Midlight},
    {"dark", QPalette::Dark},
    {"mid", QPalette::Mid},
    {"shadow", QPalette::Shadow},
};

QJsonDocument readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll());
}

QJsonArray curated()
{
    return readJson(QStringLiteral(":/curated_themes.json")).array();
}

QColor blend(const QColor &a, const QColor &b)
{
    return QColor((a.red() + b.red()) / 2, (a.green() + b.green()) / 2, (a.blue() + b.blue()) / 2);
}

// The system's palette as it was before TALLY set any.
const QPalette &systemPalette()
{
    static const QPalette palette = QApplication::palette();
    return palette;
}

} // namespace

QString theme()
{
    return QSettings().value(kThemeKey).toString();
}

void setTheme(const QString &name)
{
    QSettings().setValue(kThemeKey, name);
    applyTheme();
}

QStringList themeNames()
{
    QStringList names;
    for (const QJsonValue &v : curated())
        names.append(v.toObject().value(QStringLiteral("name")).toString());
    return names;
}

void applyTheme()
{
    const QPalette &system = systemPalette();
    const QString chosen = theme();
    QJsonObject colors;
    if (chosen == kAsBlairqt) {
        colors = readJson(Paths::blairqtTheme()).object().value(QStringLiteral("colors")).toObject();
    } else if (!chosen.isEmpty()) {
        for (const QJsonValue &v : curated()) {
            if (v.toObject().value(QStringLiteral("name")).toString() == chosen)
                colors = v.toObject().value(QStringLiteral("colors")).toObject();
        }
    }
    if (colors.isEmpty()) {
        QApplication::setPalette(system);
        return;
    }
    // From the system palette, so that themes never layer one over another.
    QPalette palette = system;
    for (const RoleEntry &entry : kRoles) {
        const QColor color(colors.value(QLatin1String(entry.key)).toString());
        if (!color.isValid())
            continue;
        palette.setColor(QPalette::Active, entry.role, color);
        palette.setColor(QPalette::Inactive, entry.role, color);
        palette.setColor(QPalette::Disabled, entry.role, color);
    }
    // Disabled text: halfway between the text and what it is drawn on.
    const auto dim = [&](QPalette::ColorRole text, QPalette::ColorRole under) {
        palette.setColor(QPalette::Disabled, text,
                         blend(palette.color(QPalette::Active, text), palette.color(QPalette::Active, under)));
    };
    dim(QPalette::WindowText, QPalette::Window);
    dim(QPalette::Text, QPalette::Base);
    dim(QPalette::ButtonText, QPalette::Button);
    QApplication::setPalette(palette);
}

QString language()
{
    return QSettings().value(kLanguageKey).toString();
}

void setLanguage(const QString &code)
{
    QSettings().setValue(kLanguageKey, code);
}

QVector<QPair<QString, QString>> languages()
{
    return {{QStringLiteral("en"), QStringLiteral("English")},
            {QStringLiteral("pl"), QStringLiteral("Polski")},
            {QStringLiteral("de"), QStringLiteral("Deutsch")},
            {QStringLiteral("da"), QStringLiteral("Dansk")},
            {QStringLiteral("ru"), QStringLiteral("Русский")},
            {QStringLiteral("zh_CN"), QStringLiteral("简体中文")},
            {QStringLiteral("ja"), QStringLiteral("日本語")}};
}

QString effectiveLanguage()
{
    QString chosen = language();
    if (chosen == kAsBlairqt)
        chosen = Paths::blairqtSetting(QStringLiteral("language")).toString();
    for (const auto &[code, name] : languages()) {
        if (code == chosen)
            return code;
    }
    // The system's first language TALLY speaks; English otherwise.
    for (const QString &ui : QLocale::system().uiLanguages()) {
        // Chinese: Simplified only (zh-CN, zh-Hans...); Traditional (zh-TW,
        // zh-Hant...) has no translation and goes on to the next language.
        const QLocale asked(ui);
        if (asked.language() == QLocale::Chinese) {
            if (asked.script() == QLocale::SimplifiedHanScript)
                return QStringLiteral("zh_CN");
            continue;
        }
        const QString code = ui.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('_'), 0, 0).toLower();
        for (const auto &[known, name] : languages()) {
            if (known == code)
                return code;
        }
    }
    return QStringLiteral("en");
}

} // namespace Appearance
