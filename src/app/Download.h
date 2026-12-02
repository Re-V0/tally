// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QCryptographicHash>
#include <QFile>
#include <QObject>
#include <QUrl>
#include <QVector>

class QNetworkAccessManager;
class QNetworkReply;

// Downloads files one after another into a ".part" file each, checks each
// against its SHA-256, and only then gives it its name. A file that does not
// match is deleted, never used.
class Download : public QObject
{
    Q_OBJECT
public:
    struct File {
        QUrl url;
        QString target;
        QByteArray sha256;   // hex
    };

    explicit Download(QVector<File> files, QObject *parent = nullptr);
    ~Download() override;
    void start();
    void cancel();

signals:
    void progress(qint64 done, qint64 total, int file, int files);
    void finished(bool ok, const QString &error);

private:
    void next();
    void fail(const QString &error);

    QVector<File> m_files;
    int m_current = -1;
    QNetworkAccessManager *m_network = nullptr;
    QNetworkReply *m_reply = nullptr;
    QFile m_out;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    bool m_cancelled = false;
};
