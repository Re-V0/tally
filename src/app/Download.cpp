// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Download.h"

#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

Download::Download(QVector<File> files, QObject *parent)
    : QObject(parent)
    , m_files(std::move(files))
    , m_network(new QNetworkAccessManager(this))
{
}

Download::~Download()
{
    // Closed in the middle: no half file is left behind.
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
    }
    if (m_out.isOpen()) {
        m_out.close();
        m_out.remove();
    }
}

void Download::start()
{
    m_current = -1;
    next();
}

void Download::cancel()
{
    m_cancelled = true;
    if (m_reply)
        m_reply->abort();
}

void Download::fail(const QString &error)
{
    if (m_out.isOpen())
        m_out.close();
    m_out.remove();
    emit finished(false, error);
}

void Download::next()
{
    ++m_current;
    if (m_current >= m_files.size()) {
        emit finished(true, {});
        return;
    }
    const File &f = m_files[m_current];
    QDir().mkpath(QFileInfo(f.target).absolutePath());
    m_out.setFileName(f.target + QStringLiteral(".part"));
    if (!m_out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(m_out.errorString());
        return;
    }
    m_hash.reset();
    QNetworkRequest request(f.url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TALLY"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        const QByteArray chunk = m_reply->readAll();
        m_hash.addData(chunk);
        if (m_out.write(chunk) != chunk.size())
            m_reply->abort();
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this,
            [this](qint64 done, qint64 total) { emit progress(done, total, m_current, int(m_files.size())); });
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->deleteLater();
        const QByteArray rest = reply->readAll();
        m_hash.addData(rest);
        m_out.write(rest);
        if (m_cancelled) {
            fail(tr("Stopped."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            fail(reply->errorString());
            return;
        }
        m_out.close();
        const File &file = m_files[m_current];
        if (m_hash.result().toHex() != file.sha256) {
            fail(tr("%1 does not match its checksum; it was deleted.").arg(file.url.fileName()));
            return;
        }
        QFile::remove(file.target);
        if (!m_out.rename(file.target)) {
            fail(m_out.errorString());
            return;
        }
        next();
    });
}
