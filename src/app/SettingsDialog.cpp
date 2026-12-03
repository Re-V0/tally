// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "SettingsDialog.h"

#include "Paths.h"
#include "TagFilter.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Settings"));
    QSettings s;
    auto *layout = new QVBoxLayout(this);

    m_useBlairqt = new QCheckBox(tr("Learn from B.LAIR_QT's library (read only)"), this);
    m_useBlairqt->setChecked(s.value(QStringLiteral("learn/useBlairqt"), true).toBool());
    layout->addWidget(m_useBlairqt);

    auto *pathRow = new QHBoxLayout;
    m_blairqtPath = new QLineEdit(Paths::blairqtLibraryInUse(), this);
    m_blairqtPath->setPlaceholderText(tr("library.sqlite3 of B.LAIR_QT"));
    auto *browse = new QPushButton(tr("Choose…"), this);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString file = QFileDialog::getOpenFileName(this, tr("B.LAIR_QT's library"), m_blairqtPath->text(),
                                                          tr("SQLite database (*.sqlite3 *.db);;All files (*)"));
        if (!file.isEmpty())
            m_blairqtPath->setText(file);
    });
    pathRow->addWidget(m_blairqtPath);
    pathRow->addWidget(browse);
    layout->addLayout(pathRow);
    connect(m_useBlairqt, &QCheckBox::toggled, m_blairqtPath, &QWidget::setEnabled);
    connect(m_useBlairqt, &QCheckBox::toggled, browse, &QWidget::setEnabled);
    m_blairqtPath->setEnabled(m_useBlairqt->isChecked());
    browse->setEnabled(m_useBlairqt->isChecked());

    layout->addWidget(new QLabel(tr("Also learn from these folders (pictures with B.LAIR_QT tags files):"), this));
    m_folders = new QListWidget(this);
    m_folders->addItems(s.value(QStringLiteral("learn/folders")).toStringList());
    layout->addWidget(m_folders);
    auto *folderRow = new QHBoxLayout;
    auto *add = new QPushButton(tr("Add folder…"), this);
    auto *remove = new QPushButton(tr("Remove"), this);
    folderRow->addWidget(add);
    folderRow->addWidget(remove);
    folderRow->addStretch();
    layout->addLayout(folderRow);
    connect(add, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Folder to learn from"));
        if (!dir.isEmpty() && m_folders->findItems(dir, Qt::MatchExactly).isEmpty())
            m_folders->addItem(dir);
    });
    connect(remove, &QPushButton::clicked, this, [this] { delete m_folders->currentItem(); });

    auto *form = new QFormLayout;
    m_neighbours = new QSpinBox(this);
    m_neighbours->setRange(3, 50);
    m_neighbours->setValue(s.value(QStringLiteral("guess/neighbours"), 10).toInt());
    m_neighbours->setToolTip(tr("How many of the most similar pictures of the library vote on the tags."));
    form->addRow(tr("Similar pictures that vote:"), m_neighbours);
    m_characters = new QSpinBox(this);
    m_characters->setRange(30, 100);
    m_characters->setSuffix(QStringLiteral("%"));
    m_characters->setValue(s.value(QStringLiteral("wd14/character"), 85).toInt());
    m_characters->setToolTip(tr("WD14's character tags are names: a near miss is a wrong one, so they need more."));
    form->addRow(tr("WD14's characters from:"), m_characters);
    layout->addLayout(form);

    layout->addWidget(new QLabel(tr("Never suggest tags matching these patterns (one per line, regular expressions):"), this));
    m_meta = new QPlainTextEdit(this);
    m_meta->setPlainText(s.value(QStringLiteral("learn/metaPatterns"), TagFilter::defaultPatterns()).toStringList().join(QLatin1Char('\n')));
    layout->addWidget(m_meta);
    auto *reset = new QPushButton(tr("Default patterns"), this);
    connect(reset, &QPushButton::clicked, this,
            [this] { m_meta->setPlainText(TagFilter::defaultPatterns().join(QLatin1Char('\n'))); });
    layout->addWidget(reset, 0, Qt::AlignLeft);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    resize(620, 560);
}

void SettingsDialog::accept()
{
    QSettings s;
    s.setValue(QStringLiteral("learn/useBlairqt"), m_useBlairqt->isChecked());
    // Where B.LAIR_QT keeps it is not kept: should B.LAIR_QT move it, TALLY
    // follows.
    const QString database = m_blairqtPath->text().trimmed();
    if (database.isEmpty() || database == Paths::blairqtLibrary())
        s.remove(QStringLiteral("learn/blairqtDatabase"));
    else
        s.setValue(QStringLiteral("learn/blairqtDatabase"), database);
    QStringList folders;
    for (int i = 0; i < m_folders->count(); ++i)
        folders.append(m_folders->item(i)->text());
    s.setValue(QStringLiteral("learn/folders"), folders);
    s.setValue(QStringLiteral("guess/neighbours"), m_neighbours->value());
    s.setValue(QStringLiteral("wd14/character"), m_characters->value());
    QStringList patterns;
    for (const QString &line : m_meta->toPlainText().split(QLatin1Char('\n'))) {
        if (!line.trimmed().isEmpty())
            patterns.append(line.trimmed());
    }
    s.setValue(QStringLiteral("learn/metaPatterns"), patterns);
    QDialog::accept();
}
