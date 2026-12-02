// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QDialog>

class QCheckBox;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QSpinBox;

// Where TALLY learns from, and which tags it never suggests.
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    void accept() override;

private:
    QCheckBox *m_useBlairqt;
    QLineEdit *m_blairqtPath;
    QListWidget *m_folders;
    QPlainTextEdit *m_meta;
    QSpinBox *m_neighbours;
    QSpinBox *m_characters;
};
